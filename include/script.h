#pragma once
#include "plugin.h"
#include "extensions.h"
#include "plugin_memory.h"
#include "plugin_files.h"
#include "plugin_catalog.h"
#include "plugin_file_mutations.h"
#include "plugin_resources.h"
#include "plugin_profile.h"
#include "natives.h"

// Familiar source syntax, using this Switch build's native declarations.
// This does not provide Windows DLL/ASI or PC native-hash compatibility.
using namespace ScriptHook::Natives;

// WAIT(0) resumes on the next game frame. Longer waits use milliseconds.
// Call only from ScriptMain (or its callees), never from plugin initialization.
inline void WAIT(uint32_t milliseconds) { scriptWait(milliseconds); }

// PC SDK compatibility helper. Suspends the entry for the longest supported
// wait. Use return for normal completion and destructor execution.
inline void TERMINATE() { WAIT(UINT32_MAX); }

namespace ScriptHook { namespace PluginDetail {
template <size_t N> constexpr bool ValidId(const char (&id)[N]) {
    if (N < 2 || N > 32 || id[N - 1]) return false;
    for (size_t i = 0; i + 1 < N; ++i) {
        const char c = id[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    }
    return true;
}
} }

// Use once per plugin, outside any namespace, after the entry function.
// The plugin ID also namespaces settings files; keep it stable between builds.
#define SHV_NX_PLUGIN(plugin_id, entry_function) \
    static_assert(::ScriptHook::PluginDetail::ValidId(plugin_id), \
                  "Plugin ID requires 1-31 ASCII letters, digits, underscores or hyphens"); \
    extern "C" SHV_NX_API const ShvNxPlugin* shvPluginQuery() { \
        static constexpr ShvNxPlugin descriptor = { \
            sizeof(ShvNxPlugin), SHV_NX_PLUGIN_ABI_VERSION, \
            SHV_NX_CALLER_ABI_VERSION, SHV_NX_RUNTIME_ABI_VERSION, \
            plugin_id, shvBindApi, entry_function }; \
        return &descriptor; \
    }

// Optional export understood by lifecycle-aware runtimes. ABI 1 descriptor and
// API sizes remain unchanged. Stop runs in game context without a fiber: no
// WAIT, loops waiting for assets, C++ unwinding or reliance on entry-stack locals.
#define SHV_NX_PLUGIN_WITH_STOP(plugin_id, entry_function, stop_function) \
    SHV_NX_PLUGIN(plugin_id, entry_function) \
    extern "C" SHV_NX_API void shvPluginStop() { stop_function(); }

// Initialize returns bool and must not yield. Register children/callbacks there;
// the loader commits them only after initialization succeeds.
#define SHV_NX_PLUGIN_WITH_INIT(plugin_id, entry_function, init_function) \
    static bool shvNxPluginInitialize(const ShvNxApi* api) { \
        return shvBindApi(api) && init_function(); \
    } \
    static_assert(::ScriptHook::PluginDetail::ValidId(plugin_id), "Invalid plugin ID"); \
    extern "C" SHV_NX_API const ShvNxPlugin* shvPluginQuery() { \
        static constexpr ShvNxPlugin descriptor = { sizeof(ShvNxPlugin), \
            SHV_NX_PLUGIN_ABI_VERSION, SHV_NX_CALLER_ABI_VERSION, \
            SHV_NX_RUNTIME_ABI_VERSION, plugin_id, shvNxPluginInitialize, entry_function }; \
        return &descriptor; \
    }
#define SHV_NX_PLUGIN_WITH_LIFECYCLE(plugin_id, entry_function, init_function, stop_function) \
    SHV_NX_PLUGIN_WITH_INIT(plugin_id, entry_function, init_function) \
    extern "C" SHV_NX_API void shvPluginStop() { stop_function(); }
