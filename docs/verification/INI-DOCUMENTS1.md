# Mutable INI document verification

Date: 2026-11-02. The new SDK helpers add mutable INI configuration using existing
container, memory, resource, numeric and file services. The pending writable-stream
kernel remains unchanged. No game API, offset, native signature or stable release
is modified.

## Implementation and evidence gates

- [x] Provide UTF-8 sections/keys, repeated values, multiline text and empty sections.
- [x] Provide typed edits, section/key removal, copying and move ownership.
- [x] Preserve old documents and serialized output after rejected replacements.
- [x] Bound input/text/entry/section data separately from the global heap budget.
- [x] Provide chunked file loading that retains the prior complete result.
- [x] Provide a complete 264-entry editable preset and final cleanup probe.
- [x] Pass 285 INI checks, three profile checks and 17 exact two-probe kit checks.
- [x] Pass 44 portable tests and verify unchanged runtime/earlier stream NRO identities.
- [x] Reproduce the runtime, both probes and all 19 kit files from an isolated 624-file source export.
- [ ] Accept both pending probes and broader observations in one Switch session.
- [ ] Measure substantial parse/serialize cost, stack, fragmentation and long sessions.

The pinned [Menyoo configuration source](https://github.com/MAFINS/MenyooSP/blob/b894e14f31490fbb91740dc554111bda5be39608/Solution/source/Menu/MenuConfig.cpp)
uses editable SimpleIni data; its speech/preset paths also enumerate repeated
values and sections. The existing fixed reader supplies no editable document.
This milestone addresses that source-adaptation gap with authored SDK code.
It copies no Menyoo/SimpleIni implementation and does not establish their full
library ABI, INI-dialect or gameplay compatibility. Menyoo porting remains separate.

Normal INI parsing/copying/serialization is synchronous. A bulk 2,000-record trial
exceeded the original local 50-million-instruction allowance without producing a
completed result. It is not accepted by that trial. Local bulk allowances and
smaller completed cases must be recorded independently of physical frame-time
or fragmentation results.

See [contracts and limits](../reference/INI-DOCUMENTS.md),
[complete workflow](../../examples/ini-presets/README.md) and
[one consolidated checklist](../../examples/service-acceptance/README.md).

## Local result

The [compact record](../../evidence/ini-documents1-local-20261102/verification.json)
identifies source/results and all 305 ARM64 checks. It verifies 1,024 records with
an independent standard INI parser, mutable repeated-value models, allocation
failures, typed/UTF-8 limits, transfer cancellation and owner isolation. The exact
two-probe workload completes repeated runs and three cancellation/restart phases;
conflicting input is preserved, and valid restored input permits recovery.
Text/integer/Boolean access works with only C/C++; numeric values work with all
six profiles linked. This is local execution, not physical acceptance.

The source ZIP was extracted and built outside the working tree. Its 44 portable
tests pass, and the runtime, both NROs and all 19 contained kit files reproduce
byte for byte. The final source export differs only in completed verification
records and the corresponding roadmap checkbox. No binary acceptance transfers
from local reproduction to Switch gameplay.
