#include "filesystem_path_utils.h"
#include "archive_entry_path.h"

#include <algorithm>
#include <cctype>
#include <cwctype>
#include <stdexcept>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace PathUtils {
static bool DecodeUri(std::string &value) {
  std::string decoded;
  const auto hex = [](char c) {
    if (c >= '0' && c <= '9')
      return c - '0';
    if (c >= 'a' && c <= 'f')
      return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
      return c - 'A' + 10;
    return -1;
  };
  for (size_t index = 0; index < value.size(); ++index) {
    if (value[index] != '%')
      decoded += value[index];
    else {
      if (index + 2 >= value.size() || hex(value[index + 1]) < 0 ||
          hex(value[index + 2]) < 0)
        return false;
      decoded += char(hex(value[index + 1]) * 16 + hex(value[index + 2]));
      index += 2;
    }
  }
  value = std::move(decoded);
  return true;
}

std::filesystem::path ModelDependency(const std::filesystem::path &directory,
                                      std::string reference,
                                      const std::filesystem::path &scope,
                                      bool uri, bool *missing) {
  namespace fs = std::filesystem;
  if (missing) *missing = false;
  if (uri && !DecodeUri(reference)) return {};
  reference = perastage::archive::NormalizeEntrySeparators(reference);
  if (reference.empty() || reference.front() == '/' ||
      reference.find(':') != std::string::npos || reference.find('\0') != std::string::npos)
    return {};
  std::error_code ec;
  const auto dir = fs::canonical(directory.empty() ? fs::path(".") : directory, ec);
  if (ec) return {};
  auto root = scope.empty() ? dir : fs::canonical(scope, ec);
  if (ec) return {};
  auto within = [](const fs::path &relative) {
    return !relative.empty() && !relative.has_root_path() && *relative.begin() != "..";
  };
  if (!within(dir.lexically_relative(root))) return {};
  const auto relative = (dir / PathFromUtf8(reference)).lexically_normal().lexically_relative(root);
  if (!within(relative)) return {};
  auto current = root;
  for (const auto &part : relative) {
    if (part == ".") continue;
    if (part == ".." || part.has_root_path()) return {};
    auto candidate = current / part;
#ifdef _WIN32
    // Do not follow junctions, redirected shares or device aliases.
    auto name = part.native();
    if (name.empty() || name.back() == L'.' || name.back() == L' ') return {};
    name = name.substr(0, name.find(L'.'));
    std::transform(name.begin(), name.end(), name.begin(), [](wchar_t c) { return std::towupper(c); });
    if (name == L"CON" || name == L"PRN" || name == L"AUX" || name == L"NUL" ||
        (name.size() == 4 && (name.starts_with(L"COM") || name.starts_with(L"LPT"))))
      return {};
    const auto attributes = GetFileAttributesW(candidate.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
      return {};
#else
    if (!fs::exists(fs::symlink_status(candidate, ec))) {
      // Preserve case-insensitive legacy archive lookup within the checked directory.
      const auto lower = [](const fs::path &path) {
        auto text = path.string();
        std::transform(text.begin(), text.end(), text.begin(),
                       [](unsigned char ch) { return std::tolower(ch); });
        return text;
      };
      const auto wanted = lower(part);
      size_t scanned = 0;
      for (fs::directory_iterator it(current, ec), end; !ec && it != end && scanned++ < 4096;
           it.increment(ec)) {
        if (lower(it->path().filename()) == wanted) {
          candidate = it->path();
          break;
        }
      }
    }
#endif
    const auto status = fs::symlink_status(candidate, ec);
    if (fs::is_symlink(status)) return {};
    if (ec || !fs::exists(status)) {
      if (missing) *missing = true;
      return {};
    }
    current = candidate;
  }
  return fs::is_regular_file(current, ec) ? current : fs::path{};
}



// Resolves a path for identity-key generation without throwing on filesystem errors.
static std::filesystem::path ResolveIdentityPath(const std::filesystem::path &path) {
  if (path.empty())
    return {};

  std::error_code ec;
  std::filesystem::path resolved = std::filesystem::weakly_canonical(path, ec);
  if (ec) {
    ec.clear();
    resolved = std::filesystem::absolute(path, ec);
  }
  if (ec)
    resolved = path;
  return resolved.lexically_normal();
}

// Normalizes platform path spelling for cache identity while preserving UTF-8 validity.
static std::string NormalizeIdentityText(std::filesystem::path path) {
  path.make_preferred();
  std::string text = PathToUtf8(path.lexically_normal());
  std::replace(text.begin(), text.end(), '\\', '/');
#ifdef _WIN32
  std::wstring wide = path.lexically_normal().wstring();
  std::replace(wide.begin(), wide.end(), L'\\', L'/');
  std::transform(wide.begin(), wide.end(), wide.begin(),
                 [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
  return PathToUtf8(std::filesystem::path(wide));
#else
  return text;
#endif
}

// Creates a filesystem path from UTF-8 text using the native platform encoding.
std::filesystem::path PathFromUtf8(const std::string &text) {
  if (text.empty())
    return {};

#ifdef _WIN32
  const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                       text.data(),
                                       static_cast<int>(text.size()), nullptr, 0);
  if (size <= 0)
    throw std::runtime_error("Failed to convert UTF-8 path to a Windows path");

  std::wstring wide(static_cast<std::size_t>(size), L'\0');
  const int converted = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                            text.data(),
                                            static_cast<int>(text.size()),
                                            wide.data(), size);
  if (converted != size)
    throw std::runtime_error("Failed to convert UTF-8 path to a Windows path");
  return std::filesystem::path(wide);
#else
  return std::filesystem::path(text);
#endif
}

// Converts a filesystem path to UTF-8 text for storage and cross-platform APIs.
std::string PathToUtf8(const std::filesystem::path &path) {
#ifdef _WIN32
  const std::wstring wide = path.wstring();
  if (wide.empty())
    return {};

  const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
                                       wide.data(),
                                       static_cast<int>(wide.size()), nullptr, 0,
                                       nullptr, nullptr);
  if (size <= 0)
    throw std::runtime_error("Failed to convert Windows path to UTF-8");

  std::string text(static_cast<std::size_t>(size), '\0');
  const int converted = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
                                            wide.data(),
                                            static_cast<int>(wide.size()),
                                            text.data(), size, nullptr, nullptr);
  if (converted != size)
    throw std::runtime_error("Failed to convert Windows path to UTF-8");
  return text;
