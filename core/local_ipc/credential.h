// This file is part of Perastage. License: GPL-3.0-or-later.
#pragma once
#include <filesystem>
#include <string>
#include <string_view>

namespace perastage::local_ipc {
// All secrets and nonces are 32 random bytes, encoded as lowercase hex.
std::string RandomKey();
std::string Proof(std::string_view key, std::string_view message);
bool EqualProof(std::string_view left, std::string_view right);
bool StoreKey(const std::filesystem::path &file, const std::string &key);
std::string ReadKey(const std::filesystem::path &file);
std::filesystem::path ClientKeyPath();
} // namespace perastage::local_ipc
