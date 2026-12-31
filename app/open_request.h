#pragma once

#include "filesystem_path_utils.h"
#include <algorithm>
#include <optional>
#include <vector>
#include <wx/uri.h>

namespace startup {
enum class OpenKind { Project, Mvr, Gdtf };
struct OpenRequest {
  OpenKind kind;
  std::string path;
  bool operator==(const OpenRequest &) const = default;
};

inline std::optional<OpenRequest> LocalOpen(wxString text, const std::filesystem::path &cwd) {
  if (text.size() >= 2 && ((text.StartsWith("\"") && text.EndsWith("\"")) ||
                           (text.StartsWith("'") && text.EndsWith("'"))))
    text = text.Mid(1, text.size() - 2);
  if (text.empty() || text.StartsWith("-")) return {};
  if (text.Contains("://")) {
    // wxURI accepts file://host/path as a local path on some backends.
    const auto uri = text.Lower();
    if (uri.StartsWith("file://localhost/")) text = text.Mid(16);
    else if (uri.StartsWith("file:///")) text = text.Mid(7);
    else return {};
    if (text.Contains("?") || text.Contains("#") || text.Contains("%00")) return {};
    text = wxURI::Unescape(text);
#ifdef __WXMSW__
    if (text.size() > 2 && text[0] == '/' && text[2] == ':') text = text.Mid(1);
#endif
  }
  if (text.StartsWith("//") || text.StartsWith("\\\\") || text.find(wxChar(0)) != wxString::npos)
    return {};
  const auto path = (cwd / PathUtils::PathFromUtf8(text.ToStdString(wxConvUTF8))).lexically_normal();
  const auto ext = wxString::FromUTF8(PathUtils::PathToUtf8(path.extension())).Lower();
  if (ext != ".pstg" && ext != ".mvr" && ext != ".gdtf") return {};
  return OpenRequest{ext == ".gdtf" ? OpenKind::Gdtf : ext == ".mvr" ? OpenKind::Mvr : OpenKind::Project,
                     PathUtils::PathToUtf8(path)};
}

struct OpenPlan {
  std::optional<std::string> project;
  std::vector<std::string> definitions;
  bool NeedsProject() const { return project.has_value() || definitions.empty(); }
};

// Finder takes precedence over command-line project arguments. Never restore
// a previous project when the only explicit requests are definitions.
inline OpenPlan Plan(const std::vector<OpenRequest> &finder, const std::vector<OpenRequest> &args) {
  OpenPlan plan;
  const auto &requests = finder.empty() ? args : finder;
  for (const auto &request : requests) {
    if (request.kind == OpenKind::Gdtf) {
      if (std::ranges::find(plan.definitions, request.path) == plan.definitions.end())
        plan.definitions.push_back(request.path);
    } else if (!plan.project || !finder.empty()) {
      // Keep the first CLI project or the most recent Finder project.
      plan.project = request.path;
    }
  }
  return plan;
}
} // namespace startup
