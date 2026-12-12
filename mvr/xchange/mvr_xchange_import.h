#pragma once

#include <cstdint>
#include <filesystem>
#include <span>

namespace mvr::xchange {

// Stages a complete transfer in an operation-owned workspace for standard MVR import.
bool StageReceivedMvr(const std::filesystem::path &workspace,
                      const std::filesystem::path &fileName,
                      std::span<const std::uint8_t> bytes);

} // namespace mvr::xchange
