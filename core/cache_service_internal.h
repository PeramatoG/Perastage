#pragma once
#include "cache_service.h"

namespace CacheService::detail {
using Path = std::filesystem::path;
using Visit = std::function<void(const Path &, std::uintmax_t)>;
bool SafeDirectoryUnder(const Path &directory, const Path &userData);
bool IsOwnedCacheFile(const Path &path, const Path &root);
Result Scan(const Path &root, const Visit &visit);
bool RemoveIdle(const Path &path, std::error_code &ec);
std::future<Result> ClearOrdered(const Path &root);
Result ClearFiles(const Path &root);
} // namespace CacheService::detail
