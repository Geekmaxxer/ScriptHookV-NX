# Mutable INI preset workflow

This example loads a UTF-8 configuration larger than the fixed startup reader,
checks 264 entries, edits typed values, retains repeated keys and serializes a
multiline value whose contents collide with the first output delimiter. It writes
and byte-verifies a separate candidate, reloads it, then audits owner cleanup.

```powershell
python tools/build_mod.py --project examples/ini-presets/project.json --output out/ini-presets --devkitpro C:/devkitPro
```

The C, C++, numeric and stdio profiles are enabled. The exact pending Batch 9
runtime supplies writable streams; no additional runtime change is required.

Files belong only to `settings/ini-presets-example/`. `input.ini` is created
exclusively and checked against generated reference bytes before use. A conflicting
existing input is preserved/refused. `edited.ini` is a disposable output fixture,
rewritten deliberately on each run. Store no personal data under those names.
`result.txt` retains the latest lifetime only. No game/save files are accessed.

Load twice and let each run finish. Expected result: all eight verification and
completion flags are 1, `entries=264`, `failed=0`, final allocations/resources 0
and `owner_cleanup_complete=1`. After an initial complete run has created input,
test Kill during a later transfer, then Load to completion. Partial edited output
is expected after Kill. Do not cancel initial fixture creation; an interrupted
input is preserved for inspection rather than silently replaced.

Use the [single combined checklist](../service-acceptance/README.md) with
writable-stream testing. [Contracts](../../docs/reference/INI-DOCUMENTS.md) and
[verification](../../docs/verification/INI-DOCUMENTS1.md) distinguish synchronous
parsing, bounded input transfer and physical performance acceptance.
