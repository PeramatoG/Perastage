/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#include "FixtureLabelPresentationSerialization.h"
#include "LayoutContentJson.h"
#include "LayoutTemplateSerializer.h"
#include "LayoutScaleComposition.h"

#include <array>
#include <exception>
#include <filesystem>
#include <limits>
#include <unordered_set>

namespace layouts {
namespace {
namespace fs = std::filesystem;

constexpr std::array<const char *, 7> kEventTableFieldKeys = {
    "venue", "location", "date", "stage", "version", "design", "mail"};

constexpr int kFrameMinPosition = -200000;
constexpr int kFrameMaxPosition = 200000;
constexpr int kFrameMinSize = 0;
constexpr int kFrameMaxSize = 200000;
constexpr int kViewportMin = 0;
constexpr int kViewportMax = 200000;
constexpr int kCameraMinView = 0;
constexpr int kCameraMaxView = 2;
constexpr float kZoomMin = 0.01f;
constexpr float kZoomMax = 1000.0f;
constexpr float kColorMin = 0.0f;
constexpr float kColorMax = 1.0f;
constexpr float kFontSizeMin = 0.1f;
constexpr float kFontSizeMax = 1000.0f;
constexpr float kOffsetDistanceMin = -1000.0f;
constexpr float kOffsetDistanceMax = 1000.0f;
constexpr float kOffsetAngleMin = -3600.0f;
constexpr float kOffsetAngleMax = 3600.0f;
constexpr float kAspectRatioMin = 0.01f;
constexpr float kAspectRatioMax = 100.0f;
constexpr const char *kImagePathPolicy = "package_project_resources";
thread_local LayoutTemplateImportReport *g_activeImportReport = nullptr;

struct ParseContext {
  LayoutTemplateImportReport *report = nullptr;
  std::string location;
};

void AddWarning(const ParseContext &ctx, const std::string &message) {
  if (ctx.report == nullptr)
    return;
  if (ctx.location.empty()) {
    ctx.report->warnings.push_back(message);
    return;
  }
  ctx.report->warnings.push_back(ctx.location + ": " + message);
}

ParseContext ChildContext(const ParseContext &ctx, const std::string &suffix) {
  if (ctx.location.empty())
    return ParseContext{ctx.report, suffix};
  return ParseContext{ctx.report, ctx.location + suffix};
}

template <typename T>
T ClampValue(T value, T minValue, T maxValue, const ParseContext &ctx,
             const char *fieldName) {
  if (value < minValue) {
    AddWarning(ctx, std::string("Clamped '") + fieldName + "' to minimum value.");
    return minValue;
  }
  if (value > maxValue) {
    AddWarning(ctx, std::string("Clamped '") + fieldName + "' to maximum value.");
    return maxValue;
  }
  return value;
}

std::string PageSizeToString(print::PageSize size) {
  switch (size) {
  case print::PageSize::A3:
    return "A3";
  case print::PageSize::A4:
  default:
    return "A4";
  }
}

print::PageSize PageSizeFromString(const std::string &value) {
  if (value == "A3")
    return print::PageSize::A3;
  return print::PageSize::A4;
}

void WriteAppearance(nlohmann::json &element, const LayoutElementAppearance &appearance) {
  nlohmann::json data = nlohmann::json::object();
  if (appearance.outline) data["outline"] = *appearance.outline;
  if (appearance.outlineColor) data["outlineColor"] = *appearance.outlineColor;
  if (appearance.outlineWidthPt) data["outlineWidthPt"] = *appearance.outlineWidthPt;
  if (appearance.solidBackground) data["solidBackground"] = *appearance.solidBackground;
  if (appearance.backgroundColor) data["backgroundColor"] = *appearance.backgroundColor;
  if (!data.empty()) element["appearance"] = std::move(data);
}

void ReadAppearance(const nlohmann::json &element, LayoutElementAppearance &appearance) {
  const auto data = element.find("appearance");
  if (data == element.end() || !data->is_object()) return;
  const auto readColor = [&](const char *key) -> std::optional<LayoutColor> {
    const auto value = data->find(key);
    if (value == data->end() || !value->is_array() || value->size() != 3) return std::nullopt;
    LayoutColor color{};
    for (std::size_t i = 0; i < color.size(); ++i) {
      const auto &channel = (*value)[i];
      if (!channel.is_number_integer()) return std::nullopt;
      const double number = channel.get<double>();
      if (number < 0 || number > 255) return std::nullopt;
      color[i] = static_cast<std::uint8_t>(number);
    }
    return color;
  };
  if (auto v = data->find("outline"); v != data->end() && v->is_boolean())
    appearance.outline = v->get<bool>();
  if (auto v = data->find("solidBackground"); v != data->end() && v->is_boolean())
    appearance.solidBackground = v->get<bool>();
  if (auto v = data->find("outlineWidthPt"); v != data->end() && v->is_number()) {
    const double width = v->get<double>();
    if (IsLayoutOutlineWidth(width)) appearance.outlineWidthPt = width;
  }
  appearance.outlineColor = readColor("outlineColor");
  appearance.backgroundColor = readColor("backgroundColor");
}

nlohmann::json ToJson(const Layout2DViewDefinition &view) {
  const auto &frame = view.frame;
  const auto &camera = view.camera;
  const auto &options = view.renderOptions;
  const auto &layers = view.layers;
  nlohmann::json result = {
      {"id", view.id},
      {"zIndex", view.zIndex},
      {"frame",
       {{"x", frame.x}, {"y", frame.y}, {"width", frame.width}, {"height", frame.height}}},
      {"drawFrame", view.drawFrame},
      {"viewport", {{"mode", view.scaleMode == ViewportScaleMode::Fixed ? "fixed" : "free"},
                    {"physical", view.physicalScale ? nlohmann::json{
                      {"denominator", view.physicalScale->denominator},
                      {"centerX", view.physicalScale->centerX},
                      {"centerY", view.physicalScale->centerY}} : nlohmann::json(nullptr)},
                    {"frameResidual", {view.frameResidual.x, view.frameResidual.y,
                       view.frameResidual.width, view.frameResidual.height}}}},
      {"camera",
       {{"offsetPixelsX", camera.offsetPixelsX},
        {"offsetPixelsY", camera.offsetPixelsY},
        {"zoom", camera.zoom},
        {"viewportWidth", camera.viewportWidth},
        {"viewportHeight", camera.viewportHeight},
        {"view", camera.view}}},
      {"renderOptions",
       [&options]() {
         nlohmann::json renderOptions{{"renderMode", options.renderMode},
                                      {"darkMode", options.darkMode},
                                      {"showGrid", options.showGrid},
                                      {"showDimensions", options.showDimensions},
                                      {"gridStyle", options.gridStyle},
                                      {"gridColorR", options.gridColorR},
                                      {"gridColorG", options.gridColorG},
                                      {"gridColorB", options.gridColorB},
                                      {"gridDrawAbove", options.gridDrawAbove},
                                      {"gridSpacingMeters", options.gridSpacingMeters},
                                      {"showRuler", options.showRuler},
                                      {"rulerColorR", options.rulerColorR},
                                      {"rulerColorG", options.rulerColorG},
                                      {"rulerColorB", options.rulerColorB},
                                      {"showLabelName", options.showLabelName},
                                      {"showLabelId", options.showLabelId},
                                      {"showLabelDmx", options.showLabelDmx},
                                      {"labelFontSizeName", options.labelFontSizeName},
                                      {"labelFontSizeId", options.labelFontSizeId},
                                      {"labelFontSizeDmx", options.labelFontSizeDmx},
                                      {"labelOffsetDistance", options.labelOffsetDistance},
                                      {"labelOffsetAngle", options.labelOffsetAngle}};
         if (options.forceBottomViewForTopFixtures.has_value()) {
           renderOptions["forceBottomViewForTopFixtures"] =
               options.forceBottomViewForTopFixtures.value();
         }
         return renderOptions;
       }()},
      {"layers",
       FilterJson(layers)},
  };
  if (view.scaleMode == ViewportScaleMode::Free && !view.physicalScale &&
      view.frameResidual.x == 0 && view.frameResidual.y == 0 &&
      view.frameResidual.width == 0 && view.frameResidual.height == 0)
    result.erase("viewport");
  const auto labels = LabelPresentationJson(view.labelPresentation);
  if (!labels.empty()) result["fixtureLabels"] = labels;
  WriteAppearance(result, view.appearance);
  return result;
}

nlohmann::json ToJson(const LayoutLegendDefinition &legend) {
  const auto &frame = legend.frame;
  nlohmann::json itemSettings = nlohmann::json::array();
  for (const auto &item : legend.itemSettings) {
    itemSettings.push_back({
        {"typeName", item.typeName},
        {"visible", item.visible},
        {"showBottomSymbol", item.showBottomSymbol},
        {"showFrontSymbol", item.showFrontSymbol},
        {"showSideSymbol", item.showSideSymbol},
        {"customName", item.customName},
    });
  }

  nlohmann::json data{{"id", legend.id},
          {"zIndex", legend.zIndex},
          {"frame",
           {{"x", frame.x},
            {"y", frame.y},
            {"width", frame.width},
            {"height", frame.height}}},
          {"showChannelColumn", legend.showChannelColumn},
          {"itemSettings", std::move(itemSettings)}};
  if (legend.options != LegendOptions{}) data["options"] = OptionsJson(legend.options);
  if (!legend.fontFamily.empty()) data["fontFamily"] = legend.fontFamily;
  WriteAppearance(data, legend.appearance);
  return data;
}

nlohmann::json ToJson(const LayoutEventTableDefinition &table) {
  const auto &frame = table.frame;
  nlohmann::json fields = nlohmann::json::object();
  for (size_t idx = 0; idx < table.fields.size(); ++idx)
    fields[kEventTableFieldKeys[idx]] = table.fields[idx];

  nlohmann::json data{{"id", table.id},
          {"zIndex", table.zIndex},
          {"frame",
           {{"x", frame.x},
            {"y", frame.y},
            {"width", frame.width},
            {"height", frame.height}}},
          {"fields", std::move(fields)}};
  if (!table.fontFamily.empty()) data["fontFamily"] = table.fontFamily;
  WriteAppearance(data, table.appearance);
  return data;
}

nlohmann::json ToJson(const LayoutTextDefinition &text) {
  const auto &frame = text.frame;
  nlohmann::json data{
      {"id", text.id},
      {"zIndex", text.zIndex},
      {"frame",
       {{"x", frame.x},
        {"y", frame.y},
        {"width", frame.width},
        {"height", frame.height}}},
      {"text", text.text},
      {"solidBackground", text.solidBackground},
      {"drawFrame", text.drawFrame}};
  if (!text.richText.empty())
    data["richText"] = text.richText;
  if (text.wrapText) data["wrapText"] = *text.wrapText;
  if (text.useRichTextColors) data["useRichTextColors"] = true;
  WriteAppearance(data, text.appearance);
  return data;
}

// Serializes a layout image element including packaged resource metadata.
nlohmann::json ToJson(const LayoutImageDefinition &image) {
  const auto &frame = image.frame;
  nlohmann::json data{{"id", image.id},
                      {"zIndex", image.zIndex},
                      {"frame",
                       {{"x", frame.x},
                        {"y", frame.y},
                        {"width", frame.width},
                        {"height", frame.height}}},
                      {"path", image.imagePath},
                      {"aspectRatio", image.aspectRatio}};
  if (!image.originalImagePath.empty())
    data["originalPath"] = image.originalImagePath;
  if (!image.projectResourcePath.empty())
    data["projectResource"] = image.projectResourcePath;
  WriteAppearance(data, image.appearance);
  return data;
}

nlohmann::json ToJson(const LayoutScaleAnnotation &item) {
  nlohmann::json data{{"id", item.id}, {"zIndex", item.zIndex}, {"viewportId", item.source.id},
      {"x", item.x}, {"y", item.y}, {"presentation", static_cast<int>(item.presentation)},
      {"units", static_cast<int>(item.units)}, {"distanceMeters", item.distanceMeters},
      {"subdivisions", item.subdivisions}, {"font", item.font}, {"fontSize", item.fontSize},
      {"barHeight", item.barHeight}, {"textColor", item.ink}, {"darkColor", item.dark},
      {"lightColor", item.light}, {"prefix", item.prefix}};
  if (item.ambiguousSource) data["ambiguousViewport"] = true;
  if (item.paperLengthPt) data["paperLengthPt"] = *item.paperLengthPt;
  if (item.twoSided) data["twoSided"] = true;
  if (item.verticalLabels) data["verticalLabels"] = true;
  if (item.labelsAbove) data["labelsAbove"] = true;
  WriteAppearance(data, item.appearance);
  return data;
}

bool ParseScaleAnnotation(const nlohmann::json &value, LayoutScaleAnnotation &item,
                          const ParseContext &) {
  if (!value.is_object()) return false;
  try {
    item.id = value.value("id", 0);
    item.zIndex = value.value("zIndex", 0);
    item.ambiguousSource = value.value("ambiguousViewport", false);
    if (const auto source = value.find("viewportId"); source != value.end()) {
      // Numeric narrowing in the JSON reader must not turn a bad ID into a link.
      if (source->is_number_integer() && *source >= 0 &&
          *source <= std::numeric_limits<int>::max())
        item.source.id = source->get<int>();
      else
        item.ambiguousSource = true;
    }
    item.x = value.value("x", 0.0);
    item.y = value.value("y", 0.0);
    item.presentation = static_cast<ScalePresentation>(value.value("presentation", 1));
    item.units = static_cast<ScaleUnits>(value.value("units", 0));
    item.distanceMeters = value.value("distanceMeters", item.distanceMeters);
    if (const auto length = value.find("paperLengthPt"); length != value.end())
      item.paperLengthPt = length->get<double>();
    item.subdivisions = value.value("subdivisions", item.subdivisions);
    item.twoSided = value.value("twoSided", false);
    item.verticalLabels = value.value("verticalLabels", false);
    item.labelsAbove = value.value("labelsAbove", false);
    item.font = value.value("font", item.font);
    item.fontSize = value.value("fontSize", item.fontSize);
    item.barHeight = value.value("barHeight", item.barHeight);
    item.ink = value.value("textColor", item.ink);
    item.dark = value.value("darkColor", item.dark);
    item.light = value.value("lightColor", item.light);
    item.prefix = value.value("prefix", item.prefix);
    ReadAppearance(value, item.appearance);
    return ValidScaleAnnotation(item);
  } catch (const nlohmann::json::exception &) {
    return false;
  }
}

void ReadBoolArray(const nlohmann::json &obj, const char *key,
                   std::array<bool, 3> &out, const ParseContext &ctx) {
  auto it = obj.find(key);
  if (it == obj.end())
    return;
  if (!it->is_array()) {
    AddWarning(ctx, std::string("Ignored '") + key + "' because it is not an array.");
    return;
  }
  if (it->size() != out.size())
    AddWarning(ctx, std::string("Expected '") + key + "' array size 3.");

  for (size_t idx = 0; idx < out.size() && idx < it->size(); ++idx) {
    const auto &entry = (*it)[idx];
    if (entry.is_boolean())
      out[idx] = entry.get<bool>();
  }
}

void ReadFloatArray(const nlohmann::json &obj, const char *key,
                    std::array<float, 3> &out, float minValue,
                    float maxValue, const ParseContext &ctx) {
  auto it = obj.find(key);
  if (it == obj.end())
    return;
  if (!it->is_array()) {
    AddWarning(ctx, std::string("Ignored '") + key + "' because it is not an array.");
    return;
  }
  if (it->size() != out.size())
    AddWarning(ctx, std::string("Expected '") + key + "' array size 3.");

  for (size_t idx = 0; idx < out.size() && idx < it->size(); ++idx) {
    const auto &entry = (*it)[idx];
    if (entry.is_number()) {
      out[idx] = ClampValue(entry.get<float>(), minValue, maxValue, ctx, key);
    }
  }
}

void ReadFrame(const nlohmann::json &obj, Layout2DViewFrame &frame,
               const ParseContext &ctx) {
  if (auto it = obj.find("x"); it != obj.end() && it->is_number_integer())
    frame.x = ClampValue(it->get<int>(), kFrameMinPosition, kFrameMaxPosition,
                         ctx, "frame.x");
  if (auto it = obj.find("y"); it != obj.end() && it->is_number_integer())
    frame.y = ClampValue(it->get<int>(), kFrameMinPosition, kFrameMaxPosition,
                         ctx, "frame.y");
  if (auto it = obj.find("width"); it != obj.end() && it->is_number_integer())
    frame.width = ClampValue(it->get<int>(), kFrameMinSize, kFrameMaxSize, ctx,
                             "frame.width");
  if (auto it = obj.find("height"); it != obj.end() && it->is_number_integer())
    frame.height = ClampValue(it->get<int>(), kFrameMinSize, kFrameMaxSize, ctx,
                              "frame.height");
}

void ReadCamera(const nlohmann::json &obj, Layout2DViewCameraState &camera,
                const ParseContext &ctx) {
  if (auto it = obj.find("offsetPixelsX"); it != obj.end() && it->is_number())
    camera.offsetPixelsX = it->get<float>();
  if (auto it = obj.find("offsetPixelsY"); it != obj.end() && it->is_number())
    camera.offsetPixelsY = it->get<float>();
  if (auto it = obj.find("zoom"); it != obj.end() && it->is_number())
    camera.zoom = ClampValue(it->get<float>(), kZoomMin, kZoomMax, ctx,
                             "camera.zoom");
  if (auto it = obj.find("viewportWidth");
      it != obj.end() && it->is_number_integer())
    camera.viewportWidth = ClampValue(it->get<int>(), kViewportMin,
                                      kViewportMax, ctx, "camera.viewportWidth");
  if (auto it = obj.find("viewportHeight");
      it != obj.end() && it->is_number_integer())
    camera.viewportHeight = ClampValue(it->get<int>(), kViewportMin,
                                       kViewportMax, ctx,
                                       "camera.viewportHeight");
  if (auto it = obj.find("view"); it != obj.end() && it->is_number_integer())
    camera.view = ClampValue(it->get<int>(), kCameraMinView, kCameraMaxView, ctx,
                             "camera.view");
}

void ReadRenderOptions(const nlohmann::json &obj,
                       Layout2DViewRenderOptions &options,
                       const ParseContext &ctx) {
  if (auto it = obj.find("renderMode"); it != obj.end() && it->is_number_integer())
    options.renderMode = it->get<int>();
  if (auto it = obj.find("darkMode"); it != obj.end() && it->is_boolean())
    options.darkMode = it->get<bool>();
  if (auto it = obj.find("forceBottomViewForTopFixtures");
      it != obj.end() && it->is_boolean())
    options.forceBottomViewForTopFixtures = it->get<bool>();
  if (auto it = obj.find("showDimensions"); it != obj.end() && it->is_boolean())
    options.showDimensions = it->get<bool>();
  if (auto it = obj.find("showGrid"); it != obj.end() && it->is_boolean())
    options.showGrid = it->get<bool>();
  if (auto it = obj.find("gridStyle"); it != obj.end() && it->is_number_integer())
    options.gridStyle = it->get<int>();
  if (auto it = obj.find("gridColorR"); it != obj.end() && it->is_number())
    options.gridColorR = ClampValue(it->get<float>(), kColorMin, kColorMax, ctx,
                                    "renderOptions.gridColorR");
  if (auto it = obj.find("gridColorG"); it != obj.end() && it->is_number())
    options.gridColorG = ClampValue(it->get<float>(), kColorMin, kColorMax, ctx,
                                    "renderOptions.gridColorG");
  if (auto it = obj.find("gridColorB"); it != obj.end() && it->is_number())
    options.gridColorB = ClampValue(it->get<float>(), kColorMin, kColorMax, ctx,
                                    "renderOptions.gridColorB");
  if (auto it = obj.find("gridDrawAbove"); it != obj.end() && it->is_boolean())
    options.gridDrawAbove = it->get<bool>();
  if (auto it = obj.find("gridSpacingMeters"); it != obj.end() && it->is_number())
    options.gridSpacingMeters = ClampValue(it->get<float>(), 0.01f, 1000.0f, ctx,
                                           "renderOptions.gridSpacingMeters");
  if (auto legacy = obj.find("gridSizeMeters");
      legacy != obj.end() && legacy->is_number())
    options.gridSpacingMeters = ClampValue(legacy->get<float>(), 0.01f, 1000.0f,
                                           ctx, "renderOptions.gridSizeMeters");
  if (auto it = obj.find("showRuler"); it != obj.end() && it->is_boolean())
    options.showRuler = it->get<bool>();
  ReadFloatArray(obj, "rulerColorR", options.rulerColorR, kColorMin, kColorMax,
                 ctx);
  ReadFloatArray(obj, "rulerColorG", options.rulerColorG, kColorMin, kColorMax,
                 ctx);
  ReadFloatArray(obj, "rulerColorB", options.rulerColorB, kColorMin, kColorMax,
                 ctx);

  ReadBoolArray(obj, "showLabelName", options.showLabelName, ctx);
  ReadBoolArray(obj, "showLabelId", options.showLabelId, ctx);
  ReadBoolArray(obj, "showLabelDmx", options.showLabelDmx, ctx);

  if (auto it = obj.find("labelFontSizeName"); it != obj.end() && it->is_number())
    options.labelFontSizeName = ClampValue(it->get<float>(), kFontSizeMin,
                                           kFontSizeMax, ctx,
                                           "renderOptions.labelFontSizeName");
  if (auto it = obj.find("labelFontSizeId"); it != obj.end() && it->is_number())
    options.labelFontSizeId = ClampValue(it->get<float>(), kFontSizeMin,
                                         kFontSizeMax, ctx,
                                         "renderOptions.labelFontSizeId");
  if (auto it = obj.find("labelFontSizeDmx"); it != obj.end() && it->is_number())
    options.labelFontSizeDmx = ClampValue(it->get<float>(), kFontSizeMin,
                                          kFontSizeMax, ctx,
                                          "renderOptions.labelFontSizeDmx");

  ReadFloatArray(obj, "labelOffsetDistance", options.labelOffsetDistance,
                 kOffsetDistanceMin, kOffsetDistanceMax, ctx);
  ReadFloatArray(obj, "labelOffsetAngle", options.labelOffsetAngle,
                 kOffsetAngleMin, kOffsetAngleMax, ctx);
}

void ReadLayers(const nlohmann::json &obj, Layout2DViewLayers &layers,
                const ParseContext &ctx) {
  layers.hiddenLayers.clear();
  layers.hiddenFixtureTypes.clear();
  ReadFilter(obj, layers, true);

  if (auto it = obj.find("hiddenLayers"); it != obj.end()) {
    if (!it->is_array()) {
      AddWarning(ctx, "Ignored 'hiddenLayers' because it is not an array.");
    } else {
      std::unordered_set<std::string> dedupe;
      for (const auto &entry : *it) {
        if (!entry.is_string())
          continue;
        std::string layerName = entry.get<std::string>();
        if (layerName.empty())
          continue;
        if (dedupe.insert(layerName).second)
          layers.hiddenLayers.push_back(std::move(layerName));
      }
    }
  }

  if (auto it = obj.find("hiddenFixtureTypes"); it != obj.end()) {
    if (!it->is_array()) {
      AddWarning(ctx, "Ignored 'hiddenFixtureTypes' because it is not an array.");
    } else {
      std::unordered_set<std::string> dedupe;
      for (const auto &entry : *it) {
        if (!entry.is_string())
          continue;
        std::string typeName = entry.get<std::string>();
        if (dedupe.insert(typeName).second)
          layers.hiddenFixtureTypes.push_back(std::move(typeName));
      }
    }
  }
}

bool ParseLayout2DView(const nlohmann::json &value, Layout2DViewDefinition &out,
                       const ParseContext &ctx) {
  if (!value.is_object())
    return false;
  ReadAppearance(value, out.appearance);

  if (auto idIt = value.find("id"); idIt != value.end() && idIt->is_number_integer())
    out.id = idIt->get<int>();
  if (auto zIt = value.find("zIndex"); zIt != value.end() && zIt->is_number_integer())
    out.zIndex = zIt->get<int>();
  if (auto drawFrameIt = value.find("drawFrame");
      drawFrameIt != value.end() && drawFrameIt->is_boolean())
    out.drawFrame = drawFrameIt->get<bool>();

  auto frameIt = value.find("frame");
  if (frameIt != value.end() && frameIt->is_object())
    ReadFrame(*frameIt, out.frame, ctx);

  if (auto it = value.find("viewport"); it != value.end()) {
    const auto &v = *it;
    if (frameIt == value.end() || !frameIt->is_object())
      throw std::invalid_argument("Viewport metadata requires a document frame.");
    for (const auto *key : {"x", "y", "width", "height"})
      if (!frameIt->at(key).is_number_integer())
        throw std::invalid_argument("Viewport frame fields must be integer document points with fractional residuals.");
    ValidateViewportFrame({frameIt->at("x").get<double>(), frameIt->at("y").get<double>(),
        frameIt->at("width").get<double>(), frameIt->at("height").get<double>()});
    const auto mode = v.at("mode").get<std::string>();
    if (mode != "fixed" && mode != "free")
      throw std::invalid_argument("Unsupported Layout viewport scale mode.");
    out.scaleMode = mode == "fixed" ? ViewportScaleMode::Fixed : ViewportScaleMode::Free;
    if (v.contains("physical") && !v.at("physical").is_null()) {
      const auto &p = v.at("physical");
      out.physicalScale = PhysicalViewport{p.at("denominator").get<double>(),
          p.at("centerX").get<double>(), p.at("centerY").get<double>()};
    }
    if (v.contains("frameResidual")) {
      const auto r = v.at("frameResidual").get<std::array<double,4>>();
      out.frameResidual = {r[0], r[1], r[2], r[3]};
    }
    ValidateViewport(out);
  }
  auto cameraIt = value.find("camera");
  if (cameraIt != value.end() && cameraIt->is_object()) {
    if (out.scaleMode == ViewportScaleMode::Fixed && cameraIt->contains("view")) {
      const int orientation = cameraIt->at("view").get<int>();
      if (orientation < 0 || orientation > 2)
        throw std::invalid_argument("Fixed scale supports Top, Front and Side orientations.");
    }
    ReadCamera(*cameraIt, out.camera, ctx);
  }

  auto renderIt = value.find("renderOptions");
  if (renderIt != value.end() && renderIt->is_object())
    ReadRenderOptions(*renderIt, out.renderOptions, ctx);

  if (value.contains("fixtureLabels")) out.labelPresentation = ReadLabelPresentation(value.at("fixtureLabels"));
  auto layersIt = value.find("layers");
  if (layersIt != value.end() && layersIt->is_object())
    ReadLayers(*layersIt, out.layers, ctx);
  return true;
}

bool ParseLayoutLegend(const nlohmann::json &value, LayoutLegendDefinition &out,
                       const ParseContext &ctx) {
  if (!value.is_object())
    return false;
  ReadAppearance(value, out.appearance);

  if (auto idIt = value.find("id"); idIt != value.end() && idIt->is_number_integer())
    out.id = idIt->get<int>();
  if (auto zIt = value.find("zIndex"); zIt != value.end() && zIt->is_number_integer())
    out.zIndex = zIt->get<int>();
  if (const auto family = value.find("fontFamily"); family != value.end() && family->is_string())
    out.fontFamily = family->get<std::string>();
  auto frameIt = value.find("frame");
  if (frameIt != value.end() && frameIt->is_object())
    ReadFrame(*frameIt, out.frame, ctx);
  if (value.contains("options")) ReadOptions(value["options"], out.options);
  if (auto channelIt = value.find("showChannelColumn");
      channelIt != value.end() && channelIt->is_boolean()) {
    out.showChannelColumn = channelIt->get<bool>();
  }
  if (auto itemSettingsIt = value.find("itemSettings");
      itemSettingsIt != value.end()) {
    if (!itemSettingsIt->is_array()) {
      AddWarning(ctx, "Ignored legend 'itemSettings' because it is not an array.");
    } else {
      out.itemSettings.clear();
      out.itemSettings.reserve(itemSettingsIt->size());
      for (const auto &entry : *itemSettingsIt) {
        if (!entry.is_object())
          continue;
        LayoutLegendDefinition::ItemSettings item;
        if (auto typeIt = entry.find("typeName");
            typeIt != entry.end() && typeIt->is_string()) {
          item.typeName = typeIt->get<std::string>();
        }
        if (item.typeName.empty())
          continue;
        if (auto visibleIt = entry.find("visible");
            visibleIt != entry.end() && visibleIt->is_boolean()) {
          item.visible = visibleIt->get<bool>();
        }
        if (auto bottomIt = entry.find("showBottomSymbol");
            bottomIt != entry.end() && bottomIt->is_boolean()) {
          item.showBottomSymbol = bottomIt->get<bool>();
        }
        if (auto frontIt = entry.find("showFrontSymbol");
            frontIt != entry.end() && frontIt->is_boolean()) {
          item.showFrontSymbol = frontIt->get<bool>();
        }
        if (auto sideIt = entry.find("showSideSymbol");
            sideIt != entry.end() && sideIt->is_boolean()) {
          item.showSideSymbol = sideIt->get<bool>();
        }
        if (auto customIt = entry.find("customName");
            customIt != entry.end() && customIt->is_string()) {
          item.customName = customIt->get<std::string>();
        }
        out.itemSettings.push_back(std::move(item));
      }
    }
  }
  return true;
}

void ReadEventTableFields(const nlohmann::json &obj,
                          std::array<std::string, 7> &out) {
  if (!obj.is_object())
    return;

  for (size_t idx = 0; idx < out.size(); ++idx) {
    const auto *key = kEventTableFieldKeys[idx];
    if (auto it = obj.find(key); it != obj.end() && it->is_string())
      out[idx] = it->get<std::string>();
  }
}

bool ParseLayoutEventTable(const nlohmann::json &value,
                           LayoutEventTableDefinition &out,
                           const ParseContext &ctx) {
  if (!value.is_object())
    return false;
  ReadAppearance(value, out.appearance);

  if (auto idIt = value.find("id"); idIt != value.end() && idIt->is_number_integer())
    out.id = idIt->get<int>();
  if (auto zIt = value.find("zIndex"); zIt != value.end() && zIt->is_number_integer())
    out.zIndex = zIt->get<int>();
  if (const auto family = value.find("fontFamily"); family != value.end() && family->is_string())
    out.fontFamily = family->get<std::string>();
  auto frameIt = value.find("frame");
  if (frameIt != value.end() && frameIt->is_object())
    ReadFrame(*frameIt, out.frame, ctx);
  auto fieldsIt = value.find("fields");
  if (fieldsIt != value.end())
    ReadEventTableFields(*fieldsIt, out.fields);
  return true;
}

bool ParseLayoutText(const nlohmann::json &value, LayoutTextDefinition &out,
                     const ParseContext &ctx) {
  if (!value.is_object())
    return false;
  ReadAppearance(value, out.appearance);

  if (auto idIt = value.find("id"); idIt != value.end() && idIt->is_number_integer())
    out.id = idIt->get<int>();
  if (auto zIt = value.find("zIndex"); zIt != value.end() && zIt->is_number_integer())
    out.zIndex = zIt->get<int>();
  auto frameIt = value.find("frame");
  if (frameIt != value.end() && frameIt->is_object())
    ReadFrame(*frameIt, out.frame, ctx);
  if (auto textIt = value.find("text"); textIt != value.end() && textIt->is_string())
    out.text = textIt->get<std::string>();
  if (auto richIt = value.find("richText"); richIt != value.end() && richIt->is_string())
    out.richText = richIt->get<std::string>();
  if (auto it = value.find("wrapText"); it != value.end() && it->is_boolean())
    out.wrapText = it->get<bool>();
  if (auto it = value.find("useRichTextColors"); it != value.end() && it->is_boolean())
    out.useRichTextColors = it->get<bool>();
  if (auto bgIt = value.find("solidBackground");
      bgIt != value.end() && bgIt->is_boolean())
    out.solidBackground = bgIt->get<bool>();
  if (auto drawFrameIt = value.find("drawFrame");
      drawFrameIt != value.end() && drawFrameIt->is_boolean())
    out.drawFrame = drawFrameIt->get<bool>();
  return true;
}

// Parses a layout image element including packaged resource metadata.
bool ParseLayoutImage(const nlohmann::json &value, LayoutImageDefinition &out,
                      const ParseContext &ctx) {
  if (!value.is_object())
    return false;
  ReadAppearance(value, out.appearance);

  if (auto idIt = value.find("id"); idIt != value.end() && idIt->is_number_integer())
    out.id = idIt->get<int>();
  if (auto zIt = value.find("zIndex"); zIt != value.end() && zIt->is_number_integer())
    out.zIndex = zIt->get<int>();
  auto frameIt = value.find("frame");
  if (frameIt != value.end() && frameIt->is_object())
    ReadFrame(*frameIt, out.frame, ctx);
  if (auto pathIt = value.find("path"); pathIt != value.end() && pathIt->is_string()) {
    out.imagePath = pathIt->get<std::string>();
    if (!out.imagePath.empty() && !fs::exists(fs::path(out.imagePath)) &&
        value.find("projectResource") == value.end())
      AddWarning(ctx, "Image path does not exist. Path kept as-is by policy.");
  }
  if (auto originalIt = value.find("originalPath");
      originalIt != value.end() && originalIt->is_string())
    out.originalImagePath = originalIt->get<std::string>();
  if (auto resourceIt = value.find("projectResource");
      resourceIt != value.end() && resourceIt->is_string())
    out.projectResourcePath = resourceIt->get<std::string>();
  if (auto ratioIt = value.find("aspectRatio");
      ratioIt != value.end() && ratioIt->is_number())
    out.aspectRatio = ClampValue(ratioIt->get<float>(), kAspectRatioMin,
                                 kAspectRatioMax, ctx, "image.aspectRatio");
  return true;
}

bool ParseLegacySingleView(const nlohmann::json &value, LayoutDefinition &out,
                           const ParseContext &ctx) {
  const auto viewStateIt = value.find("view2dState");
  if (viewStateIt == value.end() || !viewStateIt->is_object())
    return true;

  const auto &viewObj = *viewStateIt;
  Layout2DViewDefinition view;
  Layout2DViewCameraState camera;
  Layout2DViewRenderOptions options;
  Layout2DViewLayers layers;

  ReadCamera(viewObj, camera, ChildContext(ctx, ".view2dState"));
  ReadRenderOptions(viewObj, options, ChildContext(ctx, ".view2dState"));

  if (auto it = viewObj.find("hiddenLayers"); it != viewObj.end() && it->is_array()) {
    for (const auto &entry : *it) {
      if (entry.is_string())
        layers.hiddenLayers.push_back(entry.get<std::string>());
    }
  }
  if (auto it = viewObj.find("hiddenFixtureTypes");
      it != viewObj.end() && it->is_array()) {
    for (const auto &entry : *it) {
      if (entry.is_string())
        layers.hiddenFixtureTypes.push_back(entry.get<std::string>());
    }
  }

  Layout2DViewFrame frame;
  if (auto it = viewObj.find("frameWidth"); it != viewObj.end() && it->is_number_integer())
    frame.width = ClampValue(it->get<int>(), kFrameMinSize, kFrameMaxSize, ctx,
                             "view2dState.frameWidth");
  if (auto it = viewObj.find("frameHeight");
      it != viewObj.end() && it->is_number_integer())
    frame.height = ClampValue(it->get<int>(), kFrameMinSize, kFrameMaxSize, ctx,
                              "view2dState.frameHeight");

  view.frame = frame;
  view.camera = camera;
  view.renderOptions = options;
  view.layers = std::move(layers);
  out.view2dViews.push_back(std::move(view));
  return true;
}

template <typename T, typename ParseFn>
void ParseElementArray(const nlohmann::json &layoutValue, const char *key,
                       std::vector<T> &target,
                       LayoutTemplateImportReport::ElementStats *stats,
                       bool &hasZIndex, const ParseContext &ctx,
                       ParseFn parseFn) {
  target.clear();
  auto entriesIt = layoutValue.find(key);
  if (entriesIt == layoutValue.end())
    return;
  if (!entriesIt->is_array()) {
    AddWarning(ctx, std::string("Ignored '") + key + "' because it is not an array.");
    return;
  }

  for (size_t idx = 0; idx < entriesIt->size(); ++idx) {
    const auto &entry = (*entriesIt)[idx];
    ParseContext entryCtx = ChildContext(ctx, std::string(".") + key + "[" +
                                                  std::to_string(idx) + "]");
    if (entry.is_object() && entry.find("zIndex") != entry.end())
      hasZIndex = true;

    T element;
    if (!parseFn(entry, element, entryCtx)) {
      if (stats != nullptr)
        ++stats->skipped;
      AddWarning(entryCtx, "Skipped element because it is not a valid object.");
      continue;
    }

    if (stats != nullptr)
      ++stats->imported;

    bool replaced = false;
    if (element.id > 0) {
      for (auto &existing : target) {
        if (existing.id == element.id) {
          existing = element;
          replaced = true;
          break;
        }
      }
    }
    if (!replaced)
      target.push_back(std::move(element));
  }
}

} // namespace

bool SameViewportCaptureSettings(const Layout2DViewDefinition &a,
                                 const Layout2DViewDefinition &b) {
  const auto x = ToJson(a), y = ToJson(b);
  return x.at("camera") == y.at("camera") &&
         x.at("renderOptions") == y.at("renderOptions") && x.at("layers") == y.at("layers") &&
         LabelPresentationJson(a.labelPresentation) == LabelPresentationJson(b.labelPresentation);
}

nlohmann::json ToJson(const LayoutDefinition &layout) {
  nlohmann::json data{{"name", layout.name},
                      {"pageSetup",
                       {{"pageSize", PageSizeToString(layout.pageSetup.pageSize)},
                        {"landscape", layout.pageSetup.landscape}}},
                      {"resources",
                       {{"imagePathPolicy", kImagePathPolicy}}}};

  if (layout.gridStepMm != kDefaultGridStepMm)
    data["pageSetup"]["gridStepMm"] = layout.gridStepMm;
  if (!layout.portableLabelProfiles.empty()) data["fixtureLabelProfiles"] = LabelProfilesJson(layout.portableLabelProfiles);
  if (!layout.view2dViews.empty()) {
    data["view2dViews"] = nlohmann::json::array();
    for (const auto &view : layout.view2dViews)
      data["view2dViews"].push_back(ToJson(view));
  }
  if (!layout.legendViews.empty()) {
    data["legendViews"] = nlohmann::json::array();
    for (const auto &legend : layout.legendViews)
      data["legendViews"].push_back(ToJson(legend));
  }
  if (!layout.eventTables.empty()) {
    data["eventTables"] = nlohmann::json::array();
    for (const auto &table : layout.eventTables)
      data["eventTables"].push_back(ToJson(table));
  }
  if (!layout.textViews.empty()) {
    data["textViews"] = nlohmann::json::array();
    for (const auto &text : layout.textViews)
      data["textViews"].push_back(ToJson(text));
  }
  if (!layout.scaleAnnotations.empty()) {
    data["scaleAnnotations"] = nlohmann::json::array();
    for (const auto &item : layout.scaleAnnotations)
      data["scaleAnnotations"].push_back(ToJson(item));
  }

  if (!layout.imageViews.empty()) {
    data["imageViews"] = nlohmann::json::array();
    for (const auto &image : layout.imageViews)
      data["imageViews"].push_back(ToJson(image));
  }
  return data;
}

static bool ParseLayoutJson(const nlohmann::json &value, LayoutDefinition &out,
              std::string *error) {
  try {
    if (!value.is_object()) {
      if (error != nullptr)
        *error = "Layout entry must be an object.";
      return false;
    }

    const auto nameIt = value.find("name");
    if (nameIt == value.end() || !nameIt->is_string()) {
      if (error != nullptr)
        *error = "Layout entry is missing a valid 'name'.";
      return false;
    }

    out.name = nameIt->get<std::string>();
    if (out.name.empty()) {
      if (error != nullptr)
        *error = "Layout name cannot be empty.";
      return false;
    }

    if (const auto pageSetupIt = value.find("pageSetup");
        pageSetupIt != value.end() && pageSetupIt->is_object()) {
      const auto grid = pageSetupIt->find("gridStepMm");
      if (grid != pageSetupIt->end() && grid->is_number() && ValidGridStep(grid->get<double>()))
        out.gridStepMm = grid->get<double>();
      const auto sizeIt = pageSetupIt->find("pageSize");
      if (sizeIt != pageSetupIt->end() && sizeIt->is_string())
        out.pageSetup.pageSize = PageSizeFromString(sizeIt->get<std::string>());
      else
        out.pageSetup.pageSize = print::PageSize::A4;

      const auto landscapeIt = pageSetupIt->find("landscape");
      out.pageSetup.landscape =
          landscapeIt != pageSetupIt->end() && landscapeIt->is_boolean()
              ? landscapeIt->get<bool>()
              : false;
    } else {
      const auto sizeIt = value.find("pageSize");
      out.pageSetup.pageSize =
          (sizeIt != value.end() && sizeIt->is_string())
              ? PageSizeFromString(sizeIt->get<std::string>())
              : print::PageSize::A4;

      const auto landscapeIt = value.find("landscape");
      out.pageSetup.landscape =
          landscapeIt != value.end() && landscapeIt->is_boolean()
              ? landscapeIt->get<bool>()
              : false;
    }

    bool hasZIndex = false;
    ParseContext rootCtx{g_activeImportReport, "layout[" + out.name + "]"};

    ParseElementArray(value, "view2dViews", out.view2dViews, nullptr, hasZIndex,
                      rootCtx, ParseLayout2DView);
    ParseElementArray(value, "legendViews", out.legendViews, nullptr, hasZIndex,
                      rootCtx, ParseLayoutLegend);
    ParseElementArray(value, "eventTables", out.eventTables, nullptr, hasZIndex,
                      rootCtx, ParseLayoutEventTable);
    ParseElementArray(value, "textViews", out.textViews, nullptr, hasZIndex,
                      rootCtx, ParseLayoutText);
    ParseElementArray(value, "imageViews", out.imageViews, nullptr, hasZIndex,
                      rootCtx, ParseLayoutImage);
    ParseElementArray(value, "scaleAnnotations", out.scaleAnnotations, nullptr, hasZIndex,
                      rootCtx, ParseScaleAnnotation);
    for (auto &legend : out.legendViews) {
      auto &options = legend.options;
      if (options.viewport.id <= 0) continue;
      const auto views = value.find("view2dViews");
      if (views != value.end() && views->is_array() &&
          std::ranges::count_if(*views, [&](const auto &entry) {
            return entry.is_object() && entry.contains("id") && entry["id"] == options.viewport.id;
          }) > 1)
        options.ambiguous = true;
      if (out.view2dViews.empty() && value.contains("view2dState")) options.ambiguous = true;
    }
    // A legacy implicit view or a duplicated imported ID is not a trusted target.
    for (auto &item : out.scaleAnnotations) {
      const auto views = value.find("view2dViews");
      int matches = 0;
      if (views != value.end() && views->is_array())
        for (const auto &entry : *views)
          if (entry.is_object() && entry.contains("id") && entry["id"] == item.source.id)
            ++matches;
      if (matches > 1 || (out.view2dViews.empty() && value.contains("view2dState")))
        item.ambiguousSource = true;
    }

    if (out.view2dViews.empty()) {
      if (!ParseLegacySingleView(value, out, rootCtx)) {
        if (error != nullptr)
          *error = "Failed to parse legacy 2D view state.";
        return false;
      }
    }

    if (!hasZIndex) {
      int nextZ = 0;
      for (auto &view : out.view2dViews)
        view.zIndex = nextZ++;
      for (auto &legend : out.legendViews)
        legend.zIndex = nextZ++;
      for (auto &table : out.eventTables)
        table.zIndex = nextZ++;
      for (auto &text : out.textViews)
        text.zIndex = nextZ++;
      for (auto &image : out.imageViews)
        image.zIndex = nextZ++;
      for (auto &item : out.scaleAnnotations)
        item.zIndex = nextZ++;
    }

    return true;
  } catch (const std::exception &ex) {
    if (error != nullptr)
      *error = ex.what();
    return false;
  }
}

bool FromJson(const nlohmann::json &value, LayoutDefinition &out, std::string *error) {
  LayoutDefinition candidate;
  if (!ParseLayoutJson(value, candidate, error)) return false;
  try {
    if (value.contains("fixtureLabelProfiles")) candidate.portableLabelProfiles = ReadLabelProfiles(value.at("fixtureLabelProfiles"));
  } catch (const std::exception &e) { if (error) *error = e.what(); return false; }
  out = std::move(candidate);
  return true;
}

nlohmann::json ToTemplateDocument(const std::vector<LayoutDefinition> &layouts) {
  nlohmann::json serializedLayouts = nlohmann::json::array();
  for (const auto &layout : layouts)
    serializedLayouts.push_back(ToJson(layout));

  return {{"schemaVersion", kLayoutTemplateSchemaVersion},
          {"layouts", std::move(serializedLayouts)},
          {"resources", {{"imagePathPolicy", kImagePathPolicy}}}};
}

bool FromTemplateDocument(const nlohmann::json &value,
                          std::vector<LayoutDefinition> &layouts,
                          LayoutTemplateImportReport *report,
                          std::string *error) {
  try {
    const nlohmann::json *layoutArray = nullptr;
    if (value.is_array()) {
      layoutArray = &value;
    } else if (value.is_object()) {
      const auto schemaIt = value.find("schemaVersion");
      if (schemaIt != value.end() &&
          (!schemaIt->is_number_integer() || schemaIt->get<int>() < 1)) {
        if (error != nullptr)
          *error = "Invalid schemaVersion in layout template document.";
        if (report != nullptr)
          report->errors.push_back(*error);
        return false;
      }
      auto layoutsIt = value.find("layouts");
      if (layoutsIt == value.end() || !layoutsIt->is_array()) {
        if (error != nullptr)
          *error = "Layout template document must contain a 'layouts' array.";
        if (report != nullptr)
          report->errors.push_back(*error);
        return false;
      }
      layoutArray = &(*layoutsIt);
    } else {
      if (error != nullptr)
        *error = "Layout template document must be an object or array.";
      if (report != nullptr)
        report->errors.push_back(*error);
      return false;
    }

    std::vector<LayoutDefinition> loaded;
    LayoutTemplateImportReport *previousReport = g_activeImportReport;
    g_activeImportReport = report;
    for (size_t idx = 0; idx < layoutArray->size(); ++idx) {
      const auto &entry = (*layoutArray)[idx];
      LayoutDefinition layout;
      std::string layoutError;
      if (!FromJson(entry, layout, &layoutError)) {
        if (entry.contains("fixtureLabelProfiles")) {
          g_activeImportReport = previousReport;
          if (error) *error = layoutError;
          if (report) report->rejectedViewportMetadata = true;
          return false;
        }
        if (entry.contains("view2dViews")) {
          for (const auto &v : entry.at("view2dViews")) if (v.contains("viewport") || v.contains("fixtureLabels")) {
            g_activeImportReport = previousReport;
            if (error) *error = layoutError;
            if (report) { report->errors.push_back(layoutError); report->rejectedViewportMetadata = true; }
            return false;
          }
        }
        if (report != nullptr) {
          ++report->layouts.skipped;
          report->errors.push_back("layouts[" + std::to_string(idx) + "]: " +
                                   layoutError);
        }
        continue;
      }

      bool duplicate = false;
      for (const auto &existing : loaded) {
        if (existing.name == layout.name) {
          duplicate = true;
          break;
        }
      }
      if (duplicate) {
        if (report != nullptr) {
          ++report->layouts.skipped;
          report->warnings.push_back("layouts[" + std::to_string(idx) +
                                     "]: Duplicate layout name skipped.");
        }
        continue;
      }

      if (report != nullptr) {
        ++report->layouts.imported;
        report->view2dViews.imported += static_cast<int>(layout.view2dViews.size());
        report->legendViews.imported += static_cast<int>(layout.legendViews.size());
        report->eventTables.imported += static_cast<int>(layout.eventTables.size());
        report->textViews.imported += static_cast<int>(layout.textViews.size());
        report->imageViews.imported += static_cast<int>(layout.imageViews.size());
      }
      loaded.push_back(std::move(layout));
    }

    layouts = std::move(loaded);
    g_activeImportReport = previousReport;
    return true;
  } catch (const std::exception &ex) {
    g_activeImportReport = nullptr;
    if (error != nullptr)
      *error = ex.what();
    if (report != nullptr)
      report->errors.push_back(*error);
    return false;
  }
}

bool FromTemplateDocument(const nlohmann::json &value,
                          std::vector<LayoutDefinition> &layouts,
                          std::string *error) {
  return FromTemplateDocument(value, layouts, nullptr, error);
}

} // namespace layouts
