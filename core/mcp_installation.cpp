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

Installation Detect(const fs::path &desktop, const fs::path &appImage, bool store) {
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
  if (store || result.adapter.empty() || result.cli.empty()) return result;
  auto command = server;
  auto args = nlohmann::json::array();
  if (!appImage.empty()) {
    if (!Executable(appImage)) return result;
    command = appImage;
    args.push_back("--mcp");
  }
  nlohmann::json config;
  config["mcpServers"]["perastage"] = {{"command", PathUtils::PathToUtf8(command)}, {"args", args}};
  result.configuration = config.dump(2);
  return result;
}
} // namespace local_access
