# Automatic Focus Point orientation

## Source data and geometry

[DIN SPEC 15801 / MVR 1.6](https://github.com/mvrdevelopment/spec)
defines the `FocusPoint` node and the fixture's UUID reference in
`Fixture/Focus`. Perastage reuses its existing assignment, hierarchy,
identity, locking and preservation services. The target's world position
already includes its parent transforms. Its visibility does not affect aiming.

The [GDTF reference](../reference/gdtf-spec.md) identifies Pan as a rotation
about Z and Tilt about X in the reference device, with Beam emission towards
local negative Z. The evaluator binds these attributes to named Axis instances
from the chosen mode and expanded geometry tree. The GDTF channel reader
distinguishes authored physical offsets from virtual channels and supplies
function ranges. Optical Focus, inversion flags for DMX, Alignments and
CustomCommands keep their existing standard meaning and are not aiming
instructions used by this solver.

GDTF part transforms use metres in the viewer. The adapter converts MVR world
origins from millimetres before solving. GeometryReference instance positions
are included when composing the local tree. The evaluator produces separate
part transforms in memory. It never writes fixture or parent matrices, channel
values, GDTF files, archive entries or custom UserData.

## Runtime decisions

- Default to conventional fixtures. All compatible also uses physical axes.
  Disabled returns the authored view. The whole-model and line settings are
  independent user preferences.
- Known joint limits constrain a bounded two-axis search. The score uses the
  direction from the moved emitter to the target, so translating offsets at
  the pivots affects the solution. A previous valid angle provides the
  preferred branch after target movement. A single bound axis may aim or
  report residual error.
- Whole-model rotation requires an unambiguous emission ray and preserves
  the fixture origin. It uses a shortest rotation and cannot bypass physical
  joints. Several distinct emission origins without articulation are not
  arbitrarily reduced to one.
- Common emitters on one axis chain are scored together. Independently
  articulated or incompatible emitters, DMX-dependent articulation
  functions and missing physical limits retain their original pose.
- The 2D and 3D scene, ID picking and projected geometry share evaluated part
  transforms. Stored technical symbols keep their authored placement and
  orientation. Conservative sweep bounds include offset joints. Focus lines
  are scene viewport guides and are excluded from Layout and printed capture.
- The render-thread cache stores a pose per fixture UUID, with a reverse index
  of cached target links. The key includes the immutable mode rig,
  installation matrix, target UUID and position, and orientation policy.
  Camera and line visibility do not participate. Geometry and GPU mesh
  resources are reused. Project epoch changes discard poses.

## Verification

The standalone solver and cache test exercises virtual and physical policy,
suspended and upright installations, offsets, one axis, limited range,
multiple beams, invalid hierarchies, and verified output ray alignment.
The loader regression uses an actual GDTF archive with two modes and expanded
GeometryReference instances. The native project regression verifies that
focus preferences stay personal and focus relationships remain standard.

One optimized Linux x86-64 run used a synthetic four-part rig. Times below
include cache lookup and pose evaluation. They exclude loading GDTF, rendering
and OpenGL. Transform storage excludes allocator and hash-table overhead.

| Fixtures | Initial | Cached traversal | Two fixtures moved | Part transforms |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 5.0 ms | 0.01 ms | 0.11 ms | 19,200 bytes |
| 1,000 | 82 ms | 0.18 ms | 0.19 ms | 192,000 bytes |
| 10,000 | 921 ms | 2.79 ms | 1.77 ms | 1,920,000 bytes |

Run `fixture_pose_test --benchmark` to repeat the measurement. The test
counts solver calls and asserts that only the two affected fixtures change.
There are no timing thresholds. A scene where every fixture acquires a new
target can still incur significant synchronous work. Shared meshes remain
unchanged. No visual or interoperation claims are made for unrelated
third-party programs.

Manual and static DMX orientation can later feed the same geometry output
contract. Their input selection, physical-value mapping and precedence are
outside this change.

## Native verification procedure

The Linux viewport smoke compares actual 2D capture pixels with aiming
enabled and disabled, checks that focus guides stay out of captures, and
compares 2D and 3D evaluated poses after reopening a PSTG. It also checks
that moving the target updates the angle while retaining the installation
matrix. Run it against a complete Linux Debug Ninja build with
`CMAKE_EXPORT_COMPILE_COMMANDS=ON`.

```sh
xvfb-run -a python3 tests/run_viewport_regression_smoke.py build/linux-debug \
  --source tests/focus_pose_viewport_smoke.cpp
```

For manual checks on a native desktop, including exported drawings:


1. Place an articulated GDTF fixture and a Focus Point away from its default
   beam. Assign the Focus Point in Object Properties. A moving head with
   physical Pan and Tilt should aim in **All compatible fixtures** mode.
2. Compare the 3D view and a 2D view that uses projected geometry. Move the
   target through the fixture's reachable area and across a movement limit.
   Verify the changes in **Focus orientation** and undo the target move.
3. Hide the target and confirm that the model continues to aim. Lock the
   fixture and verify that it follows the moving target while the authored
   installation stays protected. Change the line mode independently.
4. Save and reopen the PSTG. Export and reimport an MVR copy and confirm that
   the fixture's authored matrix and target UUID agree with the source.
5. Compare a Layout viewport showing projected geometry with its PDF or SVG
   output. Repeat with an authored technical symbol and confirm that its
   orientation stays fixed. Focus guides should be absent from the document.
