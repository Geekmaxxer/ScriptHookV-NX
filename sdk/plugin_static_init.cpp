#include "extensions.h"
#include "plugin_memory.h"

namespace {
using Constructor = void (*)();
struct Destructor {
    void (*function)(void*);
    void* object;
};
struct Block {
    Block* previous;
    size_t size;
    Destructor entries[32];
};
enum class State { Cold, Initializing, Resident, Discarded };
State state;
Block first;
Block* tail;
bool registration_failed;
}

extern "C" {
extern Constructor __shvnx_init_start[], __shvnx_init_end[];
void* __dso_handle = &__dso_handle;

int __cxa_atexit(void (*function)(void*), void* object, void* module) {
    if (module != __dso_handle || !function) {
        if (state == State::Initializing) registration_failed = true;
        return -1;
    }
    // A published module stays mapped until the process exits.
    if (state == State::Resident) return 0;
    if (state != State::Initializing) return -1;
    if (tail->size == 32) {
        auto* block = static_cast<Block*>(scriptAllocate(sizeof(Block), alignof(Block), 0));
        if (!block) {
            registration_failed = true;
            return -1;
        }
        block->previous = tail;
        block->size = 0;
        tail = block;
    }
    tail->entries[tail->size++] = {function, object};
    return 0;
}

bool shvInitializeStatics() {
    if (state == State::Resident) return true;
    if (state != State::Cold || !(getScriptHookCapabilities() & SHV_NX_CAP_STATIC_INITIALIZATION)) return false;
    state = State::Initializing;
    tail = &first;
    const auto end = reinterpret_cast<uintptr_t>(__shvnx_init_end);
    for (auto entry = reinterpret_cast<uintptr_t>(__shvnx_init_start); entry < end; entry += sizeof(Constructor)) {
        (*reinterpret_cast<const Constructor*>(entry))();
        if (registration_failed) return false;
    }
    return true;
}

SHV_NX_API void shvPluginFinishStaticInitialization(void* committed) {
    if (state != State::Initializing) return;
    state = committed ? State::Resident : State::Discarded;
    while (tail) {
        Block* block = tail;
        tail = block->previous;
        if (!committed) {
            while (block->size) {
                const auto entry = block->entries[--block->size];
                entry.function(entry.object);
            }
        }
        if (block != &first) (void)scriptFree(block);
    }
}

SHV_NX_API bool shvPluginStaticInitializationSucceeded() { return !registration_failed; }
}
