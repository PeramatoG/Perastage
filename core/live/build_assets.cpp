#include "live/build_internal.h"

namespace perastage::live::building {
namespace {
Json Detail(const Asset &a, const std::string &kind) {
  Json out{{"asset_id", a.id}, {"source", a.source},   {"filename", a.filename},
           {"rid", a.rid},     {"sha256", a.digest},   {"manufacturer", a.manufacturer},
           {"model", a.model}, {"aliases", a.aliases}, {"default_mode", a.defaultMode},
           {"available", true}};
  if (kind == "truss")
    out["dimensions_mm"] = {a.stock.lengthMm, a.stock.widthMm, a.stock.heightMm};
  else
    for (auto &m : a.modes)
      out["modes"].push_back({{"name", m.name},
                              {"footprint", m.footprint},
                              {"unsupported_breaks", m.unsupportedBreaks}});
  return out;
}
} // namespace

Json Assets(const BuildSession &session, const MvrScene &scene, const Json &args) {
  const std::string kind = args.at("kind");
  if (args.contains("asset_id")) {
    auto assets = scene_assets::Resolve(session.libraries, scene, kind,
                                        {args.at("asset_id").get<std::string>()});
    return Detail(assets.front(), kind);
  }
  auto page = scene_assets::Search(session.libraries, scene, kind, args.value("search", ""),
                                   args.value("offset", 0u), args.value("limit", 4u));
  Json rows = Json::array();
  for (auto &row : page.rows) {
    if (!row.error.empty()) {
      rows.push_back(
          {{"filename", row.asset.filename}, {"available", false}, {"reason", row.error}});
      continue;
    }
    auto detail = Detail(row.asset, kind);
    if (!row.warning.empty())
      detail["warning"] = row.warning;
    rows.push_back(std::move(detail));
  }
  return {{"assets", rows}, {"total", page.total}};
}
} // namespace perastage::live::building
