# Mutable INI documents

`shv/ini_document.h` supplies an owner-backed INI document for substantial source
ports. `shv/ini_file.h` adds chunked file loading. The existing allocation-free
`Util::Ini<>` reader remains available for small startup settings. These headers
require the C/C++ profiles; real-number access additionally requires the numeric
profile. No new runtime table or target binding is introduced.

```cpp
ScriptHook::Ini::Document settings;
if (!settings.Parse(bytes, length)) return;
if (!settings.SetBool("Display", "Enabled", true)) return;
if (!settings.SetInt("Display", "IntervalMs", 1000)) return;
ScriptHook::Containers::String output;
if (!settings.Serialize(output, 65536)) return;
// Publish output deliberately using the application's validated file workflow.
```

## Data and editing contract

- UTF-8 input may have a BOM and LF/CRLF line endings. Invalid scalars, embedded
  NUL and unsupported control characters are refused.
- Identifiers compare ASCII case-insensitively; non-ASCII bytes compare exactly.
  Names reject brackets, equals, tabs and edge whitespace. Empty section names
  represent global keys. Empty key names and keys starting with `;`/`#` are invalid.
- Whole-line `;`/`#` comments are ignored. Value quotes and inline comment
  characters are literal bytes. Unquoted input values have horizontal edge
  whitespace trimmed.
- A value starting `<<<TAG` begins a multiline block terminated by an exact
  matching line. The opening tag must be a nonempty valid key name. Content
  normalizes CRLF to LF and retains internal/edge whitespace and empty lines.
- Repeated keys are retained. `Get` returns the newest value; `ValueCount` and
  `ValueAt` enumerate occurrences newest first. `Set` replaces only the newest;
  `Append` creates another occurrence. `Remove` removes all matching occurrences.
- `AddSection` retains empty sections. `RemoveSection` removes its entries too.
  `SectionAt` and `EntryAt` expose active records; out-of-range reads return
  null/false, and failed EntryAt leaves its output unchanged. Reused storage means
  entry/section enumeration is not an insertion-order or sorting contract.

Successful parse/copy replaces the previous document. Failures retain its complete
logical values; candidate allocations are released. Set/Append allocate candidate
strings and reserve metadata before publishing changes. A failed mutation can
retain grown container capacity, but cannot publish a partially inserted record
or empty new section. Character borrows are invalid after replacement/removal,
successful parse/copy, reset or owner cancellation. Do not retain pointers to
container internals or mutate documents from another thread.

`TryInt`, `TryBool` and `TryReal` leave outputs unchanged on refusal. Integer
conversion accepts whole signed decimal tokens within int64 bounds; Boolean
tokens are true/false, yes/no, on/off and 1/0. Numeric real conversion uses the
[strict decimal contract](NUMERIC-PARSING.md), including its own token-length
and finite-value policy. Setters provide signed integers, Booleans and finite
double values. No locale or Windows profile API is emulated.

## Bounds and serialization

`Limits` controls input bytes, retained logical text bytes, active entries and
active sections. Defaults are 1 MiB, 4 MiB, 16,384 and 4,096 respectively; callers
can choose other size_t values. Text accounting includes section names, keys,
values and terminators. Container capacity, indexes, transfer/serialized buffers
and simultaneous old/new candidates use additional memory under the existing
plugin heap budget. These data limits are not peak-memory measurements.

`Serialize` creates complete UTF-8/LF output before replacing the supplied String.
It measures output before allocating its final buffer, preserves repeated-value
precedence and empty/global sections, and chooses a nonconflicting multiline tag
for values needing edge whitespace/newlines or a literal `<<<` prefix. Comments,
original spelling of duplicate section headers, whitespace layout and key order
are not preserved. Output order follows the internal index, not alphabetical
sorting. This is an authored data format adapter, not a SimpleIni ABI replacement
or a claim of complete compatibility with every INI dialect.

Parsing, copying and serialization are synchronous and never yield. Large
documents, allocation churn and fragmented arenas can stall the game thread;
local instruction allowances establish no frame-time/stack bound. Own document
graphs through Managed/SessionLocal across WAIT so whole-plugin Kill drains them.
There are no global constructors, automatic saves, exceptions or hosted STL APIs.

## Cooperative loading and deliberate saving

`Ini::FileLoadTask::Begin(path, limits, chunk)` reads one bounded chunk per Step,
then performs parsing in a separate Step. Current remains the last complete
document after input, parse, limit or cancellation failure. State, transferred
bytes, parse error and underlying transfer/file status are available separately.
No filesystem handle survives a call. Chunked transfer does not make parsing
incremental or preserve a same-size filesystem snapshot.

The [example](../../examples/ini-presets/README.md) writes only named private
fixtures through [C output streams](READ-STREAMS.md) and verifies complete bytes.
For player configuration, use exclusive prepared output and
[verified publication/recovery](FILE-TRANSFERS.md) rather than direct truncation.
See [verification](../verification/INI-DOCUMENTS1.md) for accepted local cases and
the combined pending hardware checklist.
