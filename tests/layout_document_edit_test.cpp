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
#include "configmanager.h"
#include "layouts/LayoutDocumentEdit.h"
#include "layouts/LayoutElementStack.h"
#include "layouts/LayoutManager.h"
#include "layouts/LayoutTemplateSerializer.h"
#include "layouts/LayoutTemplatePackageService.h"
#include "layouts/LayoutImageResourceRegistry.h"
#include "layout_viewer_selection_state.h"
#include "layout_viewer_group_gesture.h"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <limits>
#include <wx/init.h>

using namespace layouts;
using K = LayoutElementKind;
const std::vector<LayoutElementRef> refs{{K::Text,1},{K::View2D,1},
    {K::Image,1},{K::Legend,1},{K::EventTable,1},{K::View2D,2},{K::View2D,3}};
static double Anchor(ViewportFramePoints f, alignment::Operation op) {
  switch (op) {
  case alignment::Operation::Left: return f.x;
  case alignment::Operation::Right: return f.x+f.width;
  case alignment::Operation::Top: return f.y;
  case alignment::Operation::Bottom: return f.y+f.height;
  case alignment::Operation::CenterHorizontal: return f.x+f.width/2;
  case alignment::Operation::CenterVertical: return f.y+f.height/2;
  }
  std::abort();
}
static void OnlyPositions(const LayoutDefinition &before, const LayoutDefinition &after) {
  auto restored = after;
  for (auto ref : refs) {
    const auto f = ResolveElementFrame(before,ref);
    const auto moved = ResolveElementFrame(after,ref);
    assert(f.width==moved.width && f.height==moved.height);
    SetElementPosition(restored, ref, f.x,f.y);
  }
  assert(ToJson(before)==ToJson(restored));
}
int main() {
  wxInitializer initializer; assert(initializer.IsOk());
  LayoutDefinition page; page.name="Mixed document";
  Layout2DViewDefinition view;
  view.id=1; view.zIndex=9; view.scaleMode=ViewportScaleMode::Fixed;
  view.physicalScale=PhysicalViewport{50,2.5,-3.5};
  view.camera={1,2,3,500,400,1};
  view.layers.hiddenLayers={"hidden-layer"};
  SetViewportFrame(view,{12.25,29.375,111.125,77.25});
  page.view2dViews.push_back(view);
  view.id=2; view.zIndex=5; view.physicalScale=PhysicalViewport{100,-7.25,4.5};
  SetViewportFrame(view,{151.125,81.25,33.25,55.125});
  page.view2dViews.push_back(view);
  view.id=3; view.zIndex=-1; view.scaleMode=ViewportScaleMode::Free;
  view.physicalScale.reset(); view.camera.zoom=7.375;
  SetViewportFrame(view,{51.125,101.25,43.25,25.125});
  page.view2dViews.push_back(view);
  LayoutTextDefinition text; text.id=1; text.zIndex=4; text.frame={50,10,71,39}; text.text="Heading";
  page.textViews.push_back(text);
  LayoutLegendDefinition legend; legend.id=1; legend.zIndex=5; legend.frame={90,51,47,81};
  page.legendViews.push_back(legend);
  LayoutEventTableDefinition table; table.id=1; table.zIndex=2; table.frame={23,85,83,41};
  table.fields[0]="Event"; page.eventTables.push_back(table);
  const auto dir=std::filesystem::temp_directory_path()/
      ("layout-edit-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  std::filesystem::create_directories(dir);
  { std::ofstream out(dir/"logo.png"); out<<"synthetic image resource"; }
  LayoutImageDefinition image; image.id=1; image.zIndex=3; image.frame={71,39,31,62};
  image.imagePath=(dir/"logo.png").string(); page.imageViews.push_back(image);
  // All reference/operation combinations calculate from one original snapshot.
  for (auto reference : {alignment::Reference::Extents,alignment::Reference::First,alignment::Reference::Last}) {
    for (int index=0;index<6;++index) {
      const auto op=static_cast<alignment::Operation>(index);
      const auto aligned=AlignElements(page,refs,reference,op);
      OnlyPositions(page,aligned);
      std::vector<alignment::Rectangle> rectangles;
      for (auto ref : refs) rectangles.push_back(AlignmentRectangle(ResolveElementFrame(page,ref),false));
      const auto plan=alignment::Calculate(rectangles,reference,op,1e-9);
      const bool horizontal=index>=2 && index<=4;
      for (size_t i=0;i<refs.size();++i) {
        const auto before=ResolveElementFrame(page,refs[i]);
        const auto after=ResolveElementFrame(aligned,refs[i]);
        const double expected=(horizontal?before.x:before.y)+(horizontal?1:-1)*plan.offsets[i];
        const double actual=horizontal?after.x:after.y;
        assert(std::abs(actual-expected)<=0.5+1e-9);
        assert(horizontal?before.y==after.y:before.x==after.x);
      }
      if (reference!=alignment::Reference::Extents) {
        const auto ref=reference==alignment::Reference::First?refs.front():refs.back();
        const auto before=ResolveElementFrame(page,ref), after=ResolveElementFrame(aligned,ref);
        assert(before.x==after.x && before.y==after.y);
        for (auto other : refs)
          assert(std::abs(Anchor(ResolveElementFrame(aligned,other),op)-Anchor(before,op))<=0.5+1e-9);
      }
      const auto repeated=AlignElements(aligned,refs,reference,op);
      if (ToJson(repeated)!=ToJson(aligned)) {
        std::fprintf(stderr,"Repeat changed reference=%d operation=%d\n%s\n",int(reference),index,
            nlohmann::json::diff(ToJson(aligned),ToJson(repeated)).dump().c_str());
      }
      assert(ToJson(repeated)==ToJson(aligned));
      const auto origins=AlignElements(page,refs,reference,op,true);
      OnlyPositions(page,origins);
      assert(ToJson(AlignElements(origins,refs,reference,op,true))==ToJson(origins));
    }
  }
  {
    auto adversarial=page;
    adversarial.textViews[0].frame={-20,-20,25,25};
    adversarial.legendViews[0].frame={37,37,5,5};
    adversarial.imageViews[0].frame={5,5,6,6};
    const std::vector<LayoutElementRef> mixed{{K::Text,1},{K::Legend,1},{K::Image,1}};
    for (int index=0; index<6; ++index) {
      const auto op=static_cast<alignment::Operation>(index);
      const auto aligned=AlignElements(adversarial,mixed,alignment::Reference::Extents,op);
      assert(ToJson(AlignElements(aligned,mixed,alignment::Reference::Extents,op))==ToJson(aligned));
    }
  }
  // Movement preserves all frame dimensions, camera settings and residuals.
  const auto moved=TranslateElements(page,refs,12.75,-8.4);
  OnlyPositions(page,moved);
  for (auto ref : refs) {
    auto a=ResolveElementFrame(page,ref), b=ResolveElementFrame(moved,ref);
    assert(b.x-a.x==13 && b.y-a.y==-8);
  }
  gui::layoutinteraction::LayoutViewerGroupGesture gesture;
  gesture.Begin(page,refs,100,200,2);
  auto preview=gesture.Preview(126,184);
  assert(ToJson(preview)==ToJson(moved));
  gesture.SamplePointer(100, 200);
  assert(gesture.DeltaX() == 0 && gesture.DeltaY() == 0);
  gesture.SamplePointer(130, 190);
  assert(gesture.DeltaX() == 15 && gesture.DeltaY() == -5);
  gesture.Cancel(); assert(!gesture.Active() && ToJson(page)!=ToJson(preview));
  gesture.Begin(page,refs,100,200,2);
  gesture.Preview(126,184); gesture.Cancel(); // Same cancellation for capture loss.
  assert(!gesture.Active());

  gesture.Begin(page,refs,100,200,2,true);
  const auto snapped = gesture.Preview(126,184);
  const auto origin = ResolveElementFrame(page,refs.front());
  const auto target = ResolveElementFrame(snapped,refs.front());
  constexpr double step = 2 * 72.0 / 25.4;
  assert(std::abs(std::remainder(target.x,step)) <= 0.5);
  assert(std::abs(std::remainder(target.y,step)) <= 0.5);
  for (auto ref : refs) {
    auto before = ResolveElementFrame(page,ref), after = ResolveElementFrame(snapped,ref);
    assert(std::abs(after.x-before.x-(target.x-origin.x)) < 1e-6);
    assert(std::abs(after.y-before.y-(target.y-origin.y)) < 1e-6);
  }
  gesture.SamplePointer(100,200);
  assert(gesture.DeltaX() == 0 && gesture.DeltaY() == 0);
  gesture.Cancel();

  auto &cfg=ConfigManager::Get();
  cfg.SetValue("ui_layout_properties_visible", "0");
  cfg.SetValue("ui_layout_mode_perspective", "layout2|");
  cfg.Reset();
  assert(cfg.GetValue("ui_layout_properties_visible") == "0");
  assert(cfg.GetValue("ui_layout_mode_perspective") == "layout2|" && !cfg.IsDirty());
  auto &manager=LayoutManager::Get(); assert(manager.AddLayout(page));
  auto current=[&]() -> LayoutDefinition {
    for (const auto &p : manager.GetLayouts().Items()) if(p.name==page.name) return p;
    std::abort();
  };
  {
    auto linked = current().legendViews.front();
    linked.options.source = LegendSource::Viewport;
    linked.options.viewport = {K::View2D, 1};
    assert(manager.UpdateLayoutLegend(page.name, linked));
    auto copies = manager.DuplicateViewsAndLegends(page.name, {{K::Legend, linked.id}, {K::View2D, 1}});
    assert(copies.size() == 2 && copies[1].id != 1);
    assert(current().legendViews.back().options.viewport == copies[1]);
    cfg.Undo();
    assert(current().legendViews.size() == page.legendViews.size());
    cfg.Redo();
    assert(current().legendViews.back().options.viewport == copies[1]);
    cfg.Undo();
    assert(manager.RemoveLayout2DView(page.name, 1));
    assert(!LegendFilter(current(), linked.options));
    auto replacement = page.view2dViews.front();
    replacement.id = 0;
    assert(manager.UpdateLayout2DView(page.name, replacement));
    assert(!LegendFilter(current(), linked.options));
    cfg.Undo();
    cfg.Undo();
    assert(LegendFilter(current(), linked.options));
    cfg.Undo();
  }
  const auto original=current();
  const auto imageResource=original.imageViews[0].projectResourcePath;
  std::vector<std::uint8_t> imageBytes;
  assert(LayoutImageResourceRegistry::Get().GetResourceBytes(imageResource,imageBytes));
  cfg.ClearHistory(); cfg.MarkSaved();
  Fixture fixture; fixture.uuid="scene-fixture"; fixture.transform.o={1.25f,2.5f,-3.75f};
  fixture.transform.u={0,1,0}; fixture.transform.v={-1,0,0};
  fixture.localTransform=fixture.transform; fixture.gdtfSpec="retained.gdtf";
  cfg.GetScene().fixtures[fixture.uuid]=fixture;
  cfg.SetSelectedFixtures({fixture.uuid});
  const auto sceneBefore=cfg.GetScene();
  const auto before=cfg.GetValue("layouts_collection");
  gui::layoutselection::LayoutViewerSelectionState selection;
  int selectionNotifications = 0;
  selection.SetChangeHandler([&] { ++selectionNotifications; });
  for (auto ref : refs) selection.Add(ref);
  selection.Toggle(refs[1]); selection.Toggle(refs[1]);
  assert(!selection.Add(refs.front()) && !selection.Replace(selection.Ordered()));
  assert(selectionNotifications == int(refs.size()) + 2);
  assert(!cfg.CanUndo() && !cfg.IsDirty());
  std::string error;
  auto invalid=refs; invalid.push_back({K::Image,999});
  assert(!manager.TranslateElements(page.name,invalid,10,10,&error) && !error.empty());
  assert(!manager.AlignElements(page.name,invalid,alignment::Reference::First,alignment::Operation::Top,false,&error));
  assert(!manager.TranslateElements(page.name,refs,300000,0,&error));
  // Earlier candidates are valid; the late viewport exceeds the page bounds.
  assert(!manager.TranslateElements(page.name,refs,199900,0,&error));
  assert(!manager.TranslateElements(page.name,refs,std::numeric_limits<double>::quiet_NaN(),0,&error));
  assert(!manager.TranslateElements("missing page",refs,10,0,&error));
  assert(cfg.GetValue("layouts_collection")==before && !cfg.CanUndo() && !cfg.IsDirty());
  const auto viewport = refs[1];
  const auto stack = BuildElementStack(original);
  assert(stack[4].element.kind == K::View2D && stack[5].element.kind == K::Legend);
  assert(!manager.SetElementStackPosition(page.name, refs[2], 0));
  assert(!manager.SetElementStackPosition(page.name, refs[2], stack.size() + 1));
  assert(manager.SetElementStackPosition(page.name, refs[2], 3));
  assert(!cfg.CanUndo() && !cfg.IsDirty() && ToJson(current()) == ToJson(original));
  const auto stackRevision = cfg.GetRenderRevision();
  assert(manager.SetElementStackPosition(page.name, refs[2], 4));
  const auto movedStack = BuildElementStack(current());
  assert(movedStack[2].element == stack[3].element && movedStack[3].element == refs[2]);
  for (auto i : {0, 1, 4, 5, 6}) assert(movedStack[i].element == stack[i].element);
  assert(cfg.GetRenderRevision() == stackRevision);
  const auto reordered = ToJson(current());
  cfg.Undo(); assert(ToJson(current()) == ToJson(original) && !cfg.CanUndo());
  cfg.Redo(); assert(ToJson(current()) == reordered);
  cfg.Undo(); cfg.ClearHistory(); cfg.MarkSaved();
  LayoutElementAppearance appearance;
  appearance.outline = false;
  appearance.outlineColor = LayoutColor{23, 74, 102};
  appearance.outlineWidthPt = 2.25;
  const auto renderRevision = cfg.GetRenderRevision();
  assert(manager.SetElementAppearance(page.name, viewport, appearance));
  auto styled = current();
  assert(!styled.view2dViews[0].drawFrame && !styled.view2dViews[0].appearance.outline);
  assert(styled.view2dViews[0].appearance.outlineColor == appearance.outlineColor);
  assert(cfg.GetRenderRevision() == renderRevision);
  cfg.Undo(); assert(ToJson(current()) == ToJson(original) && !cfg.CanUndo());
  cfg.Redo(); assert(ToJson(current()) == ToJson(styled));
  appearance.outlineWidthPt = 0;
  assert(!manager.SetElementAppearance(page.name, viewport, appearance));
  assert(ToJson(current()) == ToJson(styled));
  cfg.Undo(); cfg.ClearHistory(); cfg.MarkSaved();
  assert(manager.SetLayoutPageSize(page.name, print::PageSize::A3));
  assert(manager.SetLayoutOrientation(page.name, true));
  assert(current().pageSetup.pageSize == print::PageSize::A3 && current().pageSetup.landscape);
  cfg.Undo(); assert(!current().pageSetup.landscape);
  cfg.Undo(); assert(ToJson(current()) == ToJson(original) && !cfg.CanUndo());
  cfg.ClearHistory(); cfg.MarkSaved();
  const auto frame = ResolveElementFrame(original, viewport);
  assert(manager.SetElementFrame(page.name, viewport, frame));
  assert(!manager.SetElementFrame(page.name, viewport, {frame.x, frame.y, 0, frame.height}));
  assert(!cfg.CanUndo() && !cfg.IsDirty());
  const auto rev = cfg.GetRenderRevision();
  assert(manager.SetElementFrame(page.name, viewport, {frame.x, frame.y, 123.4375, frame.height}));
  const auto adjusted = current();
  assert(ResolveElementFrame(adjusted, viewport).width == 123.4375);
  assert(adjusted.view2dViews[0].frameResidual.x == original.view2dViews[0].frameResidual.x);
  assert(cfg.GetRenderRevision() == rev && cfg.CanUndo());
  cfg.Undo(); assert(ToJson(current()) == ToJson(original) && !cfg.CanUndo());
  cfg.Redo(); assert(ToJson(current()) == ToJson(adjusted) && !cfg.CanRedo());
  cfg.Undo(); cfg.ClearHistory(); cfg.MarkSaved();
  assert(selection.Ordered().size()==refs.size());
  assert(manager.TranslateElements(page.name,refs,0,0));
  assert(!cfg.CanUndo() && !cfg.IsDirty());
  assert(manager.AlignElements(page.name,refs,alignment::Reference::First,alignment::Operation::Top));
  const auto aligned=current(); OnlyPositions(original,aligned);
  assert(cfg.CanUndo() && cfg.IsDirty());
  assert(manager.AlignElements(page.name,refs,alignment::Reference::First,alignment::Operation::Top));
  cfg.Undo(); assert(ToJson(current())==ToJson(original) && !cfg.CanUndo());
  cfg.Redo(); assert(ToJson(current())==ToJson(aligned) && !cfg.CanRedo());
  cfg.ClearHistory(); cfg.MarkSaved();
  gesture.Begin(current(),refs,20,30,2);
  gesture.Preview(46,14);
  assert(!cfg.CanUndo() && !cfg.IsDirty());
  assert(manager.TranslateElements(page.name,gesture.Refs(),gesture.DeltaX(),gesture.DeltaY()));
  gesture.Cancel();
  const auto dragged=current();
  cfg.Undo(); assert(ToJson(current())==ToJson(aligned) && !cfg.CanUndo());
  cfg.Redo(); assert(ToJson(current())==ToJson(dragged) && !cfg.CanRedo());
  std::vector<std::uint8_t> afterBytes;
  assert(LayoutImageResourceRegistry::Get().GetResourceBytes(imageResource,afterBytes) && afterBytes==imageBytes);
  assert(cfg.GetScene().fixtures.size()==sceneBefore.fixtures.size());
  const auto &unchanged=cfg.GetScene().fixtures.at(fixture.uuid);
  assert(unchanged.transform.o==fixture.transform.o && unchanged.transform.u==fixture.transform.u);
  assert(unchanged.transform.v==fixture.transform.v && unchanged.transform.w==fixture.transform.w);
  assert(unchanged.localTransform.o==fixture.localTransform.o && unchanged.gdtfSpec==fixture.gdtfSpec);
  assert(cfg.GetSelectedFixtures()==std::vector<std::string>{fixture.uuid});
  assert(cfg.GetScene().sceneObjects.size()==sceneBefore.sceneObjects.size());

  LayoutScaleAnnotation annotation;
  annotation.source = viewport;
  annotation.presentation = ScalePresentation::Both;
  annotation.x = 14.125;
  annotation.y = 40;
  annotation.prefix = "Plan";
  annotation.units = ScaleUnits::Imperial;
  annotation.ink = {7, 12, 30};
  annotation.appearance.solidBackground = true;
  annotation.appearance.backgroundColor = LayoutColor{240, 240, 230};
  const auto annotationId = manager.AddScaleAnnotation(page.name, annotation);
  assert(annotationId && current().scaleAnnotations.size() == 1);
  annotation = current().scaleAnnotations.front();
  const LayoutElementRef scaleRef{K::ScaleAnnotation, *annotationId};
  auto withScale = current();
  cfg.ClearHistory();
  cfg.MarkSaved();
  assert(manager.UpdateScaleAnnotation(page.name, annotation) && !cfg.CanUndo() && !cfg.IsDirty());
  auto invalidAnnotation = annotation;
  invalidAnnotation.subdivisions = 0;
  assert(!manager.UpdateScaleAnnotation(page.name, invalidAnnotation) && !cfg.CanUndo());
  assert(manager.SetElementStackPosition(page.name, scaleRef, 1));
  assert(BuildElementStack(current()).front().element == scaleRef);
  cfg.Undo();
  assert(ToJson(current()) == ToJson(withScale));
  assert(manager.TranslateElements(page.name, {scaleRef, viewport}, 2.125, -1.5));
  assert(current().scaleAnnotations.front().x == annotation.x + 2.125);
  cfg.Undo();
  assert(ToJson(current()) == ToJson(withScale));

  assert(manager.AlignElements(page.name, {viewport, scaleRef}, alignment::Reference::First,
                               alignment::Operation::Left));
  assert(current().scaleAnnotations.front().x == ResolveElementFrame(withScale, viewport).x);
  cfg.Undo();
  assert(ToJson(current()) == ToJson(withScale));

  assert(manager.DeleteElements(page.name, {viewport}, &error));
  assert(ResolveScaleAnnotation(current(), annotation).status == ScaleStatus::MissingViewport);
  auto replacement = withScale.view2dViews.front();
  assert(!manager.UpdateLayout2DView(page.name, replacement));
  replacement.id = 0;
  assert(manager.UpdateLayout2DView(page.name, replacement));
  assert(ResolveScaleAnnotation(current(), annotation).status == ScaleStatus::MissingViewport);
  cfg.Undo();
  cfg.Undo();
  assert(ResolveScaleAnnotation(current(), annotation).status == ScaleStatus::Resolved);
  auto invalidSource = withScale;
  invalidSource.scaleAnnotations.front().source.id = std::numeric_limits<int>::max();
  LayoutCollection importedPage;
  importedPage.ReplaceAll({invalidSource});
  replacement.id = 0;
  assert(importedPage.UpdateLayout2DView(page.name, replacement));
  assert(ResolveScaleAnnotation(importedPage.Items().front(), invalidSource.scaleAnnotations.front()).status ==
         ScaleStatus::MissingViewport);
  auto variable = withScale.view2dViews.front();
  variable.scaleMode = ViewportScaleMode::Free;
  assert(manager.UpdateLayout2DView(page.name, variable));
  const auto freeMapping = ResolveScaleAnnotation(current(), current().scaleAnnotations.front());
  assert(freeMapping.status == ScaleStatus::Resolved && annotation.paperLengthPt);
  assert(freeMapping.length == *annotation.paperLengthPt);
  const auto zoomed = [&] {
    auto view = variable;
    view.camera.zoom *= 2;
    return view;
  }();
  assert(manager.UpdateLayout2DView(page.name, zoomed));
  assert(current().scaleAnnotations.front() == annotation);
  const auto zoomedMapping = ResolveScaleAnnotation(current(), current().scaleAnnotations.front());
  assert(zoomedMapping.denominator == freeMapping.denominator / 2);
  assert(zoomedMapping.length == freeMapping.length);
  assert(zoomedMapping.RepresentedMeters() == freeMapping.RepresentedMeters() / 2);
  cfg.Undo();
  assert(ResolveScaleAnnotation(current(), current().scaleAnnotations.front()).denominator == freeMapping.denominator);
  cfg.Undo();
  assert(ToJson(current()) == ToJson(withScale));
  auto legacy = withScale;
  legacy.scaleAnnotations.front().paperLengthPt.reset();
  LayoutCollection legacyCollection;
  legacyCollection.ReplaceAll({legacy});
  assert(legacyCollection.UpdateLayout2DView(page.name, zoomed));
  const auto &converted = legacyCollection.Items().front().scaleAnnotations.front();
  assert(converted.paperLengthPt == annotation.paperLengthPt);
  assert(ResolveScaleAnnotation(legacyCollection.Items().front(), converted).length == freeMapping.length);
  assert(current().gridStepMm == 2.0);
  assert(!ToJson(current()).at("pageSetup").contains("gridStepMm"));
  const auto gridRevision = manager.Revision();
  const auto sceneRevision = cfg.GetRenderRevision();
  assert(!manager.SetLayoutGridStep(page.name, 0));
  assert(!manager.SetLayoutGridStep(page.name, 51));
  assert(!manager.SetLayoutGridStep(page.name, std::numeric_limits<double>::quiet_NaN()));
  assert(manager.SetLayoutGridStep(page.name, 2));
  assert(manager.Revision() == gridRevision);
  assert(manager.SetLayoutGridStep(page.name, 5));
  assert(manager.Revision() == gridRevision + 1 && cfg.GetRenderRevision() == sceneRevision);
  cfg.Undo();
  assert(current().gridStepMm == 2.0);
  cfg.Redo();
  assert(current().gridStepMm == 5.0);
  gesture.Begin(current(), refs, 100, 200, 2, true);
  const auto shifted = gesture.Preview(127, 188);
  const auto anchor = ResolveElementFrame(shifted, refs.front());
  assert(std::abs(std::remainder(anchor.x, 5 * print::kPointsPerMillimeter)) <= 0.5);
  assert(std::abs(std::remainder(anchor.y, 5 * print::kPointsPerMillimeter)) <= 0.5);
  gesture.Cancel();
  const auto packaged = current();

  assert(manager.ExportLayoutTemplate(page.name,(dir/"mixed.pslayout").string(),&error));
  LayoutTemplateImportResult imported;
  assert(LayoutTemplatePackageService::ImportFile((dir/"mixed.pslayout").string(),imported,&error));
  assert(imported.layout.gridStepMm == 5.0);
  auto expected=ToJson(packaged), actual=ToJson(imported.layout);
  expected["imageViews"][0]["path"]=actual["imageViews"][0]["path"];
  // Portable packages intentionally omit the author-machine source path.
  expected["imageViews"][0].erase("originalPath");
  assert(expected==actual);
  { std::ofstream out(dir/"legacy.json"); out<<ToTemplateDocument({packaged}); }
  assert(LayoutTemplatePackageService::ImportFile((dir/"legacy.json").string(),imported,&error));
  assert(ToJson(imported.layout)==ToJson(packaged));
  // Real PSTG archive boundary; scene callback is deliberately opaque bytes.
  ProjectSession archive;
  const std::string canonicalScene="opaque canonical MVR: must remain byte-identical";
  const auto project=dir/"mixed.pstg";
  assert(archive.SaveProject(project.string(),[&](auto &bytes) {
    cfg.SaveToFile((dir/"config.json").string());
    std::ifstream in(dir/"config.json",std::ios::binary);
    bytes.assign(std::istreambuf_iterator<char>(in),{}); return !in.bad();
  },[&](auto &bytes) { bytes.assign(canonicalScene.begin(),canonicalScene.end()); return true; }, [] {
    std::vector<ProjectSession::ArchiveResource> resources;
    for (const auto &r : LayoutImageResourceRegistry::Get().UsedResources()) resources.push_back({r.archivePath,r.bytes});
    return resources;
  }));
  cfg.Reset();
  ProjectSession reopened;
  assert(reopened.LoadProject(project.string(),[&](const std::string &file) { return cfg.LoadFromFile(file); },
      [&](const auto &file) {
        std::ifstream in(file,std::ios::binary);
        const std::string bytes(std::istreambuf_iterator<char>(in),{});
        assert(bytes==canonicalScene); return true;
      }));
  assert(current().gridStepMm == 5.0);
  actual=ToJson(current()); expected=ToJson(packaged);
  expected["imageViews"][0]["path"]=actual["imageViews"][0]["path"];
  assert(actual==expected);
  cfg.ClearHistory(); assert(manager.DeleteElements(page.name,refs));
  assert(current().view2dViews.empty() && current().imageViews.empty() && current().textViews.empty());
  assert(ResolveScaleAnnotation(current(), annotation).status == ScaleStatus::MissingViewport);
  cfg.Undo(); assert(ToJson(current())==actual && !cfg.CanUndo());
  assert(LayoutImageResourceRegistry::Get().GetResourceBytes(imageResource,afterBytes) && afterBytes==imageBytes);
  cfg.Reset(); std::filesystem::remove_all(dir);
}
