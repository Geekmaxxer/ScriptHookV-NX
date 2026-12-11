#pragma once
#include "extensions.h"
namespace ScriptHook {
class PluginTextures {
public:
    static int Create(void* owner, const char* path, const char* relative);
    static bool Info(void* owner, int id, ShvNxTextureInfo& info);
    static bool Draw(void* owner,const ShvNxTextureDraw* draw);
    static void Stop(void* owner);
    static bool Discard(void* owner);
    static bool Active(void* owner=nullptr);
    static size_t Bytes(void* owner);
    static size_t Count(void* owner=nullptr);
    static size_t MetadataBytes();
    static void Frame();
};
}