#else
  return path.string();
#endif
}


// Keeps stored resource spelling independent of host filesystem presentation.
std::string PortablePathToUtf8(const std::filesystem::path &path) {
  return perastage::archive::NormalizeEntrySeparators(PathToUtf8(path));
}

std::filesystem::path ResolveSceneResourcePath(const std::string &reference,
                                              const std::filesystem::path &sceneRoot) {
  namespace fs = std::filesystem;
  if (reference.empty() || reference.find('\0') != std::string::npos)
    return {};
  const auto normalized = perastage::archive::NormalizeEntrySeparators(reference);
  try {
    const auto original = PathFromUtf8(reference);
    const auto native = PathFromUtf8(normalized);
    // Absolute references are native file selections, never archive entry names.
    if (original.is_absolute())
      return original;
    if (normalized.find("//") != std::string::npos || normalized.back() == '/')
      return {};
    if (perastage::archive::IsUnsafeNormalizedEntryPath(normalized))
      return {};
    for (const auto &part : native) {
#ifdef _WIN32
      if (perastage::archive::IsWindowsDeviceOrAlias(part)) return {};
#endif
      const auto text = PathToUtf8(part);
      if (text.empty() || text == "." || text.back() == '.' || text.back() == ' ' ||
          text.find_first_of("<>\"|?*") != std::string::npos ||
          std::any_of(text.begin(), text.end(), [](unsigned char c) { return c < 32; }))
        return {};
    }
    if (sceneRoot.empty())
      return ResolveIdentityPath(native);
    const auto base = ResolveIdentityPath(sceneRoot);
    const auto candidate = ResolveIdentityPath(base / native);
    auto item = candidate.begin();
    for (const auto &part : base) {
      if (item == candidate.end() ||
          NormalizeIdentityText(part) != NormalizeIdentityText(*item++))
        return {};
    }
    return candidate;
  } catch (const std::exception &) {
    return {};
  }
}

// Builds an internal filesystem identity key for cache and deduplication lookups.
std::string BuildFilesystemIdentityKey(const std::filesystem::path &path) {
  return NormalizeIdentityText(ResolveIdentityPath(path));
}

// Builds an internal filesystem identity key from UTF-8 path text.
std::string BuildFilesystemIdentityKey(const std::string &utf8Path) {
  return BuildFilesystemIdentityKey(PathFromUtf8(utf8Path));
}

// Builds an internal identity key after resolving a relative path against a base path.
std::string BuildFilesystemIdentityKey(const std::filesystem::path &path,
                                       const std::filesystem::path &basePath) {
  if (path.empty())
    return {};
  if (path.is_relative() && !basePath.empty())
    return BuildFilesystemIdentityKey(basePath / path);
  return BuildFilesystemIdentityKey(path);
}

// Determines whether two paths identify the same physical or canonical location.
bool AreFilesystemPathsEquivalent(const std::filesystem::path &left,
                                  const std::filesystem::path &right,
                                  std::error_code &error) {
  error.clear();
  if (left.empty() || right.empty())
    return false;
  const bool equivalent = std::filesystem::equivalent(left, right, error);
  if (!error)
    return equivalent;
  error.clear();
  const std::filesystem::path canonicalLeft =
      std::filesystem::weakly_canonical(left, error);
  if (error)
    return false;
  const std::filesystem::path canonicalRight =
      std::filesystem::weakly_canonical(right, error);
  return !error && canonicalLeft == canonicalRight;
}

} // namespace PathUtils
