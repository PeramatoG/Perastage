#pragma once

#include <filesystem>
#include <string>

namespace local_access {
struct Installation {
  std::filesystem::path adapter, cli;
  std::string configuration;
};

Installation Detect(const std::filesystem::path &desktop,
                    const std::filesystem::path &appImage, bool store);
} // namespace local_access
