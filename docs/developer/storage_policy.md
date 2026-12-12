# Perastage runtime storage policy

Perastage separates persistent user data from runtime artifacts so imports, exports, generated resources, and caches have an explicit owner.

## Persistent user data

Project files, user dictionaries, fixture libraries, downloaded fixture assets, preferences, and user-selected source files remain in the existing Perastage user-data and project locations. Runtime cleanup must never delete these paths.

Perastage fixture symbols and user overrides are authoritative project data,
owned by `core/symbols/project_fixture_symbols.*`. Unsaved projects keep them
in project/session state; Save packages referenced, deduplicated bundles in
PSTG `resources/fixture_symbols/` through transactional additional resources.
They stay outside `scene.mvr` and GDTF archives. A disposable runtime cache is
never their sole owner. See the [fixture-symbol resource contract](fixture_symbol_resource_contract.md)
for schema, binding, exact-byte persistence, and transactional load validation.

## Runtime root layout

New runtime artifacts are created below the Perastage-owned system temporary root:

```text
<SystemTemp>/Perastage/
  sessions/<session-id>/
    cache/v1/
  operations/
```

The runtime storage subsystem in `core/runtime_storage.{h,cpp}` is the authoritative API for this layout. Tests may inject a separate root so they do not use the developer's real temporary folders.

## Operation temporaries

Operation workspaces are represented by move-only RAII workspaces. They are unique directories below `operations/` and are deleted recursively on success, failure, cancellation, and exception unwind. Cleanup validates that the target remains inside the Perastage runtime root and logs failures instead of throwing from destructors.

## Scene and session resources

Imported MVR extraction roots, merge resource roots, and converted scene-object resources may outlive the operation that created them. These directories are transferred from an operation workspace into shared scene resource leases. `MvrScene` stores these runtime-only leases; copied scenes and Undo/Redo snapshots share the same lease, and the directory is released when the final scene owner disappears. The lease list is not serialized to MVR, PSTG, JSON, dictionaries, or UserData.

## Session caches

GDTF loader extractions, truss-generated GDTF cache entries, and primitive preview models use a session-scoped cache under `sessions/<session-id>/cache/v1/`. Cache keys include source identity where applicable so unchanged files are reused within a session. Removing a cache entry releases its owned files. Session caches are deleted on clean shutdown through normal lease/workspace destruction and recovered on the next startup when marked stale.

## Persistent bounded caches

No new persistent runtime cache is introduced by this policy. Cross-run caches must use a versioned cache root, last-access metadata, documented size limits, and explicit eviction before being added.

## Crash recovery and legacy cleanup

Each new session directory contains a Perastage marker file. Stale cleanup removes only marked session directories below the Perastage runtime root and never scans or deletes outside that root. Legacy direct children of the system temporary directory with broad prefixes such as `ps_` or `GDTF_` are not deleted automatically because those names are too generic; they may be reported for manual review. Unambiguous future legacy cleanup must require exact Perastage-owned patterns, age checks, containment checks, and link-safety checks.

## Archive extraction security

ZIP-derived workflows must use the shared safe archive extraction policy where compatible. Extraction rejects empty names when inappropriate, absolute paths, drive/root escape forms, `..` components, unsafe normalized destinations, and entries that exceed documented count or size limits. Incomplete workspaces remain operation-owned and are removed automatically on failure.

### Archive read budgets

The standard C++ budget counts entries and decompressed bytes. The wx ZIP
adapter applies it before bytes reach a parser, a retained buffer or an output
file. Header sizes can reject a read early. Observed stream bytes are the
authority for accounting. Full entry reads check the central-directory size
and require wx ZIP's local length and CRC checks to complete. Directory reads
check the entry count and terminal record.

| Workflow | Entries | Bytes per entry | Total decompressed bytes |
| --- | ---: | ---: | ---: |
| MVR import and dictionary bundles | 100,000 | 8 GiB | 64 GiB |
| PSTG and project recovery | 100,000 | 64 GiB | 96 GiB |
| GDTF and legacy truss archives | 16,000 | 512 MiB | 4 GiB |
| Portable Layout templates | 4,096 | 64 MiB image | 256 MiB images plus layout and manifest |

The profiles use binary units. Scene XML is capped at 128 MiB, GDTF
description XML at 64 MiB, and project configuration at 128 MiB. Layout
templates retain the 64 KiB manifest and 16 MiB layout caps. Truss JSON
is capped at 4 MiB, and dictionary bundle JSON entries at 64 MiB. Raw classic
ZIP inventory is capped at 64 MiB of central-directory records and 32 MiB of
entry names. The seekable reader also caps name bytes and allows up to 64 MiB
of container overhead above the decompressed byte budget.

PSTG keeps the established 128 MiB scene spill threshold, 16 MiB/128 MiB
symbol entry/aggregate limits, and 8 MiB/24 MiB derived cache limits.
GDTF canonicalization keeps at most 512 MiB of archive payload in memory,
reserves space for XML and spills large resources to an operation workspace.
Fingerprinting reads resources in canonical order and hashes chunks directly.
These are payload limits. XML, images, scene data, allocator capacity and
renderer resources contribute separate process memory costs.

The MVR and PSTG limits leave room for multi-gigabyte scene packages with
embedded models and textures. A PSTG can hold the embedded MVR alongside
Layout and recovery resources. Typical assets stay below these ceilings.
Archive code can supply a typed finite profile where a caller needs a
different bound. Defaults have no GUI setting. Streaming output checks
available filesystem space, leaves 128 MiB of headroom and checks write,
flush and close results. The filesystem can still report an error if another
process uses the available space during extraction.

wxWidgets 3.2 seeks between central-directory entries on seekable inputs.
Skipping a directory, unsupported resource or unsafe entry in that mode
counts its header and reads no payload. Inspector prefix reads count the
actual prefix. Non-seekable MVR inputs are spooled to a bounded operation
workspace before ZIP processing, so implicit entry closing cannot decompress
unbudgeted data. PSTG, MVR and embedded GDTF each have a separate bounded
pass. Embedded archive readers are invoked for supported resources at known
layers. This policy does not accumulate a single budget across deferred
per-fixture loads or later renderer requests.

### Failure and preservation

MVR registers a resource only after its entry and output file complete. GDTF
rewrites and truss cache extraction publish from staging. PSTG rejects damaged
authoritative payloads before invoking scene or configuration callbacks.
Failed acquisition leaves active project resources and the prior destination
under their existing owners. Derived Layout caches may be discarded and
regenerated. Embedded models, symbols, Layout source data and recovery
payloads remain authoritative.

Dictionary bundle extraction and portable Layout import use the same transfer
checks with their existing transaction and validation rules. Dictionary bundle
publication streams assets, verifies the existing checksums and replaces the
destination after successful ZIP finalization. Inspector keeps
its raw ZIP name validation and format-specific payload caps. Downloaded
GDTF and received MVR packages use the same local readers. Network transfer
limits, destination disk quotas imposed by the operating system, and model
decoder memory are owned by their respective layers.

### Native verification

1. Open a representative PSTG containing a large MVR, images, authoritative
   symbols and Layout preview caches. Compare UUIDs, hierarchy, fixture
   resources, Unicode names and layouts after Save As and reopening.
2. Open or merge an incomplete copy of an MVR while another project is active.
   Check the diagnostic, then save and reopen the original active project.
3. Remove a disposable Layout cache from a test copy of a project. Reopen
   and check that Layout regenerates it and that embedded symbols remain.
4. Import a legacy GDTF with valid Unicode names, replace a fixture resource,
   and export a new MVR. Check the original asset and exported resource
   contents independently.
