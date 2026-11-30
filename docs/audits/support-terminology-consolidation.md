# Support terminology consolidation

MVR 1.6 defines the [Support node](https://github.com/mvrdevelopment/spec/blob/main/mvr-spec.md#node-definition-support).
The pinned schema uses `Support` as the interchange element. The general
entity includes hoists and supports without motor metadata. The Data Views
tab, common selection and editing, and print/CSV table use Support terminology.

`gui/supporttablepanel.*` owns the native table. The edit adapter in
`gui/supporttable/` retains UUID-based writes through the same named model
columns and history boundaries. The future table identifier is `supports`.
The Data Views pane keeps the AUI name `DataNotebook`. The conversion menu
keeps the routed numeric command ID `ID_Tools_ConvertToHoist` and displays
**Convert to Support**. Existing command/API input and response contracts
continue to use their established identifiers.

## Export preference compatibility

| Canonical field ID | Accepted prior semantic ID | Existing value |
| --- | --- | --- |
| `support.id` | `hoist.id` | The table's display ID |
| `support.type` | `hoist.type` | The standard MVR support function displayed in Type |
| `support.chain_length` | `hoist.chain_length` | MVR chain length |
| `hoist.function` | `hoist.function` | Perastage hoist function/category displayed in Function |
| `hoist.motor` | `hoist.motor` | Motor name |
| `hoist.dummy_preset` | `hoist.dummy_preset` | Dummy hoist preset |

The persisted key is `support_print_columns`. The reader retains the first
occurrence of each recognized field in saved order. English and shipped
localized historical labels, including **Hoist ID**, still resolve. The short
keys `position`, `type` and `id` resolve to their Support columns. Unknown
or ambiguous labels are skipped. Cancelling the column picker leaves the
stored preference untouched. Accepting it saves canonical IDs, following
the existing preference policy for print and CSV.

## Rigging and file compatibility

The Support summary groups by the exact stored MVR function. An empty value
is presented as **Unspecified support function**, independently of authored
function groups. Rigging counts and sums all supports per position with the
existing weight and rounding rules. Motor presets, load distribution,
capacity warnings and capacity-based hoist symbols keep their existing
behavior. The symbol renderer uses hoist-shaped glyphs without adding an
object classification rule.

MVR and PSTG serializers, the root `HoistInfoMap/HoistInfo` extension,
legacy `HoistInfo` and `MotorInfo` readers, and application-specific motor
metadata are outside the rename. The existing
[extension contract](../developer/technical-notes/mvr_hoistinfo_schema.md)
continues to apply. CLI, OSC, MCP and live-session payload schemas keep their
existing names and values.

## Verification

Regression coverage checks old and current column tokens, language and unit
aliases, unsupported values, deduplication, canonical round trips, and
header/value alignment after on-screen column reordering or hiding. The native
viewport smoke checks the tab, UUID selection without motor metadata and
separate summary groups, and preference preservation when cancelling export. Existing edit, rigging, command, schema and archive
round-trip suites cover the behavior shared with the preceding PR. The change
adds no table registry or Support subtype policy.
