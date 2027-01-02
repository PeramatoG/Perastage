# DMX break interchange probe

Run `python3 tests/generate_multibreak_corpus.py /tmp/breaks` from the repository root.
The four synthetic GDTF 1.2 files also travel inside each MVR. The last fixture
deliberately lacks a definition. Start with **Breaks.mvr** (MVR 1.6 integer values).
Use **Dotted.mvr** separately to probe mixed absolute and universe.channel input.
The pinned 1.6 XSD only accepts integer Address text.

These are assumptions under the Perastage mapping, pending measurement in grandMA3.
Each pair gives the MVR break ID and start. Displayed GDTF numbers are one higher.

| Fixture ID | Case | Expected assignments in source order |
| --- | --- | --- |
| 1 | Implicit primary | 0 → 1.1 |
| 2 | Dual | 0 → 1.21, 1 → 2.1 |
| 3 | Missing primary | 1 → 2.21 |
| 4 | Missing secondary | 0 → 1.41 |
| 5 | Sparse | 19 → 3.41, 0 → 1.61, 7 → 2.61 |
| 6 | Geometry reference with Overwrite | 0 → 1.81, 2 → 3.81 (offset 5 occupies 3.85) |
| 7 | Missing definition | 7 → 4.1, occupancy unknown |

1. Import each MVR into a separate empty show. Record console software version,
   warnings, profile substitutions, displayed break numbers and occupied channels.
2. Export without edits and compare GeneralSceneDescription.xml by fixture UUID,
   break ID and absolute address. Record any reordered, inferred or dropped entries.
3. In a separate copy move only fixture 2's second break to 2.101. Re-export and
   reopen in Perastage. Check that the primary remains 1.21 and compare the other
   six fixtures against the unedited export.
