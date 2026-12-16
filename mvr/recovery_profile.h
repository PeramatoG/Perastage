/* This file is part of Perastage. */
#pragma once
#include <filesystem>
#include <optional>
#include <string>

namespace mvr::recovery {
struct Definition {
  std::string reference, mode, type;
  std::string Identity() const;
  std::string DescriptionXml() const;
};
std::optional<Definition> Recognize(const std::string &xml);
bool WritePackage(const std::filesystem::path &path, const std::string &xml);
} // namespace mvr::recovery
