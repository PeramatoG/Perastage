# Developer CLI

Starting with Perastage 1.7.0, release packages ship `perastage-cli` as an
**experimental** headless command-line interface for automation and advanced
workflows. Its CMake target is `perastage_cli`; the produced console,
non-bundle executable is `perastage-cli` (`perastage-cli.exe` on Windows).
It remains separate from GUI startup, wxApp, MainWindow and viewer dependencies.

Experimental describes the maturity of public support and stability; future
releases may extend the surface. Existing safety, validation, atomicity and
machine-contract rules still apply. Command grammar, help and protocol fields
remain technical English. `inspect` is read-only; `scene` requires an explicit,
separate output and never overwrites its source; `live` transport remains
loopback-only. Platform locations and launch commands are documented in
[Packaging](packaging.md) and the [user manual](../user/shortcuts-and-command-bar.md#experimental-cli).
Standalone packages include the [experimental MCP adapter](mcp_adapter.md).
Live access starts off. In Preferences → Interface → External Control select
generic JSON, enable local access and choose **Authorize now**. For a direct
CLI call use the absolute path from the copied configuration, for example

```sh
PERASTAGE_LIVE_AUTH_FILE="$HOME/.perastage-live/generic" perastage-cli live query scene.summary
```

Only the path belongs in the environment. The CLI has no default key lookup.
Use matching binaries. Offline inspection, OSC and MVR-xchange are independent.
See [pairing and permissions](mcp_adapter.md) for grants and revocation.
The experimental Windows Store alias
`perastage-cli.exe --mcp` launches only the sibling Rust server and inherits stdio.

## Grammar

The current technical-English interface accepts these forms:

```text
perastage-cli -h
perastage-cli --help
perastage-cli --version
perastage-cli inspect --help
perastage-cli inspect <file>
perastage-cli inspect <file> --view summary
perastage-cli inspect <file> --view inventory
perastage-cli inspect <file> --view resources
perastage-cli inspect <file> --view diagnostics
perastage-cli inspect <file> --view xml
perastage-cli inspect <file> --json
perastage-cli capabilities [--json]
perastage-cli scene <input.mvr> --output <output.mvr> --command <text> [--command <text> ...] [--overwrite] [--json]
perastage-cli live command <text> [--port <port>]
perastage-cli live query <operation-id> [--args <JSON-object>] [--port <port>]
perastage-cli live execute <operation-id> --args <JSON-object> [--port <port>]
```

The `scene` command is the first external mutation workflow. Its input is a
read-only MVR container and its output is mandatory, explicit, and must resolve
to a different file. An existing output is rejected unless `--overwrite` is
present. Repeated commands execute in source order through the shared Console
text processor; only fixture/truss selection, `clear`, and position/rotation
transforms currently form this surface. A parse, validation, execution,
resource, serialization, or publication failure leaves both the source and any
pre-existing output unchanged. Successful output uses the production canonical
MVR preparation, resource collection, XML serialization, and archive writer.
Application-owned exporters explicitly supply their resolved fixture fallback
through `MvrExportEnvironment`; the neutral CLI export supplies no fallback and
never searches Perastage's installed or user fixture libraries.

Unlike the embedded Console, which mutates the active GUI project and records
application Undo state, this workflow uses an isolated headless scene and has
no persistent interactive Undo stack. It does report dirty semantic mutations
through the normal Command transaction contract. It neither attaches to nor
controls a running Perastage process.

`live` connects to an already-running Perastage instance using a PS2 mutual challenge
followed by bounded newline-framed JSON schema version 1 over IPv4 TCP bound strictly to
`127.0.0.1`; the default port is `49155`. `live command` requires edit permission and accepts only `clear` or single-axis `pos` and `rot` as emitted by MCP. It uses the existing
Console text adapter and Command transaction, Undo, validation, dirty-state,
and frontend refresh boundaries against the active project and selection.
`live execute` directly invokes the allowlisted typed semantic operations
`scene.selection.update`, `scene.transform.batch` and the DMX edits below. Selection updates accept
every selectable category and create no scene change, Undo entry, or dirty
state. Application publication synchronizes tables and 2D/3D/Layout selection
without reloading scene content. Batch transforms use explicit typed UUIDs and
preserve the existing selection; a changed batch creates one Undo entry, dirties
the project once, and publishes scene refresh once.

Read-only discovery queries include `scene.summary`, `scene.selection.get`,
`scene.objects.list`, `scene.object.get`, `scene.layers.list`, and
`scene.groups.list`. It reuses Query Core's deterministic descriptors, including
stored fixture identifiers and patch addresses where applicable. Object lookup
requires a kind and UUID; clients filter structured object lists themselves.
The generic `--args` option accepts one JSON object and projects it into the
optional `arguments` member of the existing schema version 1 request envelope.
It is available for query/execute operations; legacy command text is unchanged.
Unsupported operations receive a structured error. The endpoint remains a
local transport. Transport, protocol, unsupported-operation, and semantic
command failures return exit code `4`; code `3` remains reserved for fatal
inspection input.

Discover objects and look up a returned identity:

```sh
perastage-cli live query scene.objects.list
perastage-cli live query scene.object.get --args '{"kind":"fixture","uuid":"<returned UUID>"}'
```

Replace the fixture selection, then add and remove explicit UUIDs:

```sh
perastage-cli live execute scene.selection.update --args '{"target_kind":"fixture","preserve_existing":false,"operation_kinds":["add"],"object_kinds":["fixture"],"object_uuids":["<returned UUID>"]}'
perastage-cli live execute scene.selection.update --args '{"target_kind":"fixture","preserve_existing":true,"operation_kinds":["add","remove"],"object_kinds":["fixture","fixture"],"object_uuids":["<UUID to add>","<UUID to remove>"]}'
```

The supported selection kind tokens are `fixture`, `truss`, `support`, and
`scene_object`. Object references must match `target_kind`; all three operation
lists have equal length and execute in order. Replacement clears only the
target category before applying operations. Empty lists with
`preserve_existing: false` clear that category. Other categories retain their
selection. Missing, empty, wrong-kind, or unknown UUIDs reject the update before
any selection change. Groups are discoverable Query identities and are not
selection targets. See [Query API](query_api.md), [Command API](command_api.md),
and [MCP adapter](mcp_adapter.md) for the shared contracts.

Apply independently calculated fixture positions and an ordered rotation in
one atomic operation, with position values in millimeters and rotations in
degrees:

```sh
perastage-cli live execute scene.transform.batch --args '{"target_kinds":["fixture","fixture","fixture"],"target_uuids":["<first UUID>","<second UUID>","<first UUID>"],"component_kinds":["position","position","rotation"],"axes":["x","x","z"],"values":[-1500,1500,45],"modes":["absolute","absolute","relative"],"spaces":["world","world","local"]}'
```

The seven required arrays are aligned and non-empty; each index is one
component, and repeated targets execute in array order. Targets support
`fixture`, `truss`, `support`, `scene_object`, and `group`. Components are
`position` or `rotation`; axes are `x`, `y`, or `z`; modes are `absolute` or
`relative`; spaces are `world` or `local`. Every value must be finite. A child
UUID transforms that exact child; an explicit group retains normal descendant
synchronization. The complete request is validated and applied to a preview
before publication. Any failed component leaves the scene and selection
unchanged, with no Undo or dirty state. A semantic no-op publishes nothing.
Structured execution retains Command diagnostics in its result records and
has an empty `parse_diagnostics` list. Batch transforms use typed arguments
directly, and this execute surface remains limited to its two operation IDs.

`inspect` accepts exactly one filesystem input with a case-insensitive `.gdtf`
or `.mvr` extension. Its default view is `summary`. `--json` and `--view` are
mutually exclusive, may appear only once, and options follow the input file.
Unknown options or views, missing view values, and extra positional arguments
are usage errors. Shell-quoted paths containing spaces and Unicode filesystem
paths are passed directly through the standard C++ filesystem boundary.

## Automation contract

The CLI is shipped experimentally starting with 1.7.0. Automation should use
the executable name `perastage-cli`, the `inspect` command, and the
`inspect <file> --json` form. For that machine-facing form, the compatibility
surface is:

- the command identity and argument roles shown above;
- the JSON field names, value types, enum tokens, diagnostic codes, and
  meanings declared stable by the Inspection API;
- the top-level `schema_version`, `request`, `success`, `has_findings`,
  `worst_severity`, `diagnostics`, `format`, `status`, `package`, `resources`,
  and `validation` members, plus the format-specific `document` (GDTF) or
  `snapshot` (MVR) member;
- the exit codes and stdout/stderr responsibilities below;
- UTF-8 JSON strings and lossless Unicode filesystem-path round trips; and
- diagnostic locations, when Core supplies them: `source_path` identifies the
  inspected filesystem input, `package_entry` identifies an archive member,
  `xml_path` identifies a location within XML, and `line`/`column` provide
  one-based parser coordinates when available.

Consumers must select behavior by `schema_version` and should ignore unknown
object members so additive fields remain compatible. Schema version `1` is the
current contract. Within one schema version, existing fields and diagnostic
location members keep their names, JSON types, token meanings, and semantics;
new optional fields may be added. Removing or renaming a field, changing its
type, or reinterpreting its meaning incompatibly requires a new schema version.
Array order is contractual only where the Inspection API describes the data as
ordered; JSON object member order and serialized whitespace are not.

Human `--view` output is presentation-only. Headings, whitespace, alignment,
prose, and layout may change and must not be parsed by automation. Help and
version output formatting is likewise presentation-only unless a token is
explicitly added to this section as stable. Exact XML output is a retained
source payload for inspection, not a versioned Perastage data schema.
The human GDTF summary labels its semantic result as `Read status`; this is
independent from the separately displayed XML and schema validation statuses.
The JSON member remains `status` with its existing values and schema version.

For complete GDTF and MVR reports, `success` means that the read operation
produced the format-specific structured `document` or `snapshot`; it does not
claim standards conformance. `has_findings` is true when any base or validation
diagnostic is warning, error, or fatal, and `worst_severity` is the greatest
severity across both collections (including information). The top-level
`diagnostics` array continues to contain only base inspection diagnostics;
validation findings remain in their original `validation` layers so XML
well-formedness, schema conformance, and semantic/interoperability provenance
stay distinct. Thus a parseable schema-invalid file has `success: true`,
`has_findings: true`, an aggregate `worst_severity` of `error`, and exit code
`1`. An unreadable file has `success: false` and exit code `3`.

MVR validation is version-aware. MVR 1.6 uses the pinned official 1.6 XSD and
the separate parser-level 1.6 semantic rules. No authoritative MVR 1.5 XSD is
available in the pinned upstream schema history, so an MVR 1.5 report truthfully
marks the schema layer `unavailable` and identifies the pinned specification
revision used for parser-level 1.5 semantic checks; that Markdown specification
revision is not an XSD. Unsupported versions instead identify that no
applicable specification is pinned and leave `source_revision` empty. MVR 1.5
is not tested against the incompatible structural expectations of the 1.6 XSD.
The focused MVR 1.5 Support check currently proves required `ChainLength`
element presence; numeric value-domain validation remains unavailable without
an applicable official schema.

The CLI is experimental and does not yet promise a stable public API. The
versioned machine schemas retain the field and token rules above; incompatible
JSON changes require an explicit schema-version change. Command or exit-code
changes require an intentional compatibility decision with corresponding
documentation and regression tests. These internal contract rules do not
promise public CLI stability or stable presentation text.

## Inspection views

- `summary` renders compact format-specific document or scene facts, package
  and resource totals, validation status, and diagnostic severity counts.
- `inventory` renders the ordered Core `PackageInventory`, including entry
  type, safe display path, known size, and path-safety state.
- `resources` renders ordered Core `ResourceDescriptor` values, including
  kind, known size, supported operations, and path safety. It does not decode
  images or models.
- `diagnostics` renders semantically unique top-level and validation-layer
  findings with severity, classification, domain, stable code, message, and
  available location. It keeps standards and compatibility findings distinct.
  Identical findings repeated for validation provenance are shown and counted
  once in human views; the complete JSON retains every original layer member.
- `xml` writes only the exact retained `description.xml` or
  `GeneralSceneDescription.xml` payload. It adds no heading or newline and
  performs no parsing, rewriting, or pretty-printing.
- `--json` writes one complete schema-version-1 report. The Core
  `perastage_inspection_report_serialization` boundary composes format status,
  package, resources, validation, and GDTF document or MVR snapshot facts over
  the minimal base result serialization. The base `SerializeResultToJson(Result)`
  contract remains unchanged.
  MVR snapshots add deterministic `focus_points`, `video_screens`, and
  `projectors` collections alongside the existing scene-node collections.

Both presentation modes consume the same single in-memory result returned by
`InspectGdtf` or `InspectMvr`. Resource metadata comes from the neutral resource
inspection API, whose default filesystem overload owns the bounded sniff limit.
No CLI formatter parses package or XML semantics.

## Exit codes and streams

| Code | Meaning |
| --- | --- |
| `0` | Successful clean inspection, scene publication, or help/version command; information-only findings are clean. |
| `1` | Inspection completed with non-fatal warning or error findings, including compatibility findings. |
| `2` | Malformed CLI usage. |
| `3` | A supported input could not be usefully inspected because of fatal input, package, or XML failure. |
| `4` | Unsupported inspection/live input, or a scene/live command/export/publication failure. |
| `5` | Unexpected internal CLI failure. |

Requested data (human views, exact XML, and JSON) goes to standard output.
Structured JSON remains available there for a supported malformed source when
Core returns diagnostics. Standard error is reserved for usage errors,
unsupported types, and concise unexpected process failures; normal inspection
findings are not duplicated there. Automation should interpret the process exit
code before inspecting output; warning/error reports at code `1` and structured
fatal reports at code `3` can still contain valid JSON on standard output.

## Architecture and distribution

The standalone Rust MCP adapter under `tools/mcp/` is a process consumer of
this machine interface. It invokes the executable directly with argv, consumes
JSON and exit codes, and does not link against CLI, Core, GUI, format parsing,
or local-IPC implementation. See [MCP adapter](mcp_adapter.md) for its typed
tool surface and stdio startup contract.

`cli/main.cpp` only adapts process arguments and invokes the independently
testable standard-C++ runner. CLI sources consume public Core inspection,
capability, Command, external-scene workflow and local-IPC boundaries.
Inspection semantics stay in Inspection Core, including its private or
transitive reader dependencies. CLI code does not include or directly call MVR
or GDTF reader implementations. The neutral external-scene workflow composes
the acquired-package reader, shared Command text processor, headless mutation
host, and canonical MVR exporter; CLI code owns only grammar, output policy,
and result formatting.

The command starts no `wxApp`, creates no window, and initializes no App, GUI,
viewer, ConfigManager, localization, application project state, library, or
credential service. `scene` owns an isolated headless scene; `live` uses only
the loopback client transport. The executable remains a Windows console program
and a non-bundle macOS executable, installed in normal release packages through
`cmake/PerastageInstall.cmake`. Because the CLI never owns or loads
credential storage, user-secret services, or application networking state, those contents
cannot enter its output; adding such a dependency is forbidden rather than
handled by output scrubbing. Reports expose the requested source path and
archive/XML locations supplied by Inspection Core, but not private temporary
workspace paths used by implementations.

## Active-scene DMX

Start Perastage and open the project in the desktop app. Use `perastage-cli live query scene.objects.list` to find exact fixture UUIDs. Replace the example UUIDs below. No DMX command reads or replaces the GUI selection.

```sh
perastage-cli live query scene.patch.status --args '{"universe":2}'
perastage-cli live query scene.patch.validate --args '{"fixture_uuids":["A"]}'
perastage-cli live query scene.fixture.modes --args '{"fixture_uuids":["A","B"]}'
perastage-cli live execute scene.fixture.mode --args '{"fixture_uuids":["A","B"],"modes":["Basic","Extended"]}'
perastage-cli live execute scene.patch.update --args '{"fixture_uuids":["A","B"],"addresses":["2.1",""]}'
```

Status and validation accept either or both filters. Omit both to inspect all fixtures. Status returns primary addresses, MVR break starts and inclusive occupied ranges as `[mvr_break, universe, first, last]`. Validation returns only findings. Check `result.findings` for overlaps, missing assignments, overflow, unresolved channels and unknown footprints. An overlap is a warning even if the other fixture is outside the UUID filter. Only resolved physical offsets contribute occupancy. Mode queries report footprints by GDTF break, where break 1 corresponds to MVR break 0.

Each edit pairs unique UUIDs with values in array order. An empty address clears only the primary assignment. Exact mode names come from the fixture's current GDTF. Changes preserve secondary assignments and network data. An invalid target, lock, unavailable mode or incompatible range rejects the whole batch. A changed batch produces one Undo entry. Compare `result.fixtures` by UUID for previous and resulting values. Check `ok` and `result.success` before using the result.

### Preview and apply AutoPatch

```sh
perastage-cli live query scene.autopatch.preview --args '{"scope":"selection","fixture_uuids":["B","A"]}'
perastage-cli live execute scene.autopatch.apply --args '{"scope":"selection","fixture_uuids":["B","A"],"preview_token":"TOKEN"}'
perastage-cli live query scene.autopatch.preview --args '{"scope":"global","start_universe":3,"start_channel":1}'
```

Inspect the preview first. Replace `TOKEN` with `result.preview_token`. Selection scope places fixtures in the supplied order after the last remaining allocation. Global scope uses normal position and topology grouping, starting at 1.1 by default. To apply globally, pass the same options, token and every preview fixture UUID in `fixture_uuids`. Preview again after a scene change. AutoPatch requires known single-break footprints for targets and retained patches. Use manual primary edits for supported multi-break fixtures. The existing 32 KiB live argument limit applies, including the complete global UUID list. Use smaller explicit selection batches where sequential placement is appropriate.

## Live GDTF catalog

Start Perastage and enable live access. Only the desktop application can open or save projects.
Each catalog request starts a background job. **Poll after each start** using the returned
`result.job_id` before starting another operation. Replace the sample job and revision IDs.

```sh
perastage-cli live query scene.gdtf.status
perastage-cli live query scene.gdtf.job --args '{"job_id":"1"}'
perastage-cli live query scene.gdtf.search --args '{"manufacturer":"Martin","model":"Quantum","limit":5,"offset":0}'
perastage-cli live query scene.gdtf.rank --args '{"manufacturer":"Martin","model":"MAC Quantum","mode":"Basic","footprint":17}'
perastage-cli live query scene.gdtf.rank --args '{"fixture_uuid":"<active fixture UUID>"}'
perastage-cli live query scene.gdtf.revision --args '{"rid":"93699"}'
perastage-cli live execute scene.gdtf.refresh
perastage-cli live execute scene.gdtf.download --args '{"rid":"93699"}'
perastage-cli live execute scene.gdtf.cancel --args '{"job_id":"7"}'
```

- Check `result.state` even when IPC succeeds. Poll `running` or `cancelling` until
  `completed`, `cancelled` or `failed`. Inspect `result.error` on failure.
  One job runs at a time (`busy`). Starting another expires the previous result
  (`unknown_job`). Cancellation is cooperative. Check the final result before retrying.
- Cached queries need no login. Status reports `fresh`, `stale`, `no_cache` or
  `unavailable`. Search combines optional `general`, `manufacturer` and `model`.
  Follow `next_offset` until null, restarting if `generation` changes.
  Offsets start at zero and allow up to 100000000. Search and rank return up to
  20 entries (default 10). Text fields allow 1–256 UTF-8 bytes. RIDs and job IDs
  are decimal strings up to 20 digits. Narrow the query on `response_too_large` (1 MiB).
- Rank by model with optional manufacturer, mode and footprint (1–512), or by
  active fixture UUID alone. Inspect `dictionary` separately from `ranking`.
  Review reasons, warnings, `recommended_rid` and `automatic_download_rid`.
  Neither ID triggers a download. For an ambiguous request, inspect revisions and
  choose the exact RID against the rider. Records without an RID are diagnostic only.
- Only refresh and download contact Share. For `login_required`, sign in and save
  credentials in Perastage. Never pass secrets, URLs or output paths to the CLI.
  Download requires a unique downloadable RID in the cached catalog. Verify the
  chosen mode, footprint and breaks in `asset.actual_modes` against catalog estimates.
  The asset includes a SHA-256 digest, fixtures library folder and filename.
  The package FixtureTypeID, Share UUID and RID identify different things.
  Download alone leaves fixtures and dictionary mappings unchanged.

## Replace active fixture profiles

First complete a live Share download. Use its exact RID and a mode from
`asset.actual_modes`. The app retains the most recent successful live download
for replacement. Download again after restarting or choosing another revision.
Replace the examples with real fixture UUIDs and the returned preview token.

```sh
perastage-cli live query scene.gdtf.replace.preview --args '{"fixture_uuids":["A","B"],"rid":"93699","mode":"Basic"}'
perastage-cli live execute scene.gdtf.replace.apply --args '{"fixture_uuids":["A","B"],"rid":"93699","mode":"Basic","preview_token":"TOKEN"}'
```

These two calls return directly. Review `fixtures`, `change_count`, `sha256` and
`findings`. Keep the same ordered list of 1–256 distinct UUIDs, RID and exact
mode for apply. The selected fixtures in the UI need not be the targets.
A protected or missing target, unverified footprint, incompatible break,
universe overflow or missing network geometry blocks the entire batch.
Overlaps remain warnings. Finish any current edit or import before retrying
`scene_busy`. On `stale_preview`, review a new preview. Never blindly retry apply.

A changed batch creates one Undo entry. A no-op creates none. The operation
retains fixture IDs, user data, placement, patch and network assignments while
updating the profile and derived physical properties. Save and reopen the project
from the desktop application.

## Build a small rig in the active scene

Open a disposable project and enable experimental external control for this
launch only. Authorize edits and fixture imports. Turn access off after testing. Save manually.

This shell example uses jq and the bundled Generic profile. Use the actual
returned UUIDs. Check that the selected package and mode match the rider before
applying. If the file is absent, use the existing GDTF search and download
tools and wait for the job to complete. Search local assets by RID and compare
the download SHA-256. Creation never chooses or downloads a substitute.

```sh
scene_context() {
  perastage-cli live query scene.build.context | jq -er .result.context
}
layer=$(perastage-cli live execute scene.build.definition.create --args \
  "$(jq -nc --arg c "$(scene_context)" '{context:$c,kind:"layer",name:"Tour rig"}')" | jq -er .result.uuid)
perastage-cli live query scene.build.assets --args '{"kind":"fixture","search":"Generic_1ch"}'
# Copy the chosen asset_id below.
asset='ASSET_ID'
perastage-cli live query scene.build.asset --args "$(jq -nc --arg a "$asset" '{kind:"fixture",asset_id:$a}')"
batch=$(jq -nc --arg c "$(scene_context)" --arg l "$layer" --arg a "$asset" \
  '{context:$c,layer_uuid:$l,asset_id:$a,mode:"1ch",names:["Key L","Key R"],poses:[-1000,0,5000,0,0,0,1000,0,5000,0,0,0]}')
plan=$(perastage-cli live query scene.build.fixtures.preview --args "$batch")
echo "$plan"
token=$(echo "$plan" | jq -er .result.preview_token)
created=$(perastage-cli live execute scene.build.fixtures.create --args \
  "$(echo "$batch" | jq -c --arg t "$token" '.+{preview_token:$t}')")
patch=$(echo "$created" | jq -c '{fixture_uuids:[.result.objects[].uuid],addresses:["1.1","1.2"]}')
perastage-cli live execute scene.patch.update --args "$patch"
perastage-cli live query scene.patch.validate
```

Use a fresh context after every edit. A pose is world X, Y, Z in mm followed
by roll, pitch, yaw in degrees. Concatenate six numbers per name, up to 64
items per request within the existing 32 KiB arguments limit. Each batch
shares layer_uuid, optional class_uuid and optional position_uuid. Screens
omit position_uuid. Fixture IDs are positive integers or allocated from the
lowest unused positive number. Creation leaves patch empty. Only exact modes
with known positive footprints and supported breaks are accepted.

List assets with kind fixture or truss, optional filename, alias or RID search,
offset and limit (default 4, maximum 8). Only managed local GDTFs are eligible.
Discovery is bounded to 4096 library entries per kind, 1024 project references
and 32 MiB per package. Use the exact asset_id from the result. Inspect the
actual package with scene.build.asset. Catalog revision metadata alone is
insufficient. Use explicit stock asset IDs for runs, one per nominal size
(500, 1000, 2000, 3000 mm). Supply one start pose, one name and length_mm.
Without asset_ids the preview is generic. Unresolved segments and residuals
require accept_generic set to true on apply. Review offsets and span first.

Use scene.build.properties with parallel kinds and uuids arrays. Supported
kinds are fixture, truss, support, scene_object and group. Supply the same
arrays for assignment and group membership edits. The assignment kind is
layer, class or position. An empty uuid clears class or position. Membership
pages support offset, limit up to 32 and member_offset for pages of 64 members.
A name edit can include parallel fixture functions. Use capabilities for the
complete list of arguments.
