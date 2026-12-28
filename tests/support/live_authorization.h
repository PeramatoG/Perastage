#pragma once
#include "local_ipc/credential.h"
#include "local_ipc/local_ipc_transport.h"
#include <cassert>
#include <cstdlib>

namespace tests {
struct LivePair {
  std::filesystem::path file = std::filesystem::temp_directory_path() /
      ("perastage-test-" + perastage::local_ipc::RandomKey()) / "access";
  LivePair() {
#ifdef _WIN32
    _wputenv_s(L"PERASTAGE_LIVE_AUTH_FILE", file.c_str());
#else
    setenv("PERASTAGE_LIVE_AUTH_FILE", file.c_str(), 1);
#endif
  }
  ~LivePair() {
    std::error_code ec;
    std::filesystem::remove(file, ec);
    std::filesystem::remove(file.parent_path(), ec);
  }
};
} // namespace tests
