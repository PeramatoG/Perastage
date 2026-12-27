#include "library/scene_assets.h"
#include "dictionary_json_contract.h"
#include "file_import_utils.h"
#include "filesystem_path_utils.h"
#include "gdtf_fixture_category.h"
#include "gdtf_fixture_insertion_preparation.h"
#include "gdtf_resolution_resources.h"
#include "json.hpp"
#include "runtime_storage.h"
#include "scene_creation.h"
#include "trussloader.h"
#include <algorithm>
#include <fstream>
#include <set>

namespace perastage::scene_assets {
using namespace command::build;
using Json = nlohmann::json;
namespace {
namespace fs = std::filesystem;
using PathUtils::PathFromUtf8;
using PathUtils::PathToUtf8;
struct Entry {
  fs::path path;
  std::string key, source, rid, filename;
  std::vector<std::string> aliases;
  std::set<std::string> modes, categories, colors;
};

bool NoLinks(const fs::path &path) {
  if (!path.is_absolute())
    return false;
  std::error_code ec;
  auto current = path.root_path();
  for (const auto &part : path.relative_path()) {
    if (part == "..")
      return false;
    current /= part;
    if (fs::is_symlink(fs::symlink_status(current, ec)) || ec)
      return false;
  }
  return true;
}

bool Safe(const fs::path &path) {
  std::error_code ec;
  return NoLinks(path) && fs::is_regular_file(path, ec) &&
         fs::file_size(path, ec) <= 32 * 1024 * 1024 && !ec;
}

std::string Lower(std::string text) {
  for (auto &c : text)
    if (c >= 'A' && c <= 'Z')
      c += 'a' - 'A';
  return text;
}

using Entries = std::map<fs::path, Entry>;
void Add(Entries &entries, const fs::path &path, const std::string &source, std::string rid = {}) {
  if (Lower(PathToUtf8(path.extension())) != ".gdtf" || !Safe(path))
    return;
  auto &e = entries[path];
  if (!e.key.empty())
    return;
  e.path = path;
  e.source = source;
  e.rid = std::move(rid);
  e.filename = PathToUtf8(path.filename());
  auto identity = source + "|" + PathToUtf8(path);
  e.key = FileImportUtils::ComputeBytesSha256(identity.data(), identity.size());
}

void Aliases(Entries &entries, const fs::path &file, const std::string &kind, bool referencedOnly) {
  if (!Safe(file) || fs::file_size(file) > 2 * 1024 * 1024)
    return;
  std::ifstream input(file);
  const auto dictionary = Json::parse(input, nullptr, false);
  if (!dictionary.is_object())
    return;
  std::string error;
  auto rows = DictionaryJsonContract::GetEntriesForType(
      dictionary, kind == "fixture" ? "fixtures" : "trusses", error);
  if (!rows || (**rows).size() > 4096)
    return;
  for (auto &[key, row] : (**rows).items()) {
    auto field = [&](const char *id) -> std::string {
      return row.contains(id) && row[id].is_string() ? row[id].get<std::string>() : "";
    };
    auto name = row.is_string() ? row.get<std::string>() : field("file");
    if (name.empty())
      name = field("path");
    const auto path = (file.parent_path() / PathFromUtf8(name)).lexically_normal();
    if (referencedOnly && path.parent_path() == file.parent_path())
      Add(entries, path, "dictionary");
    auto it = entries.find(path);
    if (it == entries.end())
      continue;
    auto &e = it->second;
    if (e.aliases.size() < 32 && key.size() <= 256)
      e.aliases.push_back(key);
    if (!field("mode").empty())
      e.modes.insert(field("mode"));
    if (!field("category").empty())
      e.categories.insert(field("category"));
    if (!field("color").empty())
      e.colors.insert(field("color"));
  }
}

void Scan(Entries &entries, const Library &lib, const std::string &kind, size_t &budget) {
  std::error_code ec;
  if (!NoLinks(lib.root) || !fs::is_directory(fs::symlink_status(lib.root, ec)))
    return;
  if (lib.source == "dictionary")
    return Aliases(entries, lib.dictionary, kind, true);
  for (const auto &item : fs::directory_iterator(lib.root, ec)) {
    Require(budget-- > 0, "library_limit");
    const auto &path = item.path();
    Add(entries, path, lib.source);
    const auto folder = PathToUtf8(path.filename());
    if (kind != "fixture" || !folder.starts_with("share-") ||
        !fs::is_directory(item.symlink_status(ec)))
      continue;
    auto split = folder.find('-', 6);
    if (split == std::string::npos || split <= 6 || folder.size() != split + 17)
      continue;
    auto rid = folder.substr(6, split - 6);
    if (rid.find_first_not_of("0123456789") != std::string::npos)
      continue;
    for (const auto &child : fs::directory_iterator(path, ec)) {
      Require(budget-- > 0, "library_limit");
      Add(entries, child.path(), "share", rid);
    }
  }
  Aliases(entries, lib.dictionary, kind, false);
}

Entries Inventory(const Roots &roots, const MvrScene &scene, const std::string &kind) {
  Require(kind == "fixture" || kind == "truss", "invalid_kind");
  Entries entries;
  size_t budget = 4096;
  for (const auto &lib : roots(kind))
    Scan(entries, lib, kind, budget);
  auto base = PathFromUtf8(scene.basePath).lexically_normal();
  if (base.is_absolute() && base != base.root_path()) {
    std::set<std::string> bound;
    auto collect = [&](const auto &items) {
      for (auto &[id, item] : items) {
        if (!item.gdtfSpec.empty())
          bound.insert(item.gdtfSpec);
        Require(bound.size() <= 1024, "library_limit");
      }
    };
    if (kind == "fixture")
      collect(scene.fixtures);
    else
      collect(scene.trusses);
    for (const auto &spec : bound) {
      const auto relative = PathFromUtf8(spec);
      if (relative.has_root_name() && relative.root_name() != base.root_name())
        continue;
      const auto path = (base / relative).lexically_normal();
      const auto rel = path.lexically_relative(base);
      if (!rel.empty() && *rel.begin() != "..")
        Add(entries, path, "project");
    }
  }
  return entries;
}

void ReadFixture(Asset &asset, const Entry &entry, const fs::path &copy) {
  const auto profile = gdtf_resolution::ReadProfile(copy);
  Require(profile.usable, "invalid_profile");
  const auto info = gdtf::PrepareGdtfFixtureInsertion(copy);
  Require(info.success, "invalid_profile");
  asset.manufacturer = profile.manufacturer;
  asset.model = profile.model;
  for (const auto &m : profile.modes) {
    asset.modes.push_back({m.name, m.footprint, m.unsupportedBreaks});
    if (entry.modes.size() == 1 && *entry.modes.begin() == m.name)
      asset.defaultMode = m.name;
  }
  auto &f = asset.fixture;
  const auto inferred = GdtfFixtureCategory::InferFromName(profile.model);
  f.category = entry.categories.size() == 1 ? *entry.categories.begin() : inferred.category;
  creation::BindFixture(
      f, info.fixtureDisplayName, {},
      {PathToUtf8(copy), asset.filename, asset.rid.empty() ? "local" : "share", asset.rid},
      info.weightKg.value_or(0), info.powerConsumptionW,
      entry.colors.size() == 1 ? *entry.colors.begin() : info.modelColorHex);
}

Asset Pin(const Entry &e, const std::string &kind, const std::string &expected) {
  Asset a;
  a.source = e.source;
  a.filename = e.filename;
  a.aliases = e.aliases;
  a.rid = e.rid;
  Require(Safe(e.path), "stale_asset");
  a.digest = FileImportUtils::ComputeFileSha256(e.path).value_or("");
  // Alias defaults can change insertion even when package bytes stay identical.
  auto defaults = Json::array({kind, e.colors, e.categories, e.modes}).dump();
  a.id = e.key + "." + a.digest + "." +
         FileImportUtils::ComputeBytesSha256(defaults.data(), defaults.size());
  Require(!a.digest.empty() && (expected.empty() || a.id == expected), "stale_asset");
  if (!a.rid.empty())
    Require(PathToUtf8(e.path.parent_path().filename()).ends_with("-" + a.digest.substr(0, 16)),
            "stale_asset");
  runtime_storage::TemporaryWorkspace workspace("scene-build");
  Require(workspace.IsValid(), "storage_unavailable");
  auto copy = workspace.Path() / e.path.filename();
  std::error_code ec;
  Require(fs::copy_file(e.path, copy, ec) && !ec, "storage_unavailable");
  a.verify = [copy, path = e.path, hash = a.digest] {
    return Safe(path) && FileImportUtils::ComputeFileSha256(path) == hash &&
           FileImportUtils::ComputeFileSha256(copy) == hash;
  };
  Require(FileImportUtils::ComputeFileSha256(copy) == a.digest, "stale_asset");
  if (kind == "fixture")
    ReadFixture(a, e, copy);
  else {
    auto &t = a.stock;
    Require(LoadTrussGdtfInto(PathToUtf8(copy), t, workspace.Path() / "model") &&
                !t.symbolFile.empty(),
            "missing_geometry");
    for (float v : {t.lengthMm, t.widthMm, t.heightMm})
      Require(v > 0 && v <= 1000000, "invalid_dimensions");
    a.manufacturer = t.manufacturer;
    a.model = t.model;
  }
  a.lease = workspace.TransferToSceneLease();
  Require(bool(a.lease), "storage_unavailable");
  return a;
}

} // namespace

std::vector<Asset> Resolve(const Roots &roots, const MvrScene &scene, const std::string &kind,
                           const std::vector<std::string> &ids) {
  Require(ids.size() <= 4, "asset_limit");
  if (ids.empty())
    return {};
  auto entries = Inventory(roots, scene, kind);
  std::vector<Asset> assets;
  for (const auto &id : ids) {
    auto it = std::ranges::find_if(entries,
                                   [&](auto &kv) { return id.starts_with(kv.second.key + "."); });
    Require(it != entries.end(), "missing_asset");
    assets.push_back(Pin(it->second, kind, id));
  }
  return assets;
}

Page Search(const Roots &roots, const MvrScene &scene, const std::string &kind,
            const std::string &term, size_t offset, size_t limit) {
  Require(limit >= 1 && limit <= 8, "invalid_page");
  auto entries = Inventory(roots, scene, kind);
  auto search = Lower(term);
  Page page;
  for (auto &[path, e] : entries) {
    auto match = [&](const std::string &s) { return Lower(s).find(search) != std::string::npos; };
    if (!match(e.rid) && !match(e.filename) && !std::ranges::any_of(e.aliases, match))
      continue;
    if (page.total++ < offset || page.rows.size() >= limit)
      continue;
    auto &row = page.rows.emplace_back();
    try {
      row.asset = Pin(e, kind, {});
      if (e.modes.size() > 1)
        row.warning = "ambiguous_default_mode";
    } catch (const Failure &f) {
      row.asset.filename = e.filename;
      row.error = f.code;
    }
  }
  return page;
}
} // namespace perastage::scene_assets
