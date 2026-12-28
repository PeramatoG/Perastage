// This file is part of Perastage. License: GPL-3.0-or-later.
#include "credential.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#include <sddl.h>
#include <aclapi.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#ifdef __APPLE__
#include <CommonCrypto/CommonHMAC.h>
#else
#include <sys/random.h>
#include <openssl/hmac.h>
#endif
#endif

namespace perastage::local_ipc {
namespace fs = std::filesystem;
namespace {
using Bytes = std::array<unsigned char, 32>;
std::string Hex(const Bytes &bytes) {
  constexpr char digits[] = "0123456789abcdef";
  std::string result;
  for (auto byte : bytes) {
    result += digits[byte >> 4];
    result += digits[byte & 15];
  }
  return result;
}

#ifdef _WIN32
struct Handle {
  HANDLE value;
  ~Handle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};
struct Descriptor {
  PSECURITY_DESCRIPTOR value{};
  ~Descriptor() { if (value) LocalFree(value); }
};

bool Private(HANDLE handle, bool directory) {
  BY_HANDLE_FILE_INFORMATION info{};
  if (!GetFileInformationByHandle(handle, &info) ||
      (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
      bool(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != directory ||
      (!directory && info.nNumberOfLinks != 1)) return false;
  PSID owner{};
  PACL acl{};
  Descriptor descriptor;
  if (GetSecurityInfo(handle, SE_FILE_OBJECT,
          OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &owner, nullptr,
          &acl, nullptr, &descriptor.value) != ERROR_SUCCESS || !acl ||
      acl->AceCount != 1) return false;
  void *ace{};
  if (!GetAce(acl, 0, &ace)) return false;
  auto *allow = static_cast<ACCESS_ALLOWED_ACE *>(ace);
  HANDLE token{};
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
  Handle close{token};
  alignas(TOKEN_USER) unsigned char storage[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE]{};
  DWORD size{};
  return GetTokenInformation(token, TokenUser, storage, sizeof(storage), &size) &&
         EqualSid(owner, reinterpret_cast<TOKEN_USER *>(storage)->User.Sid) &&
         allow->Header.AceType == ACCESS_ALLOWED_ACE_TYPE && EqualSid(owner, &allow->SidStart);
}

bool Transfer(const fs::path &file, char *bytes, bool write) {
  const auto dir = file.parent_path();
  if (file.root_name().native().size() != 2 || GetDriveTypeW(file.root_path().c_str()) != DRIVE_FIXED)
    return false;
  HANDLE token{};
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
  Handle close{token};
  alignas(TOKEN_USER) unsigned char storage[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE]{};
  DWORD length{};
  LPWSTR sid{};
  if (!GetTokenInformation(token, TokenUser, storage, sizeof(storage), &length) ||
      !ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER *>(storage)->User.Sid, &sid)) return false;
  const auto rule = std::wstring(L"O:") + sid + L"D:P(A;;FA;;;" + sid + L")";
  LocalFree(sid);
  Descriptor descriptor;
  if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
          rule.c_str(), SDDL_REVISION_1, &descriptor.value, nullptr)) return false;
  SECURITY_ATTRIBUTES sa{sizeof(sa), descriptor.value, FALSE};
  if (write && !CreateDirectoryW(dir.c_str(), &sa) && GetLastError() != ERROR_ALREADY_EXISTS)
    return false;
  Handle folder{CreateFileW(dir.c_str(), READ_CONTROL | FILE_READ_ATTRIBUTES,
      FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
      FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
  if (!Private(folder.value, true)) return false;
  Handle h{CreateFileW(file.c_str(), (write ? GENERIC_WRITE : GENERIC_READ) | READ_CONTROL | FILE_READ_ATTRIBUTES,
      write ? 0 : FILE_SHARE_READ, &sa, write ? CREATE_NEW : OPEN_EXISTING,
      FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
  DWORD count{};
  if (!Private(h.value, false)) return false;
  LARGE_INTEGER size{};
  if (write) return WriteFile(h.value, bytes, 64, &count, nullptr) && count == 64 && FlushFileBuffers(h.value);
  return GetFileSizeEx(h.value, &size) && size.QuadPart == 64 &&
         ReadFile(h.value, bytes, 64, &count, nullptr) && count == 64;
}
#else
struct Handle {
  int value;
  ~Handle() { if (value >= 0) close(value); }
};

bool Transfer(const fs::path &file, char *bytes, bool write) {
  const auto dir = file.parent_path();
  if (write && mkdir(dir.c_str(), 0700) && errno != EEXIST) return false;
  Handle folder{open(dir.c_str(), O_DIRECTORY | O_NOFOLLOW | O_RDONLY | O_CLOEXEC)};
  struct stat st{};
  if (fstat(folder.value, &st) || st.st_uid != geteuid() || (st.st_mode & 077)) return false;
  Handle key{openat(folder.value, file.filename().c_str(),
      O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK | (write ? O_CREAT | O_EXCL | O_WRONLY : O_RDONLY), 0600)};
  if (fstat(key.value, &st) || !S_ISREG(st.st_mode) || st.st_nlink != 1 ||
      st.st_uid != geteuid() || (st.st_mode & 077)) return false;
  if (write) return ::write(key.value, bytes, 64) == 64 && !fsync(key.value);
  return st.st_size == 64 && read(key.value, bytes, 64) == 64;
}
#endif
} // namespace

std::string RandomKey() {
  Bytes bytes{};
#ifdef _WIN32
  if (BCryptGenRandom(nullptr, bytes.data(), 32, BCRYPT_USE_SYSTEM_PREFERRED_RNG)) return {};
#elif defined(__APPLE__)
  arc4random_buf(bytes.data(), bytes.size());
#else
  if (getrandom(bytes.data(), bytes.size(), 0) != 32) return {};
#endif
  return Hex(bytes);
}

std::string Proof(std::string_view key, std::string_view message) {
  if (key.size() != 64) return {};
  Bytes digest{};
#ifdef _WIN32
  BCRYPT_ALG_HANDLE alg{};
  if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG)) return {};
  auto data = [](std::string_view text) {
    return reinterpret_cast<PUCHAR>(const_cast<char *>(text.data()));
  };
  const auto status = BCryptHash(alg, data(key), 64, data(message),
                                 static_cast<ULONG>(message.size()), digest.data(), 32);
  BCryptCloseAlgorithmProvider(alg, 0);
  if (status) return {};
#elif defined(__APPLE__)
  CCHmac(kCCHmacAlgSHA256, key.data(), key.size(), message.data(), message.size(), digest.data());
#else
  unsigned int length{};
  if (!HMAC(EVP_sha256(), key.data(), 64, reinterpret_cast<const unsigned char *>(message.data()),
            message.size(), digest.data(), &length) || length != 32) return {};
#endif
  return Hex(digest);
}

bool EqualProof(std::string_view left, std::string_view right) {
  if (left.size() != 64 || right.size() != 64) return false;
  volatile unsigned diff = 0;
  for (size_t i = 0; i < 64; ++i) diff = diff | (left[i] ^ right[i]);
  return diff == 0;
}

fs::path ClientKeyPath() {
#ifdef _WIN32
  const auto *path = _wgetenv(L"PERASTAGE_LIVE_AUTH_FILE");
#else
  const auto *path = std::getenv("PERASTAGE_LIVE_AUTH_FILE");
#endif
  return path ? fs::path(path) : fs::path{};
}

bool StoreKey(const fs::path &file, const std::string &key) {
  auto copy = key;
  return file.is_absolute() && key.size() == 64 && Transfer(file, copy.data(), true);
}

std::string ReadKey(const fs::path &file) {
  std::string key(64, ' ');
  if (!file.is_absolute() || !Transfer(file, key.data(), false) ||
      key.find_first_not_of("0123456789abcdef") != key.npos) return {};
  return key;
}
} // namespace perastage::local_ipc
