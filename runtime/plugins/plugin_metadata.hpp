#pragma once
#include "plugin_loader.hpp"
#include "../core/slot_store.hpp"

namespace ScriptHook::PluginMetadata {
// Pages remain mapped until game exit. Roll back the reservation only if
// allocation failed before the OS returned a mapping, even on validation errors.
template<class Allocate>
bool Admit(size_t bytes, size_t& retained, Allocate allocate) {
    if (!bytes || bytes > SIZE_MAX - 4095) return false;
    const size_t charge = (bytes + 4095) & ~size_t(4095);
    if (!PluginLoader::ReserveExtraMemory(charge)) return false;
    const auto before = RuntimeConfig::MetadataBytes();
    const bool ready = allocate();
    if (RuntimeConfig::MetadataBytes() == before) PluginLoader::ReleaseExtraMemory(charge);
    else retained += charge;
    return ready;
}

template<class Store>
bool Ensure(Store& store, size_t index, size_t& retained) {
    if (index < store.Capacity()) return true;
    return Admit(sizeof(typename Store::Page), retained, [&] { return store.Ensure(index); });
}
}
