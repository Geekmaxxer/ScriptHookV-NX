#pragma once
#include "main.h"

#define SHV_NX_EXTENSIONS_ABI_VERSION 1u
#define SHV_NX_CAP_MULTIPLE_SCRIPTS (UINT64_C(1) << 0)
#define SHV_NX_CAP_ENTITY_ENUMERATION (UINT64_C(1) << 1)
#define SHV_NX_CAP_SCRIPT_GLOBALS (UINT64_C(1) << 2)
#define SHV_NX_CAP_ENTITY_POINTERS (UINT64_C(1) << 3)
#define SHV_NX_CAP_CONTROL_CALLBACKS (UINT64_C(1) << 4)
#define SHV_NX_CAP_RENDER_CALLBACKS (UINT64_C(1) << 5)
#define SHV_NX_CAP_KEYBOARD_CALLBACKS (UINT64_C(1) << 6)
#define SHV_NX_CAP_CUSTOM_TEXTURES (UINT64_C(1) << 7)
#define SHV_NX_CAP_PLUGIN_MEMORY (UINT64_C(1) << 8)
#define SHV_NX_CAP_TARGET_IDENTITY (UINT64_C(1) << 9)
#define SHV_NX_CAP_RUNTIME_DIAGNOSTICS (UINT64_C(1) << 10)
#define SHV_NX_CAP_STATIC_INITIALIZATION (UINT64_C(1) << 11)
#define SHV_NX_CAP_KEYBOARD_POLLING (UINT64_C(1) << 12)
#define SHV_NX_CAP_MODEL_LEASES (UINT64_C(1) << 13)
#define SHV_NX_CAP_LOCAL_OBJECTS (UINT64_C(1) << 14)
#define SHV_NX_CAP_TEXTURE_INFO (UINT64_C(1) << 15)
#define SHV_NX_TARGET_INFO_ABI_VERSION 1u
#ifdef __cplusplus
extern "C" {
#endif

typedef enum ShvNxInputKind { ShvNxInput_Pressed=1,ShvNxInput_Released=2,ShvNxInput_Repeat=3,ShvNxInput_Analog=4 } ShvNxInputKind;
typedef struct ShvNxInputEvent { uint32_t size,frame,group,control,kind;float value; } ShvNxInputEvent;
typedef struct ShvNxRenderFrame { uint32_t size,frame,width,height;uint64_t ticks; } ShvNxRenderFrame;
typedef void (*ControlHandler)(const ShvNxInputEvent*);
typedef void (*RenderCallback)(const ShvNxRenderFrame*);
typedef void (*PresentCallback)(void*);
typedef void (*KeyboardHandler)(DWORD,WORD,BYTE,BOOL,BOOL,BOOL,BOOL);
typedef enum ShvNxKeyFlags {
    ShvNxKey_Down = 1u,
    ShvNxKey_Pressed = 2u,
    ShvNxKey_Released = 4u
} ShvNxKeyFlags;
typedef uint64_t ShvNxModelLease;
typedef uint64_t ShvNxLocalObject;
typedef enum ShvNxModelState {
    ShvNxModel_Unavailable = 0,
    ShvNxModel_Loading = 1,
    ShvNxModel_Ready = 2
} ShvNxModelState;
typedef struct ShvNxTextureInfo {
    uint32_t width, height;
    uint64_t encoded_bytes, charged_bytes;
} ShvNxTextureInfo;
typedef struct ShvNxTextureDraw {
    int32_t id,index,level,time;
    float sizeX,sizeY,centerX,centerY,posX,posY,rotation,heightScale,r,g,b,a;
} ShvNxTextureDraw;

// Identity of the audited profile selected by the runtime's fingerprint checks.
// main_build_id is the full lowercase hex encoding of the NSO's 32-byte ID.
typedef struct ShvNxTargetInfo {
    uint32_t size, abi;
    uint64_t title_id;
    char main_build_id[65];
    uint8_t reserved[7];
} ShvNxTargetInfo;

// Optional, independently versioned extension table. The original plugin/API
// descriptors remain byte-for-byte ABI 1; old NROs do not import this table.
typedef struct ShvNxExtensions {
    uint32_t size, abi;
    uint64_t capabilities;
    bool (*register_script)(void*, ScriptFunction);
    bool (*unregister_script)(void*, ScriptFunction);
    int (*enumerate)(void*,uint32_t,int32_t*,uint32_t);
    uint64_t* (*global)(void*,uint32_t);
    uintptr_t (*entity)(void*,int32_t);
    bool (*callback)(void*,uint32_t,uintptr_t,uint32_t,uint32_t,bool);
    int (*create_texture)(void*,const char*);
    bool (*draw_texture)(void*,const ShvNxTextureDraw*);
    // Optional fields. Consumers must check the covered size and feature flag.
    bool (*target_info)(void*,ShvNxTargetInfo*,uint32_t);
    uint32_t (*hook_version)(void);
    ScriptRuntimeStatus (*runtime_status)(void);
    bool (*runtime_info)(void*,ScriptRuntimeInfo*,uint32_t);
    bool (*key_state)(void*,uint32_t,uint32_t*);
    bool (*request_model)(void*,Hash,ShvNxModelLease*);
    ShvNxModelState (*model_status)(void*,ShvNxModelLease);
    bool (*release_model)(void*,ShvNxModelLease);
    ShvNxLocalObject (*create_object)(void*,ShvNxModelLease,Vector3);
    Object (*object_handle)(void*,ShvNxLocalObject);
    bool (*delete_object)(void*,ShvNxLocalObject);
    bool (*texture_info)(void*, int, ShvNxTextureInfo*, uint32_t);
} ShvNxExtensions;

SHV_NX_API bool shvPluginBindExtensions(const ShvNxExtensions* extensions);
SHV_NX_API bool scriptRegisterAdditionalThread(ScriptFunction function);
SHV_NX_API void scriptUnregisterAll(void);
SHV_NX_API bool scriptUnregisterChecked(ScriptFunction function);
SHV_NX_API uint64_t getScriptHookCapabilities(void);
// Returns false without changing out if the service or output is invalid.
SHV_NX_API bool scriptGetTargetInfo(ShvNxTargetInfo* out, uint32_t bytes);
SHV_NX_API int worldGetAllPeds(int* array,int capacity);
SHV_NX_API int worldGetAllVehicles(int* array,int capacity);
SHV_NX_API int worldGetAllObjects(int* array,int capacity);
SHV_NX_API int worldGetAllPickups(int* array,int capacity);
SHV_NX_API uint64_t* getGlobalPtr(int index);
SHV_NX_API BYTE* getScriptHandleBaseAddress(int handle);
SHV_NX_API bool controlHandlerRegister(ControlHandler handler,uint32_t group,uint32_t control);
SHV_NX_API bool controlHandlerUnregister(ControlHandler handler,uint32_t group,uint32_t control);
SHV_NX_API bool renderCallbackRegister(RenderCallback handler);
SHV_NX_API bool renderCallbackUnregister(RenderCallback handler);
// NX frame callback: argument is ShvNxRenderFrame*, never an IDXGISwapChain*.
SHV_NX_API void presentCallbackRegister(PresentCallback handler);
SHV_NX_API bool presentCallbackRegisterChecked(PresentCallback handler);
SHV_NX_API void presentCallbackUnregister(PresentCallback handler);
// USB keyboard, US virtual-key translation; scanCode is a USB HID usage.
SHV_NX_API void keyboardHandlerRegister(KeyboardHandler handler);
SHV_NX_API bool keyboardHandlerRegisterChecked(KeyboardHandler handler);
SHV_NX_API void keyboardHandlerUnregister(KeyboardHandler handler);
// Flags are shared by all queries in a frame. Failure leaves flags untouched.
SHV_NX_API bool scriptGetKeyState(uint32_t virtual_key,uint32_t* flags);
SHV_NX_API bool scriptRequestModel(Hash model,ShvNxModelLease* lease);
SHV_NX_API ShvNxModelState scriptModelStatus(ShvNxModelLease lease);
SHV_NX_API bool scriptReleaseModel(ShvNxModelLease lease);
// Only objects created with a ready lease are managed. Zero means unavailable.
SHV_NX_API ShvNxLocalObject scriptCreateLocalObject(ShvNxModelLease lease, Vector3 position);
SHV_NX_API Object scriptLocalObjectHandle(ShvNxLocalObject object);
SHV_NX_API bool scriptDeleteLocalObject(ShvNxLocalObject object);
// PNG paths are relative to assets/<plugin-id>/. IDs are per-owner.
SHV_NX_API bool scriptGetTextureInfo(int id, ShvNxTextureInfo* info, uint32_t bytes);
SHV_NX_API int createTexture(const char* filename);
SHV_NX_API bool drawTextureChecked(const ShvNxTextureDraw* draw);
SHV_NX_API void drawTexture(int id,int index,int level,int time,
    float sizeX,float sizeY,float centerX,float centerY,float posX,float posY,
    float rotation,float screenHeightScaleFactor,float r,float g,float b,float a);

#ifdef __cplusplus
}
// PC HMODULE values have no meaning on Switch. Registration always belongs to
// the current NRO, never to the value supplied in this compatibility argument.
inline void scriptRegister(void*, ScriptFunction function) { scriptRegister(function); }
inline void scriptUnregister(void*) { scriptUnregisterAll(); }
inline bool scriptRegisterAdditionalThread(void*, ScriptFunction function) {
    return scriptRegisterAdditionalThread(function);
}
#endif
