# MCP adapter

## Scope and ownership

`tools/mcp/` contains a small standalone Rust server built with the official
`rmcp` SDK. It is an external tools adapter, not a Perastage application
module. It must not link to or import Perastage Core, GUI, scene models,
MVR/GDTF readers, or local-IPC implementation. Instead, it launches the experimental
`perastage-cli` executable directly with an argv vector and consumes its JSON,
exit status, and diagnostic stream. No request is passed through a shell.

The adapter exposes MCP tools only. It has no prompts, resources, AI behavior,
authentication, network listener, HTTP transport, or general command tool.
`tests/check_mcp_adapter_boundary.sh` protects these constraints. Perastage
continues to own inspection, validation, queries, mutation transactions, Undo,
dirty-state handling, and GUI refresh behavior.

## Tool surface

| MCP tool | Effect | Perastage CLI mapping |
| --- | --- | --- |
| `discover_capabilities` | Read-only | `capabilities --json` |
| `inspect_mvr` | Read-only | `inspect PATH --json`, restricted to `.mvr` |
| `inspect_gdtf` | Read-only | `inspect PATH --json`, restricted to `.gdtf` |
| `live_scene_summary` | Read-only | `live query scene.summary` |
| `live_current_selection` | Read-only | `live query scene.selection.get` |
| `live_objects_list` | Read-only | `live query scene.objects.list` |
| `live_object_get` | Read-only | `live query scene.object.get --args '{"kind":"fixture","uuid":"…"}'` |
| `live_layers_list` | Read-only | `live query scene.layers.list` |
| `live_groups_list` | Read-only | `live query scene.groups.list` |
| `live_selection_update` | Selection-only | `live execute scene.selection.update --args '<typed arguments>'` |
| `live_selection_clear` | Mutating | `live command clear` |
| `live_position_transform` | Mutating | Typed single-axis millimetre values translated to `pos` syntax |
| `live_rotation_transform` | Mutating | Typed single-axis degree values translated to `rot` syntax |
| `live_batch_transform` | Mutating | `live execute scene.transform.batch --args '<aligned typed lists>'` |
| `live_autopatch_apply` | Mutating | `live execute scene.autopatch.apply` |
| `live_autopatch_preview` | Read-only | `live query scene.autopatch.preview` |
| `live_fixture_mode` | Mutating | `live execute scene.fixture.mode` |
| `live_fixture_modes` | Read-only | `live query scene.fixture.modes` |
| `live_patch_status` | Read-only | `live query scene.patch.status` |
| `live_patch_update` | Mutating | `live execute scene.patch.update` |
| `live_patch_validate` | Read-only | `live query scene.patch.validate` |
| `live_gdtf_status` | Read-only | `live query scene.gdtf.status` |
| `live_gdtf_search` | Read-only | `live query scene.gdtf.search` |
| `live_gdtf_revision` | Read-only | `live query scene.gdtf.revision` |
| `live_gdtf_rank` | Read-only | `live query scene.gdtf.rank` |
| `live_gdtf_job` | Read-only | `live query scene.gdtf.job` |
| `live_gdtf_refresh` | Updates cache | `live execute scene.gdtf.refresh` |
| `live_gdtf_download` | Stores library asset | `live execute scene.gdtf.download` |
| `live_gdtf_replace_preview` | Read-only | `live query scene.gdtf.replace.preview` |
| `live_gdtf_replace_apply` | Mutating | `live execute scene.gdtf.replace.apply` |
| `live_gdtf_cancel` | Requests cancellation | `live execute scene.gdtf.cancel` |

