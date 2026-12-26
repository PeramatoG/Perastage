#!/usr/bin/env python3
"""Protect the active-project selection publication boundary."""

from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]


def function_body(path: str, signature: str) -> str:
    """Return a C++ function body by balancing its braces."""
    source = (ROOT / path).read_text(encoding="utf-8")
    start = source.find(signature)
    assert start >= 0, f"Missing function: {signature}"
    opening = source.find("{", start)
    assert opening >= 0, f"Missing function body: {signature}"
    depth = 0
    for index in range(opening, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[opening + 1:index]
    raise AssertionError(f"Unterminated function body: {signature}")


def main() -> None:
    """Keep selection publication synchronized without scene side effects."""
    panel = function_body('viewer2d/viewer2dpanel_presentation.cpp',
                          'void Viewer2DPanel::SetSelectedUuids(')
    assert 'm_lastApplied' not in panel, (
        'Picking and history can change controller selection independently of tables'
    )
    assert 'm_controller.SetSelectedUuids(expandedSelection, selection);' in panel
    assert 'RequestRepaint();' in panel
    for table in ('fixturetablepanel', 'trusstablepanel', 'supporttablepanel'):
        assert not re.search(r'else\s+if\s*\(Viewer2DPanel::Instance\(\)\)',
                             (ROOT / f'gui/{table}.cpp').read_text()), (
            'An initialized, hidden 3D viewport must not suppress 2D publication'
        )
    active = function_body(
        "app/active_project_command_context.cpp",
        "void ActiveProjectCommandContext::Publish(",
    )
    assert re.search(
        r"if\s*\(mutation\.sceneChanged\)\s*"
        r"window\.RefreshAfterToolSceneUpdate\(selection_\);\s*"
        r"else if\s*\(mutation\.selectionChanged\)\s*"
        r"window\.RefreshAfterToolSelectionUpdate\(selection_\);",
        active,
    ), "Selection-only Commands must use the selection-only GUI refresh path"

    selection = function_body(
        "gui/mainwindow_selection_refresh.cpp",
        "void MainWindow::RefreshAfterToolSelectionUpdate(",
    )
    atomic = function_body(
        "core/configmanager.cpp", "void ConfigManager::SetSceneSelection(",
    )
    assert "config_.SetSceneSelection(selection_);" in active
    assert "config.SetSceneSelection(selection);" in selection
    assert "NotifyChange(Change::Selection);" in atomic
    assert "SetSelectedGroupObjects({})" not in atomic, (
        "Synchronization must not clear and re-add directly selected groups"
    )
    for category, setter, panel in [
        ("fixtures", "SetSelectedFixtures", "fixturePanel"),
        ("trusses", "SetSelectedTrusses", "trussPanel"),
        ("supports", "SetSelectedSupports", "supportPanel"),
        ("sceneObjects", "SetSelectedSceneObjects", "sceneObjPanel"),
    ]:
        assert f"selectionState.{setter}(selection.{category});" in atomic, category
        assert f"{panel}->SelectByUuid(selection.{category}, false);" in selection, (
            f"{category} must update table rows without recursive selection events"
        )
        assert f"appendSelection(selection.{category});" in selection, category

    assert "selectionState.SetSelectedGroupObjects(selection.groupObjects);" in atomic
    assert "appendSelection(selection.groupObjects);" in selection

    for publication in [
        "viewportPanel->SetSelectedFixtures(mergedSelection);",
        "viewport2DPanel->SetSelectedUuids(mergedSelection);",
        "layoutViewerPanel->RefreshAfterSelectionOnlyUpdate();",
        "RefreshObjectProperties();",
        "positionToolPanel->QueueRefresh(false);",
    ]:
        assert publication in selection, publication

    for forbidden in [
        "RefreshAfterSceneChange", "RefreshAfterToolSceneUpdate",
        "PersistFixtureTypeAutoColors", "ReloadData", "UpdateScene",
        "NotifySceneVisualContentChanged", "PushUndo", "CommitMutation",
        "MarkDirty", "SetDirty", "GetScene",
    ]:
        assert forbidden not in atomic, (
            f"Atomic selection membership must not perform {forbidden}"
        )
        assert forbidden not in selection, (
            f"Selection-only publication must not perform {forbidden}"
        )
        if forbidden not in {"RefreshAfterToolSceneUpdate"}:
            assert forbidden not in active, (
                f"The publication adapter must not perform {forbidden}"
            )

    scene = function_body(
        "gui/mainwindow_selection_refresh.cpp",
        "void MainWindow::RefreshAfterToolSceneUpdate(\n",
    )
    assert re.search(
        r"RefreshAfterSceneChange\(\);\s*"
        r"RefreshAfterToolSelectionUpdate\(selection\);",
        scene,
    ), "Scene mutations must retain scene refresh before selection publication"

    live = function_body(
        "app/local_live_controller.cpp",
        "LocalLiveController::HandleOnMainThread(",
    )
    assert "ActiveProjectCommandContext activeProject(config);" in live
    assert "activeProject.Publish(*window, execution.mutation);" in live
    for handler in ("OnUndo", "OnRedo"):
        history = function_body("gui/mainwindow_menu.cpp", "void MainWindow::" + handler + "(")
        assert "RefreshAfterPublishedSceneUpdate(true, false);" in history
    assert "RefreshAfterPublishedSceneUpdate(true, false);" in live
    published = function_body("gui/mainwindow_selection_refresh.cpp",
                              "void MainWindow::RefreshAfterPublishedSceneUpdate(")
    assert "RefreshAfterToolSelectionUpdate(selection);" in published

    osc = function_body(
        "app/osc_controller.cpp",
        "OscController::HandleOnMainThread(",
    )
    for controller, handler in (("local_live_controller", live), ("osc_controller", osc)):
        header = (ROOT / "app" / f"{controller}.h").read_text(encoding="utf-8")
        assert "wxWeakRef<MainWindow> window_;" in header
        assert handler.index("window->IsBeingDeleted()") < handler.index(
            "ActiveProjectCommandContext activeProject"
        )


if __name__ == "__main__":
    main()
