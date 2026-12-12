#pragma once

#include <algorithm>
#include <filesystem>
#include <string>

namespace perastage::archive {

// Converts archive separators to the portable forward-slash representation.
inline std::string NormalizeEntrySeparators(std::string path) {
  std::replace(path.begin(), path.end(), '\\', '/');
  return path;
}

// Reports whether a normalized archive entry is unsafe to trust or materialize.
inline bool IsUnsafeNormalizedEntryPath(const std::string &path) {
  if (path.empty() || path.front() == '/' ||
      path.find(':') != std::string::npos ||
      path.find('\0') != std::string::npos)
    return true;

  size_t start = 0;
  while (start <= path.size()) {
    const size_t slash = path.find('/', start);
    const std::string part = path.substr(
        start, slash == std::string::npos ? std::string::npos : slash - start);
    if (part == "..")
      return true;
    if (slash == std::string::npos)
      break;
    start = slash + 1;
  }
  return false;
}

#ifdef _WIN32
// These names can refer to devices even when a directory prefix is present.
inline bool IsWindowsDeviceOrAlias(const std::filesystem::path &component) {
  auto name = component.native();
  if (name.empty() || name.back() == L' ' || name.back() == L'.') return true;
  const auto extension = name.find(L'.');
  if (extension != std::wstring::npos) name.resize(extension);
  while (!name.empty() && name.back() == L' ') name.pop_back();
  for (auto &ch : name)
    if (ch >= L'a' && ch <= L'z') ch -= L'a' - L'A';
  if (name == L"CON" || name == L"PRN" || name == L"AUX" || name == L"NUL" ||
      name == L"CONIN$" || name == L"CONOUT$") return true;
  return name.size() == 4 && (name.starts_with(L"COM") || name.starts_with(L"LPT")) &&
         ((name.back() >= L'1' && name.back() <= L'9') ||
          name.back() == L'\u00b9' || name.back() == L'\u00b2' || name.back() == L'\u00b3');
}
#endif

// Checks complete path components after resolving existing filesystem aliases.
inline bool IsContainedExtractionPath(const std::filesystem::path &root,
                                      const std::filesystem::path &target) {
  namespace fs = std::filesystem;
  std::error_code error;
  const auto canonicalRoot = fs::weakly_canonical(root, error);
  if (error) return false;
  const auto canonicalTarget = fs::weakly_canonical(target, error);
  if (error) return false;
  const auto matching = std::mismatch(canonicalRoot.begin(), canonicalRoot.end(),
                                      canonicalTarget.begin(), canonicalTarget.end());
  if (matching.first != canonicalRoot.end() || matching.second == canonicalTarget.end())
    return false;
  // Do not write through an existing link, even when it points within the workspace.
  const auto relative = target.lexically_normal().lexically_relative(root.lexically_normal());
  if (relative.empty()) return false;
  auto current = root;
  for (const auto &component : relative) {
    if (component.empty() || component == ".") continue;
    if (component == "..") return false;
#ifdef _WIN32
    if (IsWindowsDeviceOrAlias(component)) return false;
#endif
    current /= component;
    const auto status = fs::symlink_status(current, error);
    if (fs::is_symlink(status) ||
        (error && error != std::errc::no_such_file_or_directory))
      return false;
    error.clear();
  }
  return true;
}

} // namespace perastage::archive
