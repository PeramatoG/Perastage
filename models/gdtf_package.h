#pragma once
#include <string>
#include <string_view>

namespace gdtf_package {
// The binding guards against stale metadata after replacement. Never use
// provider-supplied names or revision IDs to locate a resource on disk.
struct Provenance {
  std::string binding, filename, source, revisionId;

  bool Matches(const std::string &spec) const {
    if (spec.empty() || binding.size() != spec.size() || filename.empty()) return false;
    const auto portable = [](char ch) { return ch == '\\' ? '/' : ch; };
    for (size_t i = 0; i < binding.size(); ++i)
      if (portable(binding[i]) != portable(spec[i])) return false;
    return true;
  }
};

inline std::string Leaf(std::string_view path) {
  return std::string(path.substr(path.find_last_of("/\\") + 1));
}

// Treat all supplied names as untrusted display metadata, including HTTP
// parameters. Keep Unicode, punctuation and spaces that are portable.
inline std::string SafeName(std::string_view input) {
  auto name = Leaf(input);
  const auto first = name.find_first_not_of(" .\t");
  if (first == std::string::npos) return {};
  name.erase(0, first);
  name.erase(name.find_last_not_of(" .\t") + 1);
  if (name.size() <= 5) return {};
  auto lower = name;
  for (auto &ch : lower)
    if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
  if (!lower.ends_with(".gdtf")) return {};
  auto base = lower.substr(0, lower.find('.'));
  base.erase(base.find_last_not_of(' ') + 1);
  if (base == "con" || base == "prn" || base == "aux" || base == "nul" ||
      (base.size() == 4 && (base.starts_with("com") || base.starts_with("lpt")) &&
       base.back() >= '0' && base.back() <= '9'))
    name.insert(name.begin(), '_');
  for (auto &ch : name)
    if (static_cast<unsigned char>(ch) < 32 || ch == 127 ||
        std::string_view("<>:\"|?*").find(ch) != std::string_view::npos)
      ch = '_';
  if (name.size() > 240) {
    size_t end = 235;
    while ((static_cast<unsigned char>(name[end]) & 0xc0) == 0x80) --end;
    name = name.substr(0, end) + name.substr(name.size() - 5);
  }
  return name;
}

inline bool InternalName(std::string_view name) {
  if (name.size() != 41 || !name.ends_with(".gdtf"))
    return false;
  for (size_t i = 0; i < 36; ++i) {
    const char ch = name[i];
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      if (ch != '-') return false;
    } else if (std::string_view("0123456789abcdefABCDEF").find(ch) == std::string_view::npos)
      return false;
  }
  return true;
}
} // namespace gdtf_package
