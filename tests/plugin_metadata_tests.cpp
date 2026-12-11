#include "../runtime/plugins/plugin_metadata.hpp"
#include "extensions.h"
#include "plugin.h"
#include "plugin_catalog.h"
#include <cassert>

namespace {
alignas(4096) unsigned char test_page[4096];
size_t budget, committed, mapped;
enum class Mode { Fail, InvalidMapping, Success };
Mode mode;
}

namespace ScriptHook {
bool PluginLoader::ReserveExtraMemory(size_t bytes) {
    if (bytes > budget - committed) return false;
    committed += bytes;
    return true;
}
void PluginLoader::ReleaseExtraMemory(size_t bytes) { committed -= bytes; }
size_t RuntimeConfig::MetadataBytes() { return mapped; }
void* RuntimeConfig::AllocateMetadata(size_t bytes) {
    assert(bytes <= sizeof(test_page));
    if (mode == Mode::Fail) return nullptr;
    mapped += sizeof(test_page);
    return mode == Mode::Success ? test_page : nullptr;
}
}

int main() {
    using namespace ScriptHook;
    SlotStore<int, 1, 2> slots{};
    size_t charged = 0;
    slots[0] = 7;
    assert(PluginMetadata::Ensure(slots, 0, charged));
    assert(!PluginMetadata::Ensure(slots, 1, charged));
    assert(!committed && !mapped && !charged);

    budget = 8192;
    assert(!PluginMetadata::Ensure(slots, 1, charged));
    assert(!committed && !mapped && !charged);
    mode = Mode::InvalidMapping;
    assert(!PluginMetadata::Ensure(slots, 1, charged));
    assert(committed == 4096 && charged == mapped && mapped == 4096);
    assert(slots.Capacity() == 1 && slots[0] == 7);

    mode = Mode::Success;
    assert(PluginMetadata::Ensure(slots, 1, charged));
    slots[1] = 11;
    assert(PluginMetadata::Ensure(slots, 2, charged));
    assert(!PluginMetadata::Ensure(slots, 3, charged));
    assert(slots[0] == 7 && slots[1] == 11 && slots[2] == 0);
    assert(committed == 8192 && charged == mapped && mapped == 8192);

    // A model-only runtime may bind the previous 144-byte extension table.
    static_assert(offsetof(ShvNxExtensions, create_object) == 144);
    ShvNxApi api{};
    api.size = sizeof(api);
    api.abi = api.caller_abi = api.runtime_abi = 1;
    assert(shvBindApi(&api));
    ShvNxExtensions ext{};
    ext.abi = 1;
    ext.size = offsetof(ShvNxExtensions, create_object);
    ext.capabilities = SHV_NX_CAP_LOCAL_OBJECTS | SHV_NX_CAP_MODEL_LEASES;
    ext.register_script = ext.unregister_script = [](void*, ScriptFunction) { return false; };
    ext.enumerate = [](void*, uint32_t, int32_t*, uint32_t) { return 0; };
    ext.global = [](void*, uint32_t) -> uint64_t* { return nullptr; };
    ext.entity = [](void*, int32_t) { return uintptr_t{}; };
    ext.callback = [](void*, uint32_t, uintptr_t, uint32_t, uint32_t, bool) { return false; };
    ext.create_texture = [](void*, const char*) { return 0; };
    ext.draw_texture = [](void*, const ShvNxTextureDraw*) { return false; };
    ext.request_model = [](void*, Hash, ShvNxModelLease*) { return false; };
    ext.release_model = [](void*, ShvNxModelLease) { return true; };
    ext.model_status = [](void*, ShvNxModelLease) { return ShvNxModel_Ready; };
    ext.create_object = [](void*, ShvNxModelLease, Vector3) { return ShvNxLocalObject{9}; };
    ext.object_handle = [](void*, ShvNxLocalObject) { return Object{10}; };
    ext.delete_object = [](void*, ShvNxLocalObject) { return true; };
    assert(shvPluginBindExtensions(&ext));
    assert(getScriptHookCapabilities() == SHV_NX_CAP_MODEL_LEASES);
    assert(scriptModelStatus(1) == ShvNxModel_Ready);
    assert(!scriptCreateLocalObject(1, {}) && !scriptLocalObjectHandle(9) && !scriptDeleteLocalObject(9));
    ext.size = offsetof(ShvNxExtensions, texture_info);
    assert(getScriptHookCapabilities() == ext.capabilities);
    assert(scriptCreateLocalObject(1, {}) == 9 && scriptLocalObjectHandle(9) == 10 && scriptDeleteLocalObject(9));
    ext.delete_object = nullptr;
    assert(getScriptHookCapabilities() == SHV_NX_CAP_MODEL_LEASES);
    assert(!scriptCreateLocalObject(1, {}));

    ShvNxTextureInfo info{11, 12, 13, 14};
    ext.capabilities |= SHV_NX_CAP_TEXTURE_INFO;
    ext.texture_info = [](void*, int, ShvNxTextureInfo*, uint32_t) { return true; };
    assert(!scriptGetTextureInfo(1, &info, sizeof(info)) && info.width == 11);
    assert(!(getScriptHookCapabilities() & SHV_NX_CAP_TEXTURE_INFO));
    ext.size = sizeof(ext);
    assert(scriptGetTextureInfo(1, &info, sizeof(info)));
    ext.texture_info = nullptr;
    assert(!(getScriptHookCapabilities() & SHV_NX_CAP_TEXTURE_INFO));

    ShvNxCatalog catalog{};
    catalog.abi = SHV_NX_CATALOG_ABI_VERSION;
    catalog.size = offsetof(ShvNxCatalog, asset_size);
    catalog.list = catalog.asset_list = [](void*, const char*, uint32_t, ShvNxDirectoryEntry*,
                                         uint32_t, ShvNxDirectoryPage*) { return ShvNxFile_Ok; };
    catalog.asset_size = [](void*, const char*, uint64_t* size) { *size = 42; return ShvNxFile_Ok; };
    catalog.asset_read = [](void*, const char*, uint64_t, void*, size_t, size_t*) { return ShvNxFile_Ok; };
    assert(shvPluginBindCatalog(&catalog) && scriptCatalogAvailable() && !scriptAssetsAvailable());
    uint64_t size = 13;
    assert(scriptAssetSize("sample", &size) == ShvNxFile_Unavailable && size == 13);
    assert(scriptAssetReadAt("sample", 0, nullptr, 0, nullptr) == ShvNxFile_Unavailable);
    assert(scriptAssetList("", 0, nullptr, 0, nullptr) == ShvNxFile_Unavailable);
    catalog.size = sizeof(catalog);
    assert(scriptAssetsAvailable() && scriptAssetSize("sample", &size) == ShvNxFile_Ok && size == 42);
    catalog.asset_read = nullptr;
    assert(!scriptAssetsAvailable() && scriptCatalogAvailable());
}
