#pragma once
#include "extensions.h"

namespace ScriptHook {
class PluginObjects {
public:
    static bool Supported();
    static ShvNxLocalObject Create(void* owner, ShvNxModelLease lease, Vector3 position);
    static Object Handle(void* owner, ShvNxLocalObject id);
    static bool Delete(void* owner, ShvNxLocalObject id);
    static bool Drain(void* owner);
    static size_t Count(void* owner = nullptr);
    static size_t MetadataBytes();
};
}
