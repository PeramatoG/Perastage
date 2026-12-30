#include "configservices.h"
#include "projected_selection.h"

#include <cassert>

static void CheckGestures() {
  using enum MvrNodeType;
  using Ids = std::vector<std::string>;
  SelectionState state;
  state.SetSelectedFixtures({"z"});
  state.SetSelectedFixtures({"a", "z"});
  state.SetSelectedFixtures({"z", "r", "c", "a", "r", ""});
  assert(state.GetSelectedFixtures() == Ids({"z", "a", "r", "c"}));
  state.SetSelectedFixtures({"c", "z", "r"});
  state.SetSelectedFixtures({"a", "c", "z", "r"});
  assert(state.GetSelectedFixtures() == Ids({"z", "r", "c", "a"}));

  selection::ProjectedSelection sweep;
  sweep.Add({{{Fixture, "r"}, 10, 10}, {{Fixture, "c"}, 0, 10},
             {{Fixture, "a"}, 10, 0}, {{Fixture, "z"}, 0, 0}});
  auto ordered = [&](double x, double y, Ids previous = {}) {
    scene_grouping::ObjectSelection current;
    current.fixtures = previous;
    sweep.AppendTo(current, x, y);
    return current.fixtures;
  };
  assert(ordered(1, 0) == Ids({"z", "c", "a", "r"}));
  assert(ordered(-1, 0) == Ids({"r", "a", "c", "z"}));
  assert(ordered(0, 1) == Ids({"a", "z", "r", "c"}));
  assert(ordered(0, -1) == Ids({"c", "r", "z", "a"}));
  assert(ordered(1, 1) == Ids({"z", "a", "c", "r"}));
  assert(ordered(-1, -1) == Ids({"r", "c", "a", "z"}));
  assert(ordered(1, 0, {"r", "x"}) == Ids({"r", "x", "z", "c", "a"}));
  sweep.Add({{{Truss, "t"}, 5, 0}, {{Fixture, "b"}, 10, 0}});
  scene_grouping::ObjectSelection current;
  auto mixed = sweep.AppendTo(current, 1, 0);
  assert(mixed[2].type == Truss && mixed[3].uuid == "a" && mixed[4].uuid == "b");
}

int main() {
  CheckGestures();
  SelectionState state;
  state.SetSelectedFixtures({"f1", "f2"});
  state.SetSelectedTrusses({"t1"});
  state.SetSelectedSupports({"s1"});
  state.SetSelectedSceneObjects({"o1"});
  state.SetSelectedGroupObjects({"g1"});
  assert(state.GetSelectedGroupObjects() == std::vector<std::string>{"g1"});

  assert(state.GetSelectedFixtures().size() == 2);
  assert(state.GetSelectedTrusses().size() == 1);
  assert(state.GetSelectedSupports().size() == 1);
  assert(state.GetSelectedSceneObjects().size() == 1);

  assert(state.GetOrderedSelection().front().uuid == "f1");
  assert(state.GetOrderedSelection().back().uuid == "g1");
  state.SetSelectedFixtures({"f2","f1"}); // A sorted UI refresh preserves chronology.
  assert(state.GetOrderedSelection().front().uuid == "f1");
  state.SetSelectedFixtures({"f2"});
  state.SetSelectedFixtures({"f2","f1"});
  assert(state.GetOrderedSelection().back().uuid == "f1");
  const auto order = state.GetOrderedSelection();
  state.Clear();
  state.SetSelectedTrusses({"t1"});
  state.SetSelectedFixtures({"f1","f2"});
  state.RestoreOrderedSelection(order);
  assert(state.GetOrderedSelection().front().uuid == "f2");
  assert(state.GetOrderedSelection()[1].uuid == "t1");
  assert(state.GetOrderedSelection().back().uuid == "f1");
  MvrScene scene;
  Fixture existing; existing.uuid="f1"; scene.fixtures["f1"]=existing;
  state.Prune(scene);
  assert(state.GetOrderedSelection().size() == 1 && state.GetOrderedSelection()[0].uuid == "f1");
  assert(state.GetSelectedTrusses().empty());
  state.Clear();
  assert(state.GetSelectedFixtures().empty());
  assert(state.GetSelectedTrusses().empty());
  assert(state.GetSelectedSupports().empty());
  assert(state.GetSelectedSceneObjects().empty());
  assert(state.GetSelectedGroupObjects().empty());
  return 0;
}
