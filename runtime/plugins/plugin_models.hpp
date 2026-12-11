#pragma once
#include "extensions.h"

namespace ScriptHook {
class PluginModels {
public:
    static bool Supported();
    static bool Request(void* owner,Hash model,ShvNxModelLease& result);
    static ShvNxModelState Status(void* owner,ShvNxModelLease lease);
    static bool Release(void* owner,ShvNxModelLease lease);
    static bool Drain(void* owner);
    static size_t Count(void* owner=nullptr);
};
}
