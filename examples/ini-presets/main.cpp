#include "script.h"
#include "shv/ini_file.h"
#include "shv/managed.h"
#include "shv/stdio.h"
#include "shv/text.h"

namespace {
uint32_t run, failed, completed, parsed, edited, repeated_verified, multiline_verified,
    serialized, reloaded, bytes_verified, entries;
bool cleanup_complete;
constexpr size_t PayloadBytes = 8192, Chunk = 512;
struct State {
    ScriptHook::Ini::FileLoadTask load;
    ScriptHook::Ini::Document document;
    ScriptHook::Containers::String fixture, output;
    char payload[PayloadBytes + 1]{};
};
void Report() {
    ShvNxMemoryStats stats{};
    const bool available = scriptGetMemoryStats(&stats);
    ScriptHook::Util::TextBuffer<640> text;
    text.Add("run=").UInt(run).Add("\nfailed=").UInt(failed).Add("\ncompleted=").UInt(completed)
        .Add("\nparsed=").UInt(parsed).Add("\nedited=").UInt(edited)
        .Add("\nrepeated_verified=").UInt(repeated_verified).Add("\nmultiline_verified=").UInt(multiline_verified)
        .Add("\nserialized=").UInt(serialized).Add("\nreloaded=").UInt(reloaded)
        .Add("\nbytes_verified=").UInt(bytes_verified).Add("\nentries=").UInt(entries)
        .Add("\nowner_cleanup_complete=").UInt(cleanup_complete)
        .Add("\nowned_allocations=").UInt(available ? uint32_t(stats.allocations) : UINT32_MAX)
        .Add("\nregistered_resources=").UInt(scriptResourceCount()).Add("\n");
    if (text.Complete()) (void)scriptSaveFile("result.txt", text.CStr(), text.Size());
}
void Audit(void*) {
    ShvNxMemoryStats stats{};
    cleanup_complete = scriptGetMemoryStats(&stats) && !stats.allocations &&
        !scriptResourceCount() && scriptTrimMemory();
    if (!cleanup_complete) ++failed;
    Report();
}
bool Initialize() {
    return scriptMemoryAvailable() && scriptResourcesAvailable() && scriptFilesAvailable() && scriptFileResizeAvailable();
}
bool Write(const char* path, const ScriptHook::Containers::String& text, const char* mode) {
    FILE* file = fopen(path, mode);
    if (!file) return false;
    for (size_t at = 0; at < text.Size();) {
        const size_t count = text.Size() - at < Chunk ? text.Size() - at : Chunk;
        if (fwrite(text.CStr() + at, 1, count, file) != count) return false;
        at += count; WAIT(0);
    }
    return fflush(file) == 0 && fclose(file) == 0;
}
bool Verify(const char* path, const ScriptHook::Containers::String& text) {
    uint64_t size = 0;
    if (scriptFileSize(path, &size) != ShvNxFile_Ok || size != text.Size()) return false;
    FILE* file = fopen(path, "rb");
    if (!file) return false;
    char buffer[Chunk];
    for (size_t at = 0; at < text.Size();) {
        const size_t count = text.Size() - at < Chunk ? text.Size() - at : Chunk;
        if (fread(buffer, 1, count, file) != count || memcmp(buffer, text.CStr() + at, count)) return false;
        at += count; WAIT(0);
    }
    return fclose(file) == 0;
}
bool Load(State& state, const char* path) {
    if (!state.load.Begin(path, {}, Chunk)) return false;
    for (;;) {
        const auto result = state.load.Step();
        if (result == ScriptHook::Ini::LoadState::Complete) return true;
        if (result == ScriptHook::Ini::LoadState::Failed) return false;
        WAIT(0);
    }
}
bool Workflow(State& state) {
    for (size_t i = 0; i < PayloadBytes; ++i) state.payload[i] = char('a' + i % 26);
    if (!state.fixture.TryReserve(16384) ||
        !state.fixture.TryAppend(u8"[Settings]\nVersion=2699\nEnabled=true\nRatio=1.25\nLabel=\u65e5\u672c\u8a9e \u4e2d\u6587\nPayload=") ||
        !state.fixture.TryAppend(state.payload, PayloadBytes) ||
        !state.fixture.TryAppend("\n[Repeated]\nitem=first\nitem=second\nmessage=initial\n[Values]\n")) return false;
    for (uint32_t i = 0; i < 256; ++i) {
        char line[48]; const int n = snprintf(line, sizeof(line), "k%u=%u\n", i, i * 7);
        if (n < 0 || size_t(n) >= sizeof(line) || !state.fixture.TryAppend(line, size_t(n))) return false;
        if (!(i % 32)) WAIT(0);
    }
    uint64_t size = 0;
    const auto found = scriptFileSize("input.ini", &size);
    if (found == ShvNxFile_NotFound) {
        if (!Write("input.ini", state.fixture, "wx")) return false;
    } else if (found != ShvNxFile_Ok) return false;
    if (!Verify("input.ini", state.fixture) || !Load(state, "input.ini") ||
        !state.document.CopyFrom(state.load.Current())) return false;
    int64_t version = 0; double ratio = 0; bool enabled = false;
    if (!state.document.TryInt("settings", "version", version) || version != 2699 ||
        !state.document.TryReal("Settings", "Ratio", ratio) || ratio != 1.25 ||
        !state.document.TryBool("Settings", "Enabled", enabled) || !enabled ||
        strcmp(state.document.Get("Settings", "Payload", ""), state.payload) ||
        state.document.EntryCount() != 264) return false;
    parsed = 1;
    if (!state.document.SetInt("Settings", "Version", 2700) ||
        !state.document.SetReal("Settings", "Ratio", 2.5) ||
        !state.document.SetBool("Settings", "Enabled", false) ||
        !state.document.Append("Repeated", "item", "third") ||
        state.document.Remove("Values", "k17") != 1) return false;
    edited = 1;
    if (state.document.ValueCount("Repeated", "item") != 3 ||
        strcmp(state.document.ValueAt("Repeated", "item", 0), "third") ||
        strcmp(state.document.ValueAt("Repeated", "item", 2), "first")) return false;
    repeated_verified = 1;
    const char* multiline = " line one \nline two\nSHVNX_VALUE_0\n";
    if (!state.document.Set("Repeated", "message", multiline) ||
        !state.document.Serialize(state.output, 65536)) return false;
    serialized = 1;
    if (!Write("edited.ini", state.output, "wb") || !Verify("edited.ini", state.output)) return false;
    bytes_verified = 1;
    if (!Load(state, "edited.ini")) return false;
    const auto& current = state.load.Current();
    if (!current.TryInt("Settings", "Version", version) || version != 2700 ||
        !current.TryReal("Settings", "Ratio", ratio) || ratio != 2.5 ||
        !current.TryBool("Settings", "Enabled", enabled) || enabled ||
        current.Get("Values", "k17") || current.ValueCount("Repeated", "item") != 3 ||
        strcmp(current.Get("Repeated", "message", ""), multiline) || current.EntryCount() != 264) return false;
    multiline_verified = reloaded = 1; entries = uint32_t(current.EntryCount());
    return true;
}
void Main() {
    ++run; failed = completed = parsed = edited = repeated_verified = multiline_verified =
        serialized = reloaded = bytes_verified = entries = 0; cleanup_complete = false;
    if (!scriptResourceRegister(Audit, nullptr)) { ++failed; Report(); return; }
    auto state = ScriptHook::Memory::Managed<State>::TryMake();
    if (!state || !Workflow(*state.Get())) { ++failed; return; }
    completed = 1;
}
}
SHV_NX_PLUGIN_WITH_INIT("ini-presets-example", Main, Initialize)
