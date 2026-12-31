# GDTF electrical power

Core's `ReadGdtfPower` is the canonical reader. The legacy snapshot fields
`powerConsumptionWPresent` and `powerConsumptionW` expose only planning/input
power. Absence stays explicit; authored zero remains present and diagnostic.
Raw attribute text, parsed optional values and paths are retained separately
for Consumers, Properties and Beams.

Resolution prefers one unambiguous Consumer `ElectricalPayLoad` (also reads
`ElectricalPayload`), then one Properties/PowerConsumption value, then unknown.
Multiple Consumers, multiple instances of an input, or unresolved input topology
leave planning power unknown even if Properties provides a candidate. Multiple
Properties entries are not summed. A 1% relative / 0.001 W absolute tolerance
identifies material disagreement between the two representations.

Emitter total never supplies planning power. A common named DMX geometry root
is traversed when available. Without named mode roots, unreferenced top-level
roots are traversed; referenced definitions are not also counted as independent
roots. Each GeometryReference expands its target once per physical instance.
An active recursion stack detects cycles, while ambiguous/missing names,
incompatible mode roots, recursion limits and non-finite totals leave the total
unresolved. Invalid Beam values also suppress the derived total, independently
of valid electrical input. No partial total is published.

Diagnostics cover unknown planning power, ambiguous Consumers/Properties,
conflicting electrical values, malformed/negative/zero electrical values,
invalid Beam values, unresolved geometry and emitter total exceeding input.
Input above emitter total is allowed. The Inspector shows resolved power,
canonical source path, informational Beam total and diagnostics. Core diagnostics
are technical English; labels are localized at the GUI boundary.

## Fixture input and editing

`Fixture::InputPowerW()` returns the optional GDTF input cached on each bound instance. Replacement and document edits refresh it from the definition. Undo and recovery snapshots carry this optional value with the binding. The fixture table, properties, labels and layouts consume it without writing formatted values back. Missing input stays unknown, including when a Beam has a valid rating.

Edit Fixture routes power through the same shared-resource or explicit variant plan as description and weight. A single unreferenced GDTF 1.2 WiringObject Consumer can receive an ElectricalPayLoad correction even if the numeric attribute was missing or malformed. An existing Properties/PowerConsumption with a valid Connector can receive a Value correction when it is the sole declaration. Preserve other electrical attributes. Reject competing declarations, multiple or referenced Consumers and unknown document versions. Missing wiring must be authored separately.

The project editor checks the staged archive against the bundled XSD for GDTF 1.2. Earlier supported Properties representations retain their version and use the existing structural checks. The adapter verifies the canonical reread before publishing a fresh file. One effective document commit records one standard Revision. Cancellation and failed checks retain the old binding and archive.

## Previous project data

Older manual watt values are ignored and dropped on save. The obsolete PSTG key `fixture_planning_power_overrides` is excluded. Perastage FixturePlanningMetadataMap still carries weight. Its former power attributes and nonstandard Fixture/PowerConsumption are ignored. MVR exchange uses the bound GDTF and never patches electrical properties from a scene value. Foreign provider data remains independent.
