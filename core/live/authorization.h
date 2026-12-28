#pragma once

#include "local_access.h"
#include "local_ipc/local_ipc_contract.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <sstream>
#include <string_view>

namespace perastage::live {
// Only accept the adapter's single-command grammar, never the full console.
inline bool RemoteCommand(const std::string &text) {
  if (text == "clear") return true;
  if (text.size() > 128 || text.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789+-. E") != text.npos)
    return false;
  std::istringstream input(text);
  std::string op, axis, amount, flag;
  if (!(input >> op >> axis >> amount) || (op != "pos" && op != "rot") ||
      (axis != "x" && axis != "y" && axis != "z")) return false;
  if (amount.starts_with("++")) amount.erase(0, 2);
  double value{};
  auto end = amount.data() + amount.size();
  auto result = std::from_chars(amount.data(), end, value);
  if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(value)) return false;
  if (!(input >> flag)) return true;
  if (flag == "--local" && !(input >> flag)) return true;
  return flag == "--group" && !(input >> flag);
}

inline bool Allowed(const local_ipc::Request &request, local_access::Grants grants) {
  using Id = std::string_view;
  constexpr Id read[] = {
    "scene.summary", "scene.selection.get", "scene.objects.list", "scene.object.get",
    "scene.layers.list", "scene.groups.list", "scene.patch.status", "scene.patch.validate",
    "scene.fixture.modes", "scene.autopatch.preview", "scene.build.asset", "scene.build.assets",
    "scene.build.context", "scene.build.membership", "scene.build.properties",
    "scene.build.run.preview", "scene.build.trusses.preview"};
  constexpr Id edit[] = {
    "scene.selection.update", "scene.transform.batch", "scene.patch.update", "scene.fixture.mode",
    "scene.autopatch.apply", "scene.build.assign", "scene.build.definition.create",
    "scene.build.definition.rename", "scene.build.group.add", "scene.build.group.create",
    "scene.build.group.remove", "scene.build.group.ungroup", "scene.build.pipes.create",
    "scene.build.pipes.resize", "scene.build.rename", "scene.build.run.create",
    "scene.build.screens.create", "scene.build.trusses.create"};
  constexpr Id catalogRead[] = {
    "scene.gdtf.status", "scene.gdtf.job", "scene.gdtf.rank", "scene.gdtf.revision",
    "scene.gdtf.search", "scene.gdtf.replace.preview"};
  constexpr Id catalogWrite[] = {"scene.gdtf.cancel", "scene.gdtf.download", "scene.gdtf.refresh"};
  const auto contains = [&](const auto &ids) {
    return std::find(std::begin(ids), std::end(ids), request.value) != std::end(ids);
  };
  if (request.operation == "query")
    return contains(read) || (grants.catalog && (contains(catalogRead) ||
           request.value == "scene.build.fixtures.preview"));
  if (request.operation == "execute")
    return (grants.edit && contains(edit)) || (grants.catalog && contains(catalogWrite)) ||
           (grants.edit && grants.catalog && (request.value == "scene.gdtf.replace.apply" ||
                                              request.value == "scene.build.fixtures.create"));
  return request.operation == "command" && grants.edit && request.argumentsJson.empty() &&
         RemoteCommand(request.value);
}
} // namespace perastage::live
