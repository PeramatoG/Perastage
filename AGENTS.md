# AGENTS.md (global)

## Objective
Keep Perastage clean and modular while continuing to deliver new features.
Follow `docs/developer/code_health.md` for the living maintenance contract,
`docs/developer/architecture.md` for module ownership and dependency direction,
and `docs/developer/repository_layout.md` for repository paths and build ownership.

## Mandatory global rules

1. **Incremental maintenance**
   - Preserve behavior and compatibility. Before growing a hotspot, look for a cohesive extraction or a narrower dependency in the touched path. Avoid unrelated rewrites, service locators and cosmetic changes to satisfy metrics.

2. **Reviewed baselines**
   - Use `tests/source_file_size_policy.json` for file limits and `tests/cpp_health_baseline.json` for functions and global access. Tighten verified reductions in the same PR. Never raise limits just to pass CI. Document any necessary exception, its safeguards and the next safe extraction.

3. **Architecture and build conventions**
   - Keep explicit source ownership in CMake (no `GLOB_RECURSE` for project source registration).
   - Respect module boundaries described in `docs/developer/architecture.md` and path ownership described in `docs/developer/repository_layout.md`; `docs/developer/perastage_tree.md` is a navigation aid.

4. **Mandatory checks before closing changes**
   - Run and keep green:
     - `tests/check_perastage_tree_modules.sh`
     - `tests/check_no_configmanager_get_in_gui.sh`
     - `python3 tests/check_source_file_size.py`
     - `python3 tests/check_repository_hygiene.py`
   - Run the extended `--cpp` check for C/C++ changes as documented in Code Health. Reuse valid results and keep local validation proportional.

5. **Test strategy**
   - Prefer behavioral tests and characterize risky paths first. Extend existing structural checks for genuine boundaries. Explain any new standalone source check.

6. **Language policy for contributions**
   - All new/updated code must be written in English.
   - All code comments and documentation updates should be written in English.

7. **Text-to-scene rule documentation policy**
   - Any change that affects rider/text parsing or scene-generation behavior
     must update `docs/developer/text_to_scene_rules.md` in the same PR.
   - If behavior becomes user-visible, also update Help/README references.

8. **Shortcut documentation policy**
   - Any change that adds, removes, or remaps GUI shortcuts must update
     `docs/developer/gui_shortcut_architecture.md` in the same PR.
   - If shortcut scope/priority/focus behavior changes, document the
     resolution and precedence impact in that file.

9. **User documentation sync policy**
   - Whenever future Codex tasks add, remove, rename, or significantly change a user-facing feature, workflow, preference, supported file type, installer behavior, import/export behavior, or visible UI behavior, update documentation under `docs/` in the same task.
  - Keep documentation links in README aligned with the current docs entry points whenever those entry points change.
   - This is required for meaningful feature changes, and not required for minor internal refactors, small bug fixes, formatting-only changes, build-system maintenance, or invisible technical changes that do not affect user experience.

10. **Release notes draft maintenance policy**
    - For every pull request with meaningful user-facing changes, update `docs/release-notes-draft.md` in the same pull request, before merging.
    - Include new features, visible bug fixes, usability improvements, performance or stability improvements, compatibility changes, and relevant packaging or documentation changes.
    - Describe only implemented and verified behavior. Use concise, user-oriented English and group related changes without duplicating existing entries.
    - Do not include planned features, unfinished work, internal implementation details, or private test-file names.
    - Internal-only refactors, tests, CI maintenance, formatting changes, and other changes without meaningful user-facing impact do not require a release notes update.
    - When no update is needed, briefly explain the reason in the pull request description using the existing release notes checklist.
    - Keep the draft focused on the next public release. Do not create separate changelog files or modify previously published release notes.

## Repository hygiene policy

- `tests/check_repository_hygiene.py` rejects tracked build outputs, compiled artifacts, caches, temporary archives, and files beyond the reviewable limits in `tests/repository_hygiene_policy.json`.
- Bundled GDTFs are intentional normal-Git assets only under the configured `library/fixtures/` and `library/trusses/` scopes, with bounded per-file limits. This policy does not require Git LFS.
- The guard evaluates the current tracked tree, not historical Git objects. History cleanup, including removal of old binary objects, requires a separate explicit migration decision.
- A legitimate new binary class or exceptional file requires a narrow, documented policy rule and review of its path, format, purpose, and maximum size; never regenerate policy allowances automatically.

## Native project preservation

- Normal PSTG continues to package a strictly validated canonical MVR scene.
  Standalone MVR export and Inspector snapshots remain read-only.
- Repair unambiguous scene inconsistencies on the save snapshot and report the
  findings. If canonical save fails, preserve the current editable project
  through the independent recovery archive. Keep recovery and canonical
  outcomes distinct, including dirty state and the previous destination.
- Allocate canonical scene UUIDs at creation and reconcile parent GroupObject
  and layer ownership at mutation boundaries. See the [native save contract](docs/developer/architecture.md#native-project-preservation).

## Change quality
- Keep changes small, focused, and explicit in responsibility naming.
- Before introducing cross-module coupling, prefer an interface/helper in the module that owns the responsibility.
- Prefer reusable GUI-independent command, query, or application services for important operations; keep human CLI, Console, and protocol syntax in adapters, following `docs/developer/command_api.md`.

## Debug/Release UI gating policy
- When a request asks to hide or disable UI behavior in Release while keeping it in Debug,
  use `gui/ui_feature_flags.{h,cpp}` as the single integration point.
- Prefer adding a new `ui::FeatureFlag` entry and wiring checks via
  `ui::IsFeatureEnabled(...)` at call sites instead of scattering build macros.
- Keep print-related Release defaults centralized in
  `ui::ApplyBuildDefaultsToViewer2DPrintSettings(...)`.

## Localization policy
- Follow `docs/developer/localization.md`: make new or changed GUI presentation text gettext-ready, synchronize catalogs, and keep every COMPLETE catalog free of missing or fuzzy entries.
- Translate complete format strings and use gettext plural APIs. Keep Core locale-independent and do not translate stable domain/protocol/config identifiers, CLI grammar/help/output, or technical logs and diagnostics.
- Do not use the localization audit allowlist to conceal translation debt, and keep `perastage_check_translations` passing.

## Archive path comparison policy

- Follow [GDTF mutation policy](docs/developer/gdtf_mutation_policy.md#float-serialization-and-archive-name-comparison-policy) when reading or comparing ZIP entry names. Use explicit ZIP logical paths rather than host-native path presentation; a Windows separator conversion must not trigger a rewrite of an authored archive.
- Use raw ZIP name fixtures and central-directory checks when testing stored path spelling. Reuse `tests/support/archive_entry_test_utils.h` and `tests/support/zip_test_utils.h` rather than introducing another archive helper.
