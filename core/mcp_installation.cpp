#include "mcp_installation.h"
#include "filesystem_path_utils.h"
#include "json.hpp"

namespace local_access {
namespace fs = std::filesystem;
namespace {
bool Executable(const fs::path &path) {
  std::error_code ec;
  const auto status = fs::status(path, ec);
  if (!path.is_absolute() || ec || !fs::is_regular_file(status)) return false;
#ifdef _WIN32
  return true;
#else
  using P = fs::perms;
  return (status.permissions() & (P::owner_exec | P::group_exec | P::others_exec)) != P::none;
#endif
}
} // namespace

Installation Detect(const fs::path &desktop, const fs::path &appImage, bool packaged,
                    const fs::path &alias) {
  Installation result;
  std::error_code ec;
  if (!desktop.is_absolute()) return result;
  const auto folder = fs::canonical(desktop, ec).parent_path();
  if (ec) return result;
#ifdef _WIN32
  const auto server = folder / "perastage-mcp.exe";
  const auto cli = folder / "perastage-cli.exe";
#else
  const auto server = folder / "perastage-mcp";
  const auto cli = folder / "perastage-cli";
#endif
  if (Executable(server)) result.adapter = server;
  if (Executable(cli)) result.cli = cli;
  if (result.adapter.empty() || result.cli.empty()) return result;
  if (packaged) {
    if (alias.is_absolute() && alias.filename() == "perastage-cli.exe") {
      result.command = alias;
      result.dispatchMcp = true;
    } else
      result.aliasMissing = true;
  } else if (!appImage.empty()) {
    if (!Executable(appImage)) return result;
    result.command = appImage;
    result.dispatchMcp = true;
  } else {
    result.command = server;
  }
  return result;
}

std::string Installation::Configuration(Client client, const std::filesystem::path &file) const {
  if (command.empty()) return {};
  const auto path = PathUtils::PathToUtf8(command);
  auto args = nlohmann::json::array();
  if (dispatchMcp) args.push_back("--mcp");
  const auto auth = PathUtils::PathToUtf8(file);
  if (client == Client::Codex) {
    // JSON string escaping is valid for TOML basic strings except literal DEL.
    auto quoted = nlohmann::json(path).dump();
    for (auto pos = quoted.find('\x7f'); pos != std::string::npos; pos = quoted.find('\x7f', pos))
      quoted.replace(pos, 1, "\\u007f");
    return "[mcp_servers.perastage]\ncommand = " + quoted + "\nargs = " + args.dump() + "\n" +
        (file.empty() ? "" : "env = { PERASTAGE_LIVE_AUTH_FILE = " +
            nlohmann::json(auth).dump(-1, ' ', true) + " }\n");
  }
  nlohmann::json entry{{"command", path}, {"args", args}};
  if (!file.empty()) entry["env"]["PERASTAGE_LIVE_AUTH_FILE"] = auth;
  const bool vscode = client == Client::VSCode;
  if (vscode) entry["type"] = "stdio";
  nlohmann::json config;
  config[vscode ? "servers" : "mcpServers"]["perastage"] = entry;
  return config.dump(2);
}
} // namespace local_access