For a manual rider check, use the [catalog job protocol and limits](cli.md#live-gdtf-catalog).
After each request poll `live_gdtf_job` with the returned ID, for example `{"job_id":"1"}`.

1. Check `live_gdtf_status` with `{}`. If needed, sign in and save credentials in
   Perastage and explicitly call `live_gdtf_refresh` with `{}`.
2. Try `live_gdtf_rank` with `{"manufacturer":"Martin","model":"MAC Quantum"}`.
   Compare Wash and Profile using `live_gdtf_search` with `{"general":"Quantum"}`.
   Results depend on the snapshot and matching preferences. Check ambiguity and
   the rider's mode and channel count before deciding.
3. Inspect the chosen RID with `live_gdtf_revision`, for example `{"rid":"93699"}`.
   Pass the same argument to `live_gdtf_download` and verify the actual package modes.
   Confirm that the scene and selection are unchanged. Use `live_gdtf_cancel`
   with the job ID to request cancellation during a long operation.

For [profile replacement](cli.md#replace-active-fixture-profiles), use the last
successful live download. Both calls below return directly without polling.

1. Select an unrelated fixture in the desktop app. Call `live_gdtf_replace_preview`
   with `{"fixture_uuids":["A","B"],"rid":"93699","mode":"Basic"}`, using real
   UUIDs and an exact downloaded mode. Review the proposed changes and warnings.
2. Call `live_gdtf_replace_apply` with
   `{"fixture_uuids":["A","B"],"rid":"93699","mode":"Basic","preview_token":"TOKEN"}`.
   Use the returned token. Verify unchanged selection, addresses and positions.
3. Check one Undo and Redo in Perastage, including Properties, Position Tool and
   the 2D and 3D views. Verify the profile survives a manual save and reopen.

MCP cannot open, close or save projects.

The DMX tools forward the same typed arguments as the [live CLI](cli.md#active-scene-dmx).
For example, call `live_patch_status` with `{"universe":1}` or
`live_autopatch_preview` with `{"scope":"selection","fixture_uuids":["A","B"]}`.
Use the returned token with the same options and explicit UUIDs in
`live_autopatch_apply`. Only the active scene is accessible for DMX operations.

Selection transforms require an axis, value, relative/absolute choice,
world/local space, and group choice. Batch transforms require explicit typed
targets and ordered components. The optional port is the only endpoint setting. The
adapter does not supply an implicit selection, infer a transform, accept
free-form Console text, or expose destructive conversion/grouping operations.
Mutation requests therefore continue through the running application's normal
semantic command validation and mutation publication path.

`live_batch_transform` takes `targets`, an ordered non-empty array of
`{kind, uuid, components}` entries. Each target's non-empty `components` array
contains `{kind, axis, value, mode, space}` entries. Target kinds are `fixture`,
`truss`, `support`, `scene_object`, and `group`; component kinds are `position`
and `rotation`. Position values are millimetres and rotation values are
degrees. Every component explicitly chooses an `x`, `y`, or `z` axis, an
`absolute` or `relative` mode, and `world` or `local` space. Local axes affect
relative operations; absolute components retain the existing transform
semantics. Repeated targets and components retain their input order.

The adapter checks non-empty target/component lists and UUIDs, typed enum
tokens, and finite values. It flattens target components in order into
`target_kinds`, `target_uuids`, `component_kinds`, `axes`, `values`, `modes`, and
`spaces`, then passes that JSON as a single argv value to the allowlisted
`scene.transform.batch` operation. It performs no scene lookup, mutation, or
layout calculations. Object existence, kind matches, preview execution, and
atomic publication remain owned by Perastage. The existing selection transform
tools retain their original mappings and behavior.

An explicit child target is never promoted to its parent or root group. An
explicit `group` target uses the existing descendant synchronization behavior.
The batch preserves the current selection. A rejected batch changes nothing;
a successful scene change creates one Undo entry and publishes once. A
semantic no-op creates no Undo entry or dirty state. Clients calculate any
desired layout themselves and submit the resulting coordinates.

Object lookup accepts all Query kinds, including `group`. Typed selection
update accepts `fixture`, `truss`, `support`, and `scene_object`. Its required
input is `target_kind`, `preserve_existing`, and ordered `operations`, each
containing an `add` or `remove` kind and explicit `{kind, uuid}` objects.
Every object must belong to the target category and exist in the scene.
`preserve_existing: false` replaces only that category before applying the
operations; `true` adds/removes from its current selection. Empty operations
with `false` clear that category. Other categories retain their selection.

The adapter flattens operations in order to the Command Core argument lists
`operation_kinds`, `object_kinds`, and `object_uuids`, alongside `target_kind`
and `preserve_existing`, then invokes `live execute` with `--args` as one argv
value. This uses the generic versioned local-live machine contract and the
existing semantic selection Command. Selection update creates no scene change,
Undo entry, or dirty state; normal application publication synchronizes tables,
2D/3D highlights, and Layout Viewer selection. Legacy `live_selection_clear`
retains its existing Console-compatible behavior.

Object discovery returns Query Core descriptors, including stored fixture IDs
and patch addresses when applicable. Clients filter those values themselves;
MCP implements no object lookup, classification, or filtering logic.

Each call returns a structured object containing `success`, `exit_code`, the
CLI `result`, and `stderr`. Structured Perastage results and diagnostics are
preserved even when the CLI returns a non-zero status. An unavailable CLI or
live endpoint is reported as an MCP tool error with structured adapter or CLI
diagnostics rather than being mistaken for an empty result.

## Batch transform example

Discover UUIDs with `live_objects_list` or `live_groups_list`, then replace the
example UUIDs with explicit targets in the current scene. Positions are in
millimetres and rotations in right-handed degrees (X Roll, Y Pitch, Z Yaw).
Absolute values edit world Euler components. Relative values act around the
specified world or local axis. Review scripts using values from the former
Euler convention. [Scene rotation conventions](rotation_conventions.md)

Submit this payload to
`live_batch_transform`:

```json
{
  "targets": [
    {
      "kind": "fixture",
      "uuid": "fixture-a-uuid",
      "components": [
        {"kind": "position", "axis": "x", "value": -2000, "mode": "absolute", "space": "world"},
        {"kind": "position", "axis": "y", "value": 1500, "mode": "absolute", "space": "world"}
      ]
    },
    {
      "kind": "fixture",
      "uuid": "fixture-b-uuid",
      "components": [
        {"kind": "position", "axis": "x", "value": 2000, "mode": "absolute", "space": "world"},
        {"kind": "rotation", "axis": "z", "value": 45, "mode": "relative", "space": "local"}
      ]
    }
  ]
}
```

## Local client setup for 1.8.0

This experimental integration requires a local host that can launch a stdio
process. ChatGPT web cannot directly launch the executable. Remote connectors
require another transport or integration. Perastage provides no daemon, tunnel
or remote service. The client owns the process and Perastage never edits its files.

1. Open a disposable project. Under **Preferences → Interface → External Control**
   run **Test installation** for both executables. Choose a trusted client, copy
   configuration, merge it into the host and restart the host.
2. Check **Allow local CLI/MCP access**, then **Authorize now**. The listener
   starts disabled every launch. Listening on 127.0.0.1 port 49155 alone
   grants nothing. Free the port in other instances if unavailable.
3. Run **Test live read**, then `live_scene_summary`. Grant only what you need.
   Changing permissions revokes immediately. Authorize again to apply them.
4. Use **Revoke access** when finished or uncheck access to stop listening.
   These controls act immediately, independently of Apply or Cancel. Switching
   projects or restarting requires fresh pairing. The same configuration works.

| Grant | Allowed operations |
| --- | --- |
| Paired, read only | Scene, selection, library metadata, patch and mode queries, AutoPatch and truss previews |
| Edit | Selection and transforms, patch, mode, organization, pipe, screen and truss changes |
| GDTF Share and fixture imports | All Share operations including cached queries, jobs, refresh, download, replacement and fixture previews |
| Both | Also create fixtures and apply replacements |

One active pairing uses a fresh 256-bit OS random key in a private directory
and owner-only file. Configuration contains only its path. The adapter passes
that reference only to live CLI calls. PS2 authenticates the listener first,
then the exact request with HMAC-SHA256 and fresh challenges on each connection.
Legacy clients fail closed. No client connection is maintained between calls.
Revoke explicitly after disconnecting a host. Existing committed changes and
published library downloads remain. Preview IDs never grant access.

This experimental mechanism assumes trusted local software. Processes running
as the same OS user can read the key and impersonate a paired client. It provides
neither sandboxing nor process identity. Keep client settings private. Pair again
for `unauthorized` or `stale_session`, check grants for `permission_denied`,
check the listener for `unavailable` and install matching binaries for
`unsupported_version`. Inspect the scene before retrying an interrupted edit.

| Package | Command | Arguments |
| --- | --- | --- |
| Windows Inno | `C:\Program Files\Perastage\perastage-mcp.exe` | none |
| macOS 15 / 26 arm64 | `/Applications/Perastage.app/Contents/MacOS/perastage-mcp` | none |
| Linux AppImage | `/home/me/Applications/Perastage-1.8.0-x86_64.AppImage` | `--mcp` |
| Arch | `/usr/bin/perastage-mcp` or `/opt/perastage/perastage-mcp` | none |
| Microsoft Store | Experimental user execution alias `%LOCALAPPDATA%\Microsoft\WindowsApps\perastage-cli.exe` | `--mcp` |

These are configuration examples, without end-to-end host certification.
Use the stable AppImage file, never its temporary mount point.

[Claude Desktop](https://modelcontextprotocol.io/docs/develop/connect-local-servers)
in `claude_desktop_config.json`

```json
{"mcpServers":{"perastage":{"command":"C:\\Program Files\\Perastage\\perastage-mcp.exe","args":[],"env":{"PERASTAGE_LIVE_AUTH_FILE":"C:\\Users\\me\\.perastage-live\\claude"}}}}
```

[VS Code](https://code.visualstudio.com/docs/agents/reference/mcp-configuration)
in local `mcp.json`

```json
{"servers":{"perastage":{"type":"stdio","command":"/home/me/Applications/Perastage-1.8.0-x86_64.AppImage","args":["--mcp"],"env":{"PERASTAGE_LIVE_AUTH_FILE":"/home/me/.perastage-live/vscode"}}}}
```

[Codex CLI and IDE](https://developers.openai.com/codex/mcp/) in `~/.codex/config.toml`

```toml
[mcp_servers.perastage]
command = "/Applications/Perastage.app/Contents/MacOS/perastage-mcp"
args = []
env = { PERASTAGE_LIVE_AUTH_FILE = "/Users/me/.perastage-live/codex" }
```

For GDTF Share, sign in and save credentials in Perastage before refresh or
download. Never include credentials in a client config or prompt. Run one job
at a time and poll `live_gdtf_job` to completion. Only the latest successful
live download is retained for replacement. Check the actual modes, preview
and apply before downloading another revision. Disabling access ends the session
and discards this replacement slot.

## Maintainer walkthrough on Windows

1. Open the **Store MSIX Packaging Validation** run for the branch and download
   **Perastage-windows-installer**. Extract and run `Perastage_<VERSION>_Setup.exe`
   on a test PC without the Store edition. Expect `Perastage.exe`,
   `perastage-cli.exe` and `perastage-mcp.exe` together. The unsigned
   **Store-Perastage-windows-msix** artifact is for submission validation.
2. Open a disposable project. Under Preferences → Interface → External Control,
   check the two installed indicators and run **Test installation** before
   enabling anything. Pick **Codex Desktop / CLI**, copy configuration, enable
   local access, authorize edits and run **Test live read**.
   Your client choice is saved on Apply. Access expires at exit.
3. In Codex Desktop open Settings → MCP servers and open the user configuration
   file (or edit `%USERPROFILE%\.codex\config.toml` for a native Windows
   client, under `CODEX_HOME` if overridden). Merge the copied table once,
   replacing an old Perastage table. Reload Codex. The local MCP list should
   show perastage and 53 tools. CLI users can inspect `codex mcp get perastage`
   and the interactive `/mcp` inventory. A WSL or remote host can have a different
   filesystem and configuration. Use the same Windows account and environment.
4. Send these prompts separately and inspect the tool call names and results.
   Approve only the intended actions. Before the last prompt, select one
   editable fixture manually and record its X coordinate.

   - “Use only Perastage MCP. No terminal, CLI or source files. Call
     live_scene_summary and list the first five fixtures with live_objects_list.”
   - “Use only Perastage MCP. No terminal, CLI or source files. Call live_layers_list,
     live_groups_list and live_current_selection. Show names and UUIDs.”
   - “Use only Perastage MCP. No terminal, CLI or source files. Inspect the selected
     fixture with live_patch_status and report live_patch_validate findings.
     Make no changes.”
   - “Use only Perastage MCP. No terminal, CLI or source files. Read the selection
     again. Stop unless exactly one fixture is selected. Use live_position_transform
     once to add 10 mm on X to it. Do not retry or change the selection.”

5. Check the viewer, Properties, Position Tool and dirty state. Undo once and
   check the original X value and selection. Disable access, Apply, and repeat
   the first query. Expect a connection error. Offline `discover_capabilities`
   should still work. Restart Perastage and verify live access is still off.
   Save or discard changes manually. Never retry a timed-out edit blindly.

If tools are absent, verify the host runs locally, the command path exists,
the configuration has no duplicate server entry, and the host allows stdio.
Remove any stale PERASTAGE_CLI override. For a live failure, check the owning
instance and port. Only the paired listener accepts live requests. Close
other instances when testing.

### Other local clients and model-free checks

- Claude Desktop uses Settings → Developer → Edit Config. Merge the server
  inside `mcpServers` and restart the app.
- In VS Code run **MCP: Open User Configuration**. Merge into `servers`, then
  restart the server from **MCP: List Servers**.
- In [LM Studio](https://lmstudio.ai/docs/app/mcp) use Program → Install →
  Edit mcp.json. Merge the `perastage` entry under `mcpServers`. This is also
  the generic JSON format. Reload the server and inspect the tool list.
- [MCP Inspector](https://modelcontextprotocol.io/docs/tools/inspector) requires
  Node.js on the test machine. In PowerShell run
  `npx @modelcontextprotocol/inspector "C:\Program Files\Perastage\perastage-mcp.exe"`.
  Choose STDIO, Connect, Tools → List Tools. Run `discover_capabilities` and
  `live_scene_summary` with empty arguments before and after pairing. Set the path variable in Inspector before connecting.
  Disconnect and check that the server exits. No AI account is needed.

### Verification status

Native Linux tests cover the generated formats, the stdio protocol, the AppRun
launcher, CLI invocation and the access lifecycle. Codex CLI app-server listed
31 tools from the generated TOML on Linux. This does not certify Codex Desktop,
other clients, full installers or Store activation. The Windows execution alias
is experimental. Test it independently after installation as described in
[packaging](packaging.md). No ODR component is required.

## Developer build and stdio startup

From `tools/mcp`, run `cargo build --locked`, `cargo test --locked` and
`./target/debug/perastage-mcp`. An explicit `PERASTAGE_CLI` must be an
absolute executable path. Otherwise the server resolves its real location,
checks for a sibling CLI and finally searches absolute PATH entries for
standalone development. AppImage dispatch sets the bundled CLI explicitly.
The adapter passes arguments directly and reserves standard output for MCP.
Use `perastage-mcp --version` separately to check the release version.

## Failure handling and smoke check

The adapter accepts four concurrent CLI children. Further calls fail immediately.
Each inspection has ten minutes. Discovery and live operations have 30 seconds.
The two pipes drain concurrently with limits of 64 MiB on stdout and 1 MiB on
stderr. Cancellation, timeout and pipe failures terminate and reap the child.
A live edit may already have reached the application. Inspect the scene before
retrying an uncertain operation. The adapter never retries automatically.

An exit code of zero still requires the operation's JSON envelope. Invalid output
produces an adapter diagnostic and a bounded preview. Nonzero exits retain valid
JSON findings, exit code and stderr. Check the inspection report even when the
tool reports an error. For connection failures, verify that Perastage is running
on the selected loopback port.

On Windows, macOS and Linux, launch the adapter from an MCP client and list
the tools listed above. Call `discover_capabilities` and inspect a Unicode path containing
spaces. In a disposable project, query the scene, select by UUID, apply one
position change and undo it in Perastage. Repeat a query with the application
closed and check the reported connection error.

The pinned `Cargo.lock` resolves `rmcp` 3.x, whose stable protocol support
includes MCP 2026-07-28. Dependency upgrades should retain stdio-only features
and rerun the adapter contract and architecture-boundary checks. Hosted Debug
CI runs `cargo fmt --manifest-path tools/mcp/Cargo.toml --check` and
`cargo test --manifest-path tools/mcp/Cargo.toml --locked`; the workflow
architecture guard protects that coverage.

## Construct an active scene

The [construction inventory](capability_api.md) enumerates 22 additional
typed tools. The adapter passes the same arguments as the [CLI example](cli.md).
Use live_build_context before writing and after any scene change. A context
or preview token detects stale state and grants no permissions. Pair and authorize the required operations first.

For a rider with a front pipe, backdrop screen and two fixtures, first create a
layer with live_build_definition_create using kind layer, name and context.
Replace C with the current context and L with the returned UUID on each call.

| Tool | Example arguments |
| --- | --- |
| live_build_pipes_create | `{"context":"C","layer_uuid":"L","names":["Front"],"poses":[-3000,0,5000,0,0,0],"length_mm":6000,"diameter_mm":50}` |
| live_build_screens_create | `{"context":"C","layer_uuid":"L","names":["Backdrop"],"poses":[0,2000,2500,0,0,0],"width_mm":4000,"height_mm":2000}` |
| live_build_assets | `{"kind":"fixture","search":"Generic_1ch"}` |
| live_build_fixtures_preview | `{"context":"C","layer_uuid":"L","asset_id":"A","mode":"1ch","names":["L","R"],"poses":[-1000,0,5000,0,0,0,1000,0,5000,0,0,0]}` |

Confirm A and the mode with live_build_asset. Pass the same preview arguments
plus preview_token to live_build_fixtures_create. Use live_patch_update or
live_autopatch_preview and live_autopatch_apply with the returned fixture
UUIDs. Pipes start at the supplied point along local X. Omit wall_mm when
unknown. Screens are centered, with width X, height Z and depth Y (100 mm
by default). Dimensions are in millimeters, rotations in degrees.

For manual verification, check scene tables, Navigator, 2D and 3D views,
symbols and Layout. Inspect the objects by UUID, group two, resize one pipe,
undo and redo. Verify selection and the current layer remain unchanged.
Save and reopen in the desktop app. Disable access and confirm live calls fail.
