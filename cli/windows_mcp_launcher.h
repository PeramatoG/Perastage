#pragma once

// The Store permits one application and MakeAppx permits one alias extension
// per application. Dispatch only to the installed sibling, never through PATH.
#include <windows.h>
#include <filesystem>
#include <iostream>
#include <string>

namespace cli {
inline int RunPackagedMcp(bool version) {
  std::wstring module(32768, L'\0');
  const DWORD length = GetModuleFileNameW(nullptr, module.data(), static_cast<DWORD>(module.size()));
  if (!length || length >= module.size()) return 1;
  module.resize(length);
  const auto server = std::filesystem::path(module).replace_filename(L"perastage-mcp.exe");
  std::wstring command = L"\"" + server.wstring() + L"\"";
  if (version) command += L" --version";

  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  startup.dwFlags = STARTF_USESTDHANDLES;
  const auto duplicate = [](DWORD id, HANDLE &copy) {
    HANDLE source = GetStdHandle(id);
    return source && source != INVALID_HANDLE_VALUE &&
           DuplicateHandle(GetCurrentProcess(), source, GetCurrentProcess(), &copy,
                           0, TRUE, DUPLICATE_SAME_ACCESS);
  };
  PROCESS_INFORMATION process{};
  const bool launched = duplicate(STD_INPUT_HANDLE, startup.hStdInput) &&
                        duplicate(STD_OUTPUT_HANDLE, startup.hStdOutput) &&
                        duplicate(STD_ERROR_HANDLE, startup.hStdError) &&
                        CreateProcessW(server.c_str(), command.data(), nullptr, nullptr,
                                       TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process);
  for (HANDLE handle : {startup.hStdInput, startup.hStdOutput, startup.hStdError})
    if (handle) CloseHandle(handle);
  if (!launched) {
    std::cerr << "Cannot launch the bundled MCP server with inherited stdio.\n";
    return 1;
  }
  CloseHandle(process.hThread);
  DWORD code = 1;
  if (WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0)
    GetExitCodeProcess(process.hProcess, &code);
  CloseHandle(process.hProcess);
  return static_cast<int>(code);
}
} // namespace cli
