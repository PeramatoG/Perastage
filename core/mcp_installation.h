#pragma once

#include <filesystem>
#include <string>

namespace local_access {
enum class Client { Codex, Claude, VSCode, LMStudio, Generic };

struct Installation {
  std::filesystem::path adapter, cli, command;
  bool dispatchMcp = false;
  bool aliasMissing = false;

  std::string Configuration(Client client, const std::filesystem::path &file = {}) const;
};

// Only the Windows platform layer supplies an active execution alias.
Installation Detect(const std::filesystem::path &desktop,
                    const std::filesystem::path &appImage, bool packaged,
                    const std::filesystem::path &alias = {});
} // namespace local_access
