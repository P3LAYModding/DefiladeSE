/*
 * DefiladeSE Native Early-Boot Plugin ABI (v1)
 *
 * Allows standalone DefiladeSE mods to ship an early-boot native DLL under:
 *   mods/<your_mod>/native/<your_plugin>.dll
 *
 * DefiladeSE loads these plugins during GDEXTENSION_INITIALIZATION_SCENE
 * (~0.2s after launch — BEFORE Godot's synchronous Main.tscn / preload load),
 * while respecting DefiladeSE's F9 Mod Manager disabled_mods list and
 * flagging headless / Early Access solosplit child battle processes.
 */

#ifndef DEFILADESE_PLUGIN_H
#define DEFILADESE_PLUGIN_H

#include <stdint.h>
#include <wchar.h>

#define DEFILADESE_NATIVE_API_VERSION 1U

typedef void (*DefiladeSELogFn)(const char *tag, const char *msg);

typedef struct DefiladeSEPluginHost {
    uint32_t api_version;            /* DEFILADESE_NATIVE_API_VERSION (1) */
    uint32_t struct_size;            /* sizeof(DefiladeSEPluginHost) */
    const wchar_t *exe_dir;          /* Directory containing Defilade.exe (UTF-16) */
    const wchar_t *dll_dir;          /* Directory containing DefiladeSE DLL (UTF-16) */
    const wchar_t *appdata_dir;      /* %APPDATA% path (UTF-16, may be empty) */
    const wchar_t *mod_dir;          /* This mod's root directory (UTF-16) */
    void *godot_get_proc_address;    /* GDExtensionInterfaceGetProcAddress */
    void *godot_library;             /* GDExtensionClassLibraryPtr */
    DefiladeSELogFn log_msg;         /* Writes timestamped entry to defiladese_native.log */
    int is_headless;                 /* 1 if --headless / solosplit child battle process */
    uint64_t boot_qpc_start;         /* QueryPerformanceCounter at sentry_gdextension_init */
    uint64_t boot_qpc_freq;          /* QueryPerformanceFrequency */
} DefiladeSEPluginHost;

typedef struct DefiladeSEPluginCallbacks {
    void (*on_scene_init)(void);     /* Called immediately at GDEXTENSION_INITIALIZATION_SCENE */
    void (*on_startup)(void);        /* Called at MainLoop startup_func (after engine scene load) */
    void (*on_first_frame)(void);    /* Called on Frame 1 right after /root/DefiladeSE mounts */
    void (*on_shutdown)(void);       /* Called at MainLoop shutdown_func */
} DefiladeSEPluginCallbacks;

/*
 * Required DLL export in mods\<mod>\native\*.dll:
 *   __declspec(dllexport) int defiladese_native_init(
 *       const DefiladeSEPluginHost *host,
 *       DefiladeSEPluginCallbacks *out_callbacks
 *   );
 * Return 1 to stay loaded and receive lifecycle callbacks, or 0 to unload cleanly.
 */
typedef int (*fn_defiladese_native_init)(
    const DefiladeSEPluginHost *host,
    DefiladeSEPluginCallbacks *out_callbacks
);

#endif /* DEFILADESE_PLUGIN_H */
