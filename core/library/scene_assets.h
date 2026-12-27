#pragma once
#include "command/scene_build.h"
#include <filesystem>

namespace perastage::scene_assets {
struct Library {
  std::filesystem::path root;
  std::string source;
  std::filesystem::path dictionary;
};
using Roots = std::function<std::vector<Library>(const std::string &)>;
using command::build::Asset;
struct Row {
  Asset asset;
  std::string warning, error;
};
struct Page {
  std::vector<Row> rows;
  size_t total = 0;
};
Page Search(const Roots &, const MvrScene &, const std::string &kind, const std::string &search,
            size_t offset, size_t limit);
std::vector<Asset> Resolve(const Roots &, const MvrScene &, const std::string &kind,
                           const std::vector<std::string> &ids);
} // namespace perastage::scene_assets
