#pragma once

#include "../models/gdtf_share_filename.h"
#include "utf8_utils.h"
#include <charconv>
#include <string_view>

namespace gdtf_download_filename {
inline std::string LowerAscii(std::string_view value) {
  std::string result(value);
  for (auto &ch : result)
    if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
  return result;
}

inline std::string DecodePercent(std::string_view value) {
  std::string result;
  for (size_t i = 0; i < value.size(); ++i) {
    if (value[i] != '%') {
      result += value[i];
      continue;
    }
    if (i + 2 >= value.size()) return {};
    unsigned byte = 0;
    const auto end = value.data() + i + 3;
    const auto parsed = std::from_chars(end - 2, end, byte, 16);
    if (parsed.ec != std::errc{} || parsed.ptr != end) return {};
    result += static_cast<char>(byte);
    i += 2;
  }
  return result;
}

inline std::string DecodeExtended(std::string_view value) {
  const auto language = value.find('\'');
  if (language == value.npos || LowerAscii(value.substr(0, language)) != "utf-8")
    return {};
  const auto start = value.find('\'', language + 1);
  if (start == value.npos) return {};
  return DecodePercent(value.substr(start + 1));
}

// RFC 6266 gives filename* precedence. The server never chooses a directory.
inline std::string DispositionName(std::string_view header) {
  if (header.size() > 8192) return {};
  std::string fallback;
  while (true) {
    const auto separator = header.find(';');
    if (separator == header.npos) break;
    header.remove_prefix(separator + 1);
    const auto equal = header.find_first_of("=;");
    if (equal == header.npos) break;
    if (header[equal] == ';') continue;
    auto key = LowerAscii(header.substr(0, equal));
    key.erase(0, key.find_first_not_of(" \t"));
    key.erase(key.find_last_not_of(" \t") + 1);
    header.remove_prefix(equal + 1);
    const auto begin = header.find_first_not_of(" \t");
    if (begin == header.npos) break;
    header.remove_prefix(begin);
    std::string value;
    if (header.starts_with('"')) {
      header.remove_prefix(1);
      while (!header.empty() && header.front() != '"') {
        if (header.starts_with("\\\"") || header.starts_with("\\\\"))
          header.remove_prefix(1);
        value += header.front();
        header.remove_prefix(1);
      }
      if (header.empty()) break;
      header.remove_prefix(1);
    } else {
      value = header.substr(0, header.find_first_of(";\r\n"));
      header.remove_prefix(value.size());
    }
    if (key == "filename*") value = DecodeExtended(value);
    else if (key == "filename" && value.find('%') != value.npos) {
      // Share also sends percent-encoded UTF-8 in the legacy parameter.
      auto decoded = DecodePercent(value);
      if (!decoded.empty() && IsValidUtf8(decoded)) value = decoded;
    }
    if (!IsValidUtf8(value)) continue;
    auto name = gdtf_package::ShareName(value);
    if (key == "filename*" && !name.empty()) return name;
    if (key == "filename") fallback = name;
  }
  return fallback;
}
} // namespace gdtf_download_filename
