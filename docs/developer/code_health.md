# Code Health

This document is the living source of truth for Perastage code-health
principles. It defines the durable maintenance contract; exact repository
inventories and limits remain owned by their machine-enforced policies.
Documentation ownership and maintenance rules remain in
[Documentation Policy](documentation_policy.md).

## Refactoring principles

- Refactor by responsibility, not by line count alone. Prefer small, focused
  extractions at the code path being changed over broad rewrites.
- Protect risky refactors with characterization or regression tests before
  changing structure, especially around import, export, rendering, project
  mutation, and other compatibility-sensitive behavior.
- An oversized file that still has one coherent responsibility is not split
  merely to meet a numerical target. Its size is a review signal; extraction
  is appropriate when a separable responsibility is identified.
- New services and policy logic should be GUI-independent where practical.
  Core owns reusable application behavior, while GUI modules own presentation
  and workflow wiring. Existing dependency directions and known debt are
  documented in [Architecture](architecture.md).

## Reviewing changes

A focused change may leave existing debt unchanged. There is no improvement
quota. Look first for responsibilities that can be isolated and tested safely
within the task. Avoid moving logic, compressing lines or adding forwarding
wrappers to satisfy a metric. Test behavior directly. Use a source check only
for a lasting structural invariant that behavior tests cannot express well.
Extend an existing guard first and explain the need for any new script.

Keep centralized ownership where it belongs. Pass the required value, service
or narrow interface into new consumers. Review new singleton definitions,
service locators, hidden lookups and dependency direction even when the
automated checks pass. The ban on direct GUI access to `ConfigManager::Get`
continues to apply without exceptions.

## Automated guardrails

The source-size check reads the tracked working tree. Stage new paths before
running it. The portable check covers maintained C/C++ files including tests.
The [file policy](../../tests/source_file_size_policy.json) lists exclusions,
the ordinary limit and exact physical lengths for larger files.

Linux Debug also runs `--cpp` once. The additional
[baseline](../../tests/cpp_health_baseline.json) covers the same paths outside
`tests/`. To reproduce locally in a Python virtual environment with binary
wheels available, run the following from the repository root.

```sh
python3 -m pip install --only-binary=:all: -r tests/requirements-cpp-health.txt
python3 tests/check_source_file_size.py --cpp
python3 tests/check_source_file_size_test.py --cpp
```

- Tree-sitter measures named function definitions with compound bodies from
  the first through last physical line, including internal comments and blank
  lines. Above 200 lines, review the function's responsibilities. Each path
  and declarator name has its own limit. Same-name bodies in a file are
  compared by descending length. Moving or renaming a large function requires
  reviewing both entries.
- Each file has a separate count per service for direct, qualified, zero-argument
  `Get`, `Instance` and `GetInstance` calls outside wx-prefixed types. A new
  pair starts at zero. These are review signals. The parser sees source syntax
  including conditional branches, without macro expansion or type resolution.
  Lambdas have no separate length budget. Aliases, macros, parse recovery,
  overloads and unrelated methods with these names require human review.
- A reduction fails with a request to verify it. Lower the affected value or
  delete the entry when the function or file reaches the ordinary limit, the
  count reaches zero or the path disappears. Remove empty maps. Check that the
  reduction reflects the intended change, particularly after parser upgrades.
  Validation never writes either baseline.
- Any increase requires a visible, narrowly scoped policy diff and explicit
  review. State the path and metric, old and new values, why extraction or
  passing a dependency is unsafe or disproportionate now, the behavior tests
  protecting the change and a concrete follow-up. Record only the measured
  value. Never reserve spare capacity, trade reductions across files, relax a
  general limit for one case or regenerate inventories to silence failures.

Repository artifact and binary hygiene is owned by
[`tests/repository_hygiene_policy.json`](../../tests/repository_hygiene_policy.json)
and enforced by
[`tests/check_repository_hygiene.py`](../../tests/check_repository_hygiene.py).
Intentional binary asset classes and exceptional file-size limits require
narrow, reviewed policy entries; generated outputs and caches remain untracked.
The check audits the tracked tree, not historical Git objects.

Pull requests should run focused checks for the affected boundaries plus the
repository guardrails required by `AGENTS.md`. Hosted CI remains authoritative
for clean-environment and repository-wide validation. See
[GitHub Actions workflow architecture](github_actions_workflows.md) for the
current CI contract and [Build](build.md) for local build and test entry points.

## Architecture and compatibility direction

Use [Architecture](architecture.md) for module ownership and dependency
direction, and [Repository Layout](repository_layout.md) for path and build
ownership. Continue extracting reusable Core/services away from GUI and
toolkit dependencies rather than introducing new presentation coupling.

MVR and GDTF work must keep standards-compliant behavior separate from
deliberate compatibility handling. Preserve standard data as authored, isolate
legacy recovery or vendor-specific behavior behind explicit compatibility
paths, and characterize existing behavior before risky parser, serializer, or
package refactors. The detailed contracts remain in the
[canonical MVR contract](technical-notes/canonical_mvr_contract.md),
[GDTF mutation policy](gdtf_mutation_policy.md), and related focused technical
notes; this page does not replace them.
