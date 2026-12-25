/*
 * DefiladeSE — Defilade Script Extender (Native GDExtension Bootstrap v1.1.2)
 *
 * Uses Godot 4.x's official GDExtension C ABI to mount the GDScript
 * Script Extender runtime (mods/DefiladeSE/core/DefiladeSE.gd) onto
 * SceneTree.root while cleanly forwarding all Sentry GDExtension calls
 * to libsentry_orig.dll, and hosting SKSE-style Early Native Plugins
 * (mods/<mod>/native/plugin.dll) during GDEXTENSION_INITIALIZATION_SCENE.
 *
 * Win10/Win11 Universal Compatibility Design:
 * - ZERO C Runtime (CRT / UCRT / VCRUNTIME140 / api-ms-win-crt-*) dependencies:
 *   imports ONLY KERNEL32.dll so it loads on every 64-bit Windows installation
 *   without requiring VC++ Redistributables or updated UCRT packages.
 * - 100% UTF-16 Wide-Character Win32 APIs (*W) so Cyrillic, Turkish, Polish,
 *   CJK, accented, and long Steam/Windows paths work without silent failures.
 * - Automatic %APPDATA%\Godot\app_userdata\Defilade\defiladese_native.log
 *   fallback if the game directory is UAC/read-only protected.
 * - Baseline x86-64 ISA (-mcpu=x86_64, no AVX/AVX2 requirement).
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stddef.h>
#include "defiladese_plugin.h"

/* ---- Freestanding Memory & String Primitives (Zero CRT) ---- */

void *memset(void *dst, int val, size_t n) {
    volatile uint8_t *p = (volatile uint8_t *)dst;
    uint8_t b = (uint8_t)val;
    while (n--) {
        *p++ = b;
    }
    return dst;
}

void *memcpy(void *dst, const void *src, size_t n) {
    volatile uint8_t *d = (volatile uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    while (n--) {
        *d++ = *s++;
    }
    return dst;
}

static int se_strcmp(const char *a, const char *b) {
    while (*a && (*a == *b)) {
        a++;
        b++;
    }
    return (int)(unsigned char)(*a) - (int)(unsigned char)(*b);
}

static size_t se_strlen(const char *s) {
    size_t n = 0;
    while (s && s[n]) n++;
    return n;
}

static size_t se_wlen(const WCHAR *s) {
    size_t n = 0;
    while (s && s[n]) n++;
    return n;
}

static void se_wcopy(WCHAR *dst, size_t cap, const WCHAR *src) {
    if (!dst || cap == 0) return;
    size_t i = 0;
    if (src) {
        while (src[i] && i + 1 < cap) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = L'\0';
}

static void se_wappend(WCHAR *dst, size_t cap, const WCHAR *src) {
    if (!dst || !src || cap == 0) return;
    size_t len = se_wlen(dst);
    size_t i = 0;
    while (src[i] && len + i + 1 < cap) {
        dst[len + i] = src[i];
        i++;
    }
    dst[len + i] = L'\0';
}

static void se_wjoin(WCHAR *dst, size_t cap, const WCHAR *base, const WCHAR *rel) {
    se_wcopy(dst, cap, base);
    size_t len = se_wlen(dst);
    if (len > 0 && dst[len - 1] != L'\\' && dst[len - 1] != L'/') {
        se_wappend(dst, cap, L"\\");
    }
    se_wappend(dst, cap, rel);
}

static void se_wstrip_filename(WCHAR *path) {
    size_t len = se_wlen(path);
    while (len > 0) {
        len--;
        if (path[len] == L'\\' || path[len] == L'/') {
            path[len] = L'\0';
            return;
        }
    }
    path[0] = L'\0';
}

static int se_weq(const WCHAR *a, const WCHAR *b) {
    size_t i = 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i]) return 0;
        i++;
    }
    return a[i] == b[i];
}

static void se_append_cstr(char *dst, size_t cap, const char *src) {
    if (!dst || !src || cap == 0) return;
    size_t len = se_strlen(dst);
    size_t i = 0;
    while (src[i] && len + i + 1 < cap) {
        dst[len + i] = src[i];
        i++;
    }
    dst[len + i] = '\0';
}

static void se_append_u64(char *dst, size_t cap, uint64_t v) {
    char rev[32];
    int n = 0;
    if (v == 0) {
        rev[n++] = '0';
    } else {
        while (v > 0 && n < 31) {
            rev[n++] = (char)('0' + (v % 10));
            v /= 10;
        }
    }
    char tmp[32];
    for (int i = 0; i < n; i++) tmp[i] = rev[n - 1 - i];
    tmp[n] = '\0';
    se_append_cstr(dst, cap, tmp);
}

static void se_append_i64(char *dst, size_t cap, int64_t v) {
    if (v < 0) {
        se_append_cstr(dst, cap, "-");
        se_append_u64(dst, cap, (uint64_t)(-(v + 1)) + 1ULL);
    } else {
        se_append_u64(dst, cap, (uint64_t)v);
    }
}

static void se_append_pad_u(char *dst, size_t cap, uint32_t v, int width) {
    char tmp[16];
    for (int i = width - 1; i >= 0; i--) {
        tmp[i] = (char)('0' + (v % 10));
        v /= 10;
    }
    tmp[width] = '\0';
    se_append_cstr(dst, cap, tmp);
}

/* ---- Minimal Godot 4.x GDExtension C ABI Definitions ---- */

typedef uint8_t  GDExtensionBool;
typedef int64_t  GDExtensionInt;
typedef void    *GDExtensionVariantPtr;
typedef const void *GDExtensionConstVariantPtr;
typedef void    *GDExtensionUninitializedVariantPtr;
typedef void    *GDExtensionStringNamePtr;
typedef const void *GDExtensionConstStringNamePtr;
typedef void    *GDExtensionUninitializedStringNamePtr;
typedef void    *GDExtensionStringPtr;
typedef const void *GDExtensionConstStringPtr;
typedef void    *GDExtensionUninitializedStringPtr;
typedef void    *GDExtensionObjectPtr;
typedef const void *GDExtensionConstObjectPtr;
typedef void    *GDExtensionTypePtr;
typedef const void *GDExtensionConstTypePtr;
typedef void    *GDExtensionUninitializedTypePtr;
typedef void    *GDExtensionClassLibraryPtr;

typedef enum {
    GDEXTENSION_VARIANT_TYPE_NIL = 0,
    GDEXTENSION_VARIANT_TYPE_BOOL = 1,
    GDEXTENSION_VARIANT_TYPE_INT = 2,
    GDEXTENSION_VARIANT_TYPE_FLOAT = 3,
    GDEXTENSION_VARIANT_TYPE_STRING = 4,
    GDEXTENSION_VARIANT_TYPE_STRING_NAME = 21,
    GDEXTENSION_VARIANT_TYPE_OBJECT = 24,
} GDExtensionVariantType;

typedef enum {
    GDEXTENSION_CALL_OK = 0,
    GDEXTENSION_CALL_ERROR_INVALID_METHOD,
    GDEXTENSION_CALL_ERROR_INVALID_ARGUMENT,
    GDEXTENSION_CALL_ERROR_TOO_MANY_ARGUMENTS,
    GDEXTENSION_CALL_ERROR_TOO_FEW_ARGUMENTS,
    GDEXTENSION_CALL_ERROR_INSTANCE_IS_NULL,
    GDEXTENSION_CALL_ERROR_METHOD_NOT_CONST,
} GDExtensionCallErrorType;

typedef struct {
    GDExtensionCallErrorType error;
    int32_t argument;
    int32_t expected;
} GDExtensionCallError;

typedef enum {
    GDEXTENSION_INITIALIZATION_CORE = 0,
    GDEXTENSION_INITIALIZATION_SERVERS = 1,
    GDEXTENSION_INITIALIZATION_SCENE = 2,
    GDEXTENSION_INITIALIZATION_EDITOR = 3,
    GDEXTENSION_MAX_INITIALIZATION_LEVEL = 4,
} GDExtensionInitializationLevel;

typedef struct {
    GDExtensionInitializationLevel minimum_initialization_level;
    void *userdata;
    void (*initialize)(void *userdata, GDExtensionInitializationLevel p_level);
    void (*deinitialize)(void *userdata, GDExtensionInitializationLevel p_level);
} GDExtensionInitialization;

typedef void (*GDExtensionMainLoopStartupCallback)(void);
typedef void (*GDExtensionMainLoopShutdownCallback)(void);
typedef void (*GDExtensionMainLoopFrameCallback)(void);

typedef struct {
    GDExtensionMainLoopStartupCallback startup_func;
    GDExtensionMainLoopShutdownCallback shutdown_func;
    GDExtensionMainLoopFrameCallback frame_func;
} GDExtensionMainLoopCallbacks;

typedef void (*GDExtensionInterfaceFunctionPtr)(void);
typedef GDExtensionInterfaceFunctionPtr (*GDExtensionInterfaceGetProcAddress)(const char *p_function_name);
typedef GDExtensionBool (*GDExtensionInitFunc)(
    GDExtensionInterfaceGetProcAddress p_get_proc_address,
    GDExtensionClassLibraryPtr p_library,
    GDExtensionInitialization *r_initialization
);

typedef void (*GDExtensionVariantFromTypeConstructorFunc)(GDExtensionUninitializedVariantPtr, GDExtensionTypePtr);
typedef void (*GDExtensionTypeFromVariantConstructorFunc)(GDExtensionUninitializedTypePtr, GDExtensionVariantPtr);
typedef void (*GDExtensionPtrDestructor)(GDExtensionTypePtr p_base);

typedef GDExtensionObjectPtr (*fn_global_get_singleton)(GDExtensionConstStringNamePtr p_name);
typedef GDExtensionObjectPtr (*fn_classdb_construct_object2)(GDExtensionConstStringNamePtr p_classname);
typedef void (*fn_string_new_with_utf8_chars)(GDExtensionUninitializedStringPtr r_dest, const char *p_contents);
typedef void (*fn_string_name_new_with_utf8_chars)(GDExtensionUninitializedStringNamePtr r_dest, const char *p_contents);
typedef GDExtensionVariantFromTypeConstructorFunc (*fn_get_variant_from_type_constructor)(GDExtensionVariantType p_type);
typedef GDExtensionTypeFromVariantConstructorFunc (*fn_get_variant_to_type_constructor)(GDExtensionVariantType p_type);
typedef GDExtensionPtrDestructor (*fn_variant_get_ptr_destructor)(GDExtensionVariantType p_type);
typedef void (*fn_variant_destroy)(GDExtensionVariantPtr p_self);
typedef GDExtensionVariantType (*fn_variant_get_type)(GDExtensionConstVariantPtr p_self);
typedef void (*fn_variant_call)(
    GDExtensionVariantPtr p_self,
    GDExtensionConstStringNamePtr p_method,
    const GDExtensionConstVariantPtr *p_args,
    GDExtensionInt p_argument_count,
    GDExtensionUninitializedVariantPtr r_return,
    GDExtensionCallError *r_error
);
typedef void (*fn_register_main_loop_callbacks)(
    GDExtensionClassLibraryPtr p_library,
    const GDExtensionMainLoopCallbacks *p_callbacks
);

/* Generous aligned opaque buffers so Godot 4.x single or double precision builds never overflow */
typedef struct { _Alignas(16) uint8_t bytes[64]; } OpaqueVariant;
typedef struct { _Alignas(16) uint8_t bytes[32]; } OpaqueString;
typedef struct { _Alignas(16) uint8_t bytes[32]; } OpaqueStringName;

/* ---- Global State (.bss — keeps stack frames tiny & avoids __chkstk_ms) ---- */

#define SE_PATH_CAP 2048

static HMODULE g_self_module = NULL;
static HMODULE g_orig_sentry = NULL;
static GDExtensionInterfaceGetProcAddress g_real_get_proc = NULL;
static GDExtensionClassLibraryPtr g_library = NULL;

static GDExtensionInitialization g_orig_init = {0};
static int g_has_orig_init = 0;

static GDExtensionMainLoopCallbacks g_orig_loop_cbs = {0};
static int g_orig_registered_loop_cbs = 0;
static int g_se_registered_loop_cbs = 0;
static int g_se_bootstrapped = 0;
static int g_se_bootstrap_attempts = 0;
static int g_is_headless = 0;
static uint64_t g_boot_qpc_start = 0;
static uint64_t g_boot_qpc_freq = 0;
static int g_plugins_notified_first_frame = 0;

/* Early Native Plugins (mods\<mod>\native\*.dll) */
#define SE_MAX_NATIVE_PLUGINS 16
typedef struct SENativePluginSlot {
    int active;
    HMODULE module;
    WCHAR mod_dir[SE_PATH_CAP];
    char mod_name[128];
    DefiladeSEPluginHost host;
    DefiladeSEPluginCallbacks cbs;
} SENativePluginSlot;

static SENativePluginSlot g_native_plugins[SE_MAX_NATIVE_PLUGINS];
static int g_native_plugin_count = 0;
static int g_native_plugins_loaded = 0;
static WCHAR g_scan_root[SE_PATH_CAP];
static WCHAR g_scan_pat[SE_PATH_CAP];
static WCHAR g_scan_mod_dir[SE_PATH_CAP];
static WCHAR g_scan_native_dir[SE_PATH_CAP];
static WCHAR g_scan_dll_pat[SE_PATH_CAP];
static WCHAR g_scan_dll_path[SE_PATH_CAP];
static WCHAR g_scan_manifest_path[SE_PATH_CAP];
static char  g_disabled_slice[8192];
static int   g_disabled_loaded = 0;

/* Resolved Godot C API pointers */
static fn_global_get_singleton             api_global_get_singleton = NULL;
static fn_classdb_construct_object2        api_classdb_construct_object2 = NULL;
static fn_string_new_with_utf8_chars       api_string_new_utf8 = NULL;
static fn_string_name_new_with_utf8_chars  api_string_name_new_utf8 = NULL;
static fn_get_variant_from_type_constructor api_var_from_type = NULL;
static fn_get_variant_to_type_constructor   api_var_to_type = NULL;
static fn_variant_get_ptr_destructor       api_ptr_destructor = NULL;
static fn_variant_destroy                  api_variant_destroy = NULL;
static fn_variant_get_type                 api_variant_get_type = NULL;
static fn_variant_call                     api_variant_call = NULL;
static fn_register_main_loop_callbacks     api_register_main_loop_callbacks = NULL;

static GDExtensionVariantFromTypeConstructorFunc g_var_from_obj = NULL;
static GDExtensionVariantFromTypeConstructorFunc g_var_from_str = NULL;
static GDExtensionVariantFromTypeConstructorFunc g_var_from_bool = NULL;
static GDExtensionTypeFromVariantConstructorFunc g_obj_from_var = NULL;
static GDExtensionPtrDestructor g_destroy_string = NULL;
static GDExtensionPtrDestructor g_destroy_string_name = NULL;

/* Static UTF-16 path & UTF-8 log scratch buffers (main thread only) */
static int   g_paths_ready = 0;
static WCHAR g_dll_dir[SE_PATH_CAP];
static WCHAR g_exe_dir[SE_PATH_CAP];
static WCHAR g_appdata_dir[SE_PATH_CAP];
static WCHAR g_log_path[SE_PATH_CAP];
static WCHAR g_tmp_wpath[SE_PATH_CAP];
static char  g_utf8_path[SE_PATH_CAP * 2];
static char  g_log_line[SE_PATH_CAP * 2 + 512];

/* ---- UTF-16 Path & Logging Helpers (Pure KERNEL32) ---- */

static void se_wide_to_utf8(const WCHAR *w, char *out, int cap) {
    if (!out || cap <= 0) return;
    out[0] = '\0';
    if (!w || !w[0]) return;
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, out, cap, NULL, NULL);
    if (n <= 0) {
        out[0] = '\0';
    } else {
        out[cap - 1] = '\0';
    }
}

static int se_try_open_log_truncate(const WCHAR *path) {
    HANDLE h = CreateFileW(
        path,
        GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    if (h == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(h);
    return 1;
}

static void se_init_paths(int truncate_log) {
    if (!g_paths_ready) {
        g_paths_ready = 1;
        g_dll_dir[0] = L'\0';
        g_exe_dir[0] = L'\0';
        g_appdata_dir[0] = L'\0';
        g_log_path[0] = L'\0';

        DWORD n1 = GetModuleFileNameW(g_self_module, g_dll_dir, SE_PATH_CAP - 1);
        g_dll_dir[n1 < SE_PATH_CAP ? n1 : SE_PATH_CAP - 1] = L'\0';
        se_wstrip_filename(g_dll_dir);

        DWORD n2 = GetModuleFileNameW(NULL, g_exe_dir, SE_PATH_CAP - 1);
        g_exe_dir[n2 < SE_PATH_CAP ? n2 : SE_PATH_CAP - 1] = L'\0';
        se_wstrip_filename(g_exe_dir);

        DWORD n3 = GetEnvironmentVariableW(L"APPDATA", g_appdata_dir, SE_PATH_CAP - 1);
        if (n3 == 0 || n3 >= SE_PATH_CAP) {
            g_appdata_dir[0] = L'\0';
        }

        /* Primary log location: <dll_dir>\mods\DefiladeSE\defiladese_native.log */
        se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_dll_dir, L"mods");
        CreateDirectoryW(g_tmp_wpath, NULL);
        se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_dll_dir, L"mods\\DefiladeSE");
        CreateDirectoryW(g_tmp_wpath, NULL);
        se_wjoin(g_log_path, SE_PATH_CAP, g_dll_dir, L"mods\\DefiladeSE\\defiladese_native.log");
    }

    if (truncate_log) {
        if (!se_try_open_log_truncate(g_log_path) && g_appdata_dir[0] != L'\0') {
            /* Fallback if Program Files is read-only / UAC-protected on Win10 */
            se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_appdata_dir, L"Godot");
            CreateDirectoryW(g_tmp_wpath, NULL);
            se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_appdata_dir, L"Godot\\app_userdata");
            CreateDirectoryW(g_tmp_wpath, NULL);
            se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_appdata_dir, L"Godot\\app_userdata\\Defilade");
            CreateDirectoryW(g_tmp_wpath, NULL);
            se_wjoin(g_log_path, SE_PATH_CAP, g_appdata_dir, L"Godot\\app_userdata\\Defilade\\defiladese_native.log");
            se_try_open_log_truncate(g_log_path);
        }
    }
}

static void se_log_tagged(const char *tag, const char *msg) {
    se_init_paths(0);
    if (g_log_path[0] == L'\0') return;
    HANDLE h = CreateFileW(
        g_log_path,
        FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    if (h == INVALID_HANDLE_VALUE) return;

    SYSTEMTIME st;
    GetLocalTime(&st);

    g_log_line[0] = '\0';
    se_append_cstr(g_log_line, sizeof(g_log_line), "[");
    se_append_pad_u(g_log_line, sizeof(g_log_line), st.wHour, 2);
    se_append_cstr(g_log_line, sizeof(g_log_line), ":");
    se_append_pad_u(g_log_line, sizeof(g_log_line), st.wMinute, 2);
    se_append_cstr(g_log_line, sizeof(g_log_line), ":");
    se_append_pad_u(g_log_line, sizeof(g_log_line), st.wSecond, 2);
    se_append_cstr(g_log_line, sizeof(g_log_line), ".");
    se_append_pad_u(g_log_line, sizeof(g_log_line), st.wMilliseconds, 3);
    se_append_cstr(g_log_line, sizeof(g_log_line), "] [");
    se_append_cstr(g_log_line, sizeof(g_log_line), (tag && tag[0]) ? tag : "DefiladeSE");
    se_append_cstr(g_log_line, sizeof(g_log_line), "] ");
    se_append_cstr(g_log_line, sizeof(g_log_line), msg ? msg : "");
    se_append_cstr(g_log_line, sizeof(g_log_line), "\r\n");

    DWORD written = 0;
    WriteFile(h, g_log_line, (DWORD)se_strlen(g_log_line), &written, NULL);
    CloseHandle(h);
}

static void se_log(const char *msg) {
    se_log_tagged("DefiladeSE", msg);
}

/* ---- Godot Variant / String Helpers ---- */

static void make_string(OpaqueString *out, const char *utf8) {
    memset(out, 0, sizeof(*out));
    api_string_new_utf8(out, utf8);
}

static void free_string(OpaqueString *s) {
    if (g_destroy_string) g_destroy_string(s);
}

static void make_string_name(OpaqueStringName *out, const char *utf8) {
    memset(out, 0, sizeof(*out));
    api_string_name_new_utf8(out, utf8);
}

static void free_string_name(OpaqueStringName *sn) {
    if (g_destroy_string_name) g_destroy_string_name(sn);
}

static void var_from_object(OpaqueVariant *out, GDExtensionObjectPtr obj) {
    memset(out, 0, sizeof(*out));
    GDExtensionObjectPtr ptr = obj;
    g_var_from_obj(out, &ptr);
}

static void var_from_cstr(OpaqueVariant *out, const char *utf8) {
    OpaqueString s;
    make_string(&s, utf8);
    memset(out, 0, sizeof(*out));
    g_var_from_str(out, &s);
    free_string(&s);
}

static void var_from_bool(OpaqueVariant *out, uint8_t b) {
    memset(out, 0, sizeof(*out));
    g_var_from_bool(out, &b);
}

static GDExtensionObjectPtr object_from_var(OpaqueVariant *v) {
    if (api_variant_get_type(v) != GDEXTENSION_VARIANT_TYPE_OBJECT) {
        return NULL;
    }
    GDExtensionObjectPtr out = NULL;
    g_obj_from_var(&out, v);
    return out;
}

static int call_obj_method(
    GDExtensionObjectPtr obj,
    const char *method_name,
    const GDExtensionConstVariantPtr *args,
    int argc,
    OpaqueVariant *ret_out
) {
    OpaqueVariant self_v;
    var_from_object(&self_v, obj);

    OpaqueStringName mname;
    make_string_name(&mname, method_name);

    OpaqueVariant local_ret;
    memset(&local_ret, 0, sizeof(local_ret));
    OpaqueVariant *ret_ptr = ret_out ? ret_out : &local_ret;
    memset(ret_ptr, 0, sizeof(*ret_ptr));

    GDExtensionCallError err = {0};
    api_variant_call(&self_v, &mname, args, (GDExtensionInt)argc, ret_ptr, &err);

    free_string_name(&mname);
    api_variant_destroy(&self_v);
    if (!ret_out) {
        api_variant_destroy(&local_ret);
    }

    if (err.error != GDEXTENSION_CALL_OK) {
        char msg[256];
        msg[0] = '\0';
        se_append_cstr(msg, sizeof(msg), "variant_call('");
        se_append_cstr(msg, sizeof(msg), method_name);
        se_append_cstr(msg, sizeof(msg), "') failed: error=");
        se_append_i64(msg, sizeof(msg), (int64_t)err.error);
        se_append_cstr(msg, sizeof(msg), " arg=");
        se_append_i64(msg, sizeof(msg), (int64_t)err.argument);
        se_append_cstr(msg, sizeof(msg), " expected=");
        se_append_i64(msg, sizeof(msg), (int64_t)err.expected);
        se_log(msg);
        return 0;
    }
    return 1;
}

/* ---- UTF-16 File Reader (Pure KERNEL32) ---- */

static char *read_entire_file_w(const WCHAR *path, size_t *out_len) {
    HANDLE h = CreateFileW(
        path,
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    if (h == INVALID_HANDLE_VALUE) return NULL;

    LARGE_INTEGER fsz;
    if (!GetFileSizeEx(h, &fsz) || fsz.QuadPart < 0 || fsz.QuadPart > (64LL * 1024LL * 1024LL)) {
        CloseHandle(h);
        return NULL;
    }

    size_t sz = (size_t)fsz.QuadPart;
    char *buf = (char *)HeapAlloc(GetProcessHeap(), 0, sz + 1);
    if (!buf) {
        CloseHandle(h);
        return NULL;
    }

    size_t total = 0;
    while (total < sz) {
        DWORD chunk = (sz - total > 0x1000000U) ? 0x1000000U : (DWORD)(sz - total);
        DWORD got = 0;
        if (!ReadFile(h, buf + total, chunk, &got, NULL) || got == 0) {
            break;
        }
        total += (size_t)got;
    }
    buf[total] = '\0';
    CloseHandle(h);

    /* Strip UTF-8 BOM if present */
    if (total >= 3 &&
        (uint8_t)buf[0] == 0xEF &&
        (uint8_t)buf[1] == 0xBB &&
        (uint8_t)buf[2] == 0xBF) {
        total -= 3;
        for (size_t i = 0; i <= total; i++) {
            buf[i] = buf[i + 3];
        }
    }

    if (out_len) *out_len = total;
    return buf;
}

static void se_free_buf(void *p) {
    if (p) HeapFree(GetProcessHeap(), 0, p);
}

/* ---- Script Extender Bootstrap Logic ---- */

static int resolve_godot_api(void) {
    if (api_variant_call != NULL) return 1;
    if (!g_real_get_proc) return 0;

    api_global_get_singleton = (fn_global_get_singleton)g_real_get_proc("global_get_singleton");
    api_classdb_construct_object2 = (fn_classdb_construct_object2)g_real_get_proc("classdb_construct_object2");
    if (!api_classdb_construct_object2) {
        api_classdb_construct_object2 = (fn_classdb_construct_object2)g_real_get_proc("classdb_construct_object");
    }
    api_string_new_utf8 = (fn_string_new_with_utf8_chars)g_real_get_proc("string_new_with_utf8_chars");
    api_string_name_new_utf8 = (fn_string_name_new_with_utf8_chars)g_real_get_proc("string_name_new_with_utf8_chars");
    api_var_from_type = (fn_get_variant_from_type_constructor)g_real_get_proc("get_variant_from_type_constructor");
    api_var_to_type = (fn_get_variant_to_type_constructor)g_real_get_proc("get_variant_to_type_constructor");
    api_ptr_destructor = (fn_variant_get_ptr_destructor)g_real_get_proc("variant_get_ptr_destructor");
    api_variant_destroy = (fn_variant_destroy)g_real_get_proc("variant_destroy");
    api_variant_get_type = (fn_variant_get_type)g_real_get_proc("variant_get_type");
    api_variant_call = (fn_variant_call)g_real_get_proc("variant_call");
    api_register_main_loop_callbacks = (fn_register_main_loop_callbacks)g_real_get_proc("register_main_loop_callbacks");

    if (!api_global_get_singleton || !api_classdb_construct_object2 ||
        !api_string_new_utf8 || !api_string_name_new_utf8 ||
        !api_var_from_type || !api_var_to_type || !api_ptr_destructor ||
        !api_variant_destroy || !api_variant_get_type || !api_variant_call) {
        se_log("ERROR: Missing one or more required Godot GDExtension C API functions.");
        return 0;
    }

    g_var_from_obj = api_var_from_type(GDEXTENSION_VARIANT_TYPE_OBJECT);
    g_var_from_str = api_var_from_type(GDEXTENSION_VARIANT_TYPE_STRING);
    g_var_from_bool = api_var_from_type(GDEXTENSION_VARIANT_TYPE_BOOL);
    g_obj_from_var = api_var_to_type(GDEXTENSION_VARIANT_TYPE_OBJECT);
    g_destroy_string = api_ptr_destructor(GDEXTENSION_VARIANT_TYPE_STRING);
    g_destroy_string_name = api_ptr_destructor(GDEXTENSION_VARIANT_TYPE_STRING_NAME);

    return (g_var_from_obj && g_var_from_str && g_var_from_bool && g_obj_from_var);
}

static void try_bootstrap_gdscript(const char *trigger) {
    if (g_se_bootstrapped) return;
    if (g_se_bootstrap_attempts > 120) return;
    g_se_bootstrap_attempts++;

    if (!resolve_godot_api()) return;

    /* 1. Get Engine singleton */
    OpaqueStringName sn_engine;
    make_string_name(&sn_engine, "Engine");
    GDExtensionObjectPtr engine_obj = api_global_get_singleton(&sn_engine);
    free_string_name(&sn_engine);
    if (!engine_obj) return;

    /* 2. Get SceneTree via Engine.get_main_loop() */
    OpaqueVariant ret_loop;
    if (!call_obj_method(engine_obj, "get_main_loop", NULL, 0, &ret_loop)) {
        return;
    }
    GDExtensionObjectPtr main_loop = object_from_var(&ret_loop);
    api_variant_destroy(&ret_loop);
    if (!main_loop) return;

    /* 3. Get root Window via SceneTree.get_root() */
    OpaqueVariant ret_root;
    if (!call_obj_method(main_loop, "get_root", NULL, 0, &ret_root)) {
        return;
    }
    GDExtensionObjectPtr root_node = object_from_var(&ret_root);
    api_variant_destroy(&ret_root);
    if (!root_node) return;

    /* 4. Locate DefiladeSE.gd (DLL dir -> EXE dir -> AppData fallback, all UTF-16) */
    size_t src_len = 0;
    char *source_code = NULL;

    se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_dll_dir, L"mods\\DefiladeSE\\core\\DefiladeSE.gd");
    source_code = read_entire_file_w(g_tmp_wpath, &src_len);

    if (!source_code && g_exe_dir[0] != L'\0' && !se_weq(g_exe_dir, g_dll_dir)) {
        se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_exe_dir, L"mods\\DefiladeSE\\core\\DefiladeSE.gd");
        source_code = read_entire_file_w(g_tmp_wpath, &src_len);
    }

    if (!source_code && g_appdata_dir[0] != L'\0') {
        se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_appdata_dir,
                 L"Godot\\app_userdata\\Defilade\\mods\\DefiladeSE\\core\\DefiladeSE.gd");
        source_code = read_entire_file_w(g_tmp_wpath, &src_len);
    }

    if (!source_code) {
        se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_dll_dir, L"mods\\DefiladeSE\\core\\DefiladeSE.gd");
        se_wide_to_utf8(g_tmp_wpath, g_utf8_path, (int)sizeof(g_utf8_path));
        char msg[512];
        msg[0] = '\0';
        se_append_cstr(msg, sizeof(msg), "WARNING (");
        se_append_cstr(msg, sizeof(msg), trigger);
        se_append_cstr(msg, sizeof(msg), "): DefiladeSE.gd not found at '");
        se_append_cstr(msg, sizeof(msg), g_utf8_path);
        se_append_cstr(msg, sizeof(msg), "' (err=");
        se_append_u64(msg, sizeof(msg), (uint64_t)GetLastError());
        se_append_cstr(msg, sizeof(msg), ").");
        se_log(msg);
        g_se_bootstrapped = 1;
        return;
    }

    {
        se_wide_to_utf8(g_tmp_wpath, g_utf8_path, (int)sizeof(g_utf8_path));
        char msg[512];
        msg[0] = '\0';
        se_append_cstr(msg, sizeof(msg), "Bootstrapping DefiladeSE (");
        se_append_cstr(msg, sizeof(msg), trigger);
        se_append_cstr(msg, sizeof(msg), ") from: ");
        se_append_cstr(msg, sizeof(msg), g_utf8_path);
        se_append_cstr(msg, sizeof(msg), " (");
        se_append_u64(msg, sizeof(msg), (uint64_t)src_len);
        se_append_cstr(msg, sizeof(msg), " bytes)");
        se_log(msg);
    }

    /* 5. Construct GDScript object and hold a Variant keepalive so RefCounted stays alive */
    OpaqueStringName sn_gdscript;
    make_string_name(&sn_gdscript, "GDScript");
    GDExtensionObjectPtr gdscript_obj = api_classdb_construct_object2(&sn_gdscript);
    free_string_name(&sn_gdscript);
    if (!gdscript_obj) {
        se_log("ERROR: Failed to construct GDScript instance via ClassDB.");
        se_free_buf(source_code);
        g_se_bootstrapped = 1;
        return;
    }

    OpaqueVariant v_gdscript;
    var_from_object(&v_gdscript, gdscript_obj);

    OpaqueVariant v_src;
    var_from_cstr(&v_src, source_code);
    se_free_buf(source_code);
    const GDExtensionConstVariantPtr set_src_args[1] = { &v_src };
    OpaqueStringName m_set_src;
    make_string_name(&m_set_src, "set_source_code");
    OpaqueVariant ret_set_src;
    memset(&ret_set_src, 0, sizeof(ret_set_src));
    GDExtensionCallError err_src = {0};
    api_variant_call(&v_gdscript, &m_set_src, set_src_args, 1, &ret_set_src, &err_src);
    free_string_name(&m_set_src);
    api_variant_destroy(&ret_set_src);
    api_variant_destroy(&v_src);

    OpaqueVariant v_keep_state;
    var_from_bool(&v_keep_state, 0);
    const GDExtensionConstVariantPtr reload_args[1] = { &v_keep_state };
    OpaqueStringName m_reload;
    make_string_name(&m_reload, "reload");
    OpaqueVariant ret_reload;
    memset(&ret_reload, 0, sizeof(ret_reload));
    GDExtensionCallError err_reload = {0};
    api_variant_call(&v_gdscript, &m_reload, reload_args, 1, &ret_reload, &err_reload);
    free_string_name(&m_reload);
    api_variant_destroy(&v_keep_state);
    api_variant_destroy(&ret_reload);

    if (err_src.error != GDEXTENSION_CALL_OK || err_reload.error != GDEXTENSION_CALL_OK) {
        char msg[256];
        msg[0] = '\0';
        se_append_cstr(msg, sizeof(msg), "ERROR: GDScript set_source_code(err=");
        se_append_i64(msg, sizeof(msg), (int64_t)err_src.error);
        se_append_cstr(msg, sizeof(msg), ") or reload(err=");
        se_append_i64(msg, sizeof(msg), (int64_t)err_reload.error);
        se_append_cstr(msg, sizeof(msg), ") failed.");
        se_log(msg);
        api_variant_destroy(&v_gdscript);
        g_se_bootstrapped = 1;
        return;
    }

    /* 6. Construct host Node, name it "DefiladeSE", attach script, add_child to /root */
    OpaqueStringName sn_node;
    make_string_name(&sn_node, "Node");
    GDExtensionObjectPtr host_node = api_classdb_construct_object2(&sn_node);
    free_string_name(&sn_node);
    if (!host_node) {
        se_log("ERROR: Failed to construct Node via ClassDB.");
        api_variant_destroy(&v_gdscript);
        g_se_bootstrapped = 1;
        return;
    }

    OpaqueVariant v_name;
    var_from_cstr(&v_name, "DefiladeSE");
    const GDExtensionConstVariantPtr name_args[1] = { &v_name };
    call_obj_method(host_node, "set_name", name_args, 1, NULL);
    api_variant_destroy(&v_name);

    const GDExtensionConstVariantPtr script_args[1] = { &v_gdscript };
    int ok_attach = call_obj_method(host_node, "set_script", script_args, 1, NULL);
    api_variant_destroy(&v_gdscript);

    if (!ok_attach) {
        se_log("ERROR: Failed to attach DefiladeSE.gd to host Node.");
        g_se_bootstrapped = 1;
        return;
    }

    OpaqueVariant v_node;
    var_from_object(&v_node, host_node);
    const GDExtensionConstVariantPtr add_args[1] = { &v_node };
    int ok_add = call_obj_method(root_node, "add_child", add_args, 1, NULL);
    api_variant_destroy(&v_node);

    if (ok_add) {
        se_log("SUCCESS: Mounted /root/DefiladeSE into live SceneTree!");
    } else {
        se_log("ERROR: root.add_child(DefiladeSE) failed.");
    }

    g_se_bootstrapped = 1;
}

/* ---- Early Native Plugin Loader (mods\<mod>\native\*.dll) ---- */

static int se_ascii_lower(int c) {
    return (c >= 'A' && c <= 'Z') ? (c + ('a' - 'A')) : c;
}

static int se_wcontains_ci(const WCHAR *hay, const WCHAR *needle) {
    if (!hay || !needle || !needle[0]) return 0;
    for (size_t i = 0; hay[i]; i++) {
        size_t j = 0;
        while (needle[j] && hay[i + j]) {
            WCHAR a = hay[i + j];
            WCHAR b = needle[j];
            if (a >= L'A' && a <= L'Z') a = (WCHAR)(a + (L'a' - L'A'));
            if (b >= L'A' && b <= L'Z') b = (WCHAR)(b + (L'a' - L'A'));
            if (a != b) break;
            j++;
        }
        if (!needle[j]) return 1;
    }
    return 0;
}

static int se_cstr_contains(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) return 0;
    for (size_t i = 0; hay[i]; i++) {
        size_t j = 0;
        while (needle[j] && hay[i + j] == needle[j]) j++;
        if (!needle[j]) return 1;
    }
    return 0;
}

static void se_detect_headless(void) {
    const WCHAR *cmd = GetCommandLineW();
    if (se_wcontains_ci(cmd, L"--headless") || se_wcontains_ci(cmd, L"display-driver headless")) {
        g_is_headless = 1;
    } else {
        g_is_headless = 0;
    }
}

static void se_load_disabled_mods_slice(void) {
    if (g_disabled_loaded) return;
    g_disabled_loaded = 1;
    g_disabled_slice[0] = '\0';
    if (g_appdata_dir[0] == L'\0') return;

    se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_appdata_dir,
             L"Godot\\app_userdata\\Defilade\\defiladese_config.json");
    size_t len = 0;
    char *txt = read_entire_file_w(g_tmp_wpath, &len);
    if (!txt) return;

    const char *key = "\"disabled_mods\"";
    const char *p = txt;
    const char *found = NULL;
    while (*p) {
        size_t j = 0;
        while (key[j] && p[j] == key[j]) j++;
        if (!key[j]) { found = p + j; break; }
        p++;
    }
    if (found) {
        while (*found && *found != '[') found++;
        if (*found == '[') {
            const char *end = found;
            while (*end && *end != ']') end++;
            size_t span = (size_t)(end - found) + (*end == ']' ? 1 : 0);
            if (span >= sizeof(g_disabled_slice)) span = sizeof(g_disabled_slice) - 1;
            memcpy(g_disabled_slice, found, span);
            g_disabled_slice[span] = '\0';
        }
    }
    se_free_buf(txt);
}

static int se_extract_manifest_id(const WCHAR *mod_dir, char *out_id, size_t cap) {
    if (!out_id || cap == 0) return 0;
    out_id[0] = '\0';
    se_wjoin(g_scan_manifest_path, SE_PATH_CAP, mod_dir, L"mod.json");
    size_t len = 0;
    char *txt = read_entire_file_w(g_scan_manifest_path, &len);
    if (!txt) return 0;

    const char *p = txt;
    while (*p) {
        if (p[0] == '"' && p[1] == 'i' && p[2] == 'd' && p[3] == '"') {
            p += 4;
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
            if (*p == ':') {
                p++;
                while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
                if (*p == '"') {
                    p++;
                    size_t i = 0;
                    while (*p && *p != '"' && i + 1 < cap) {
                        out_id[i++] = *p++;
                    }
                    out_id[i] = '\0';
                    se_free_buf(txt);
                    return i > 0;
                }
            }
        }
        p++;
    }
    se_free_buf(txt);
    return 0;
}

static int se_is_mod_id_disabled(const char *id) {
    if (!id || !id[0] || g_disabled_slice[0] == '\0') return 0;
    char needle[160];
    needle[0] = '"';
    needle[1] = '\0';
    se_append_cstr(needle, sizeof(needle), id);
    se_append_cstr(needle, sizeof(needle), "\"");
    return se_cstr_contains(g_disabled_slice, needle);
}

static int se_plugin_mod_already_loaded(const char *mod_name) {
    for (int i = 0; i < g_native_plugin_count; i++) {
        if (g_native_plugins[i].active) {
            const char *a = g_native_plugins[i].mod_name;
            const char *b = mod_name;
            int eq = 1;
            while (*a && *b) {
                if (se_ascii_lower(*a) != se_ascii_lower(*b)) { eq = 0; break; }
                a++; b++;
            }
            if (eq && *a == '\0' && *b == '\0') return 1;
        }
    }
    return 0;
}

static void se_scan_native_plugins_in_dir(const WCHAR *mods_base) {
    if (!mods_base || !mods_base[0]) return;
    se_wcopy(g_scan_root, SE_PATH_CAP, mods_base);
    se_wjoin(g_scan_pat, SE_PATH_CAP, g_scan_root, L"*");

    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW(g_scan_pat, &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (fd.cFileName[0] == L'.') continue;
        if (se_weq(fd.cFileName, L"DefiladeSE")) continue;
        if (g_native_plugin_count >= SE_MAX_NATIVE_PLUGINS) break;

        se_wjoin(g_scan_mod_dir, SE_PATH_CAP, g_scan_root, fd.cFileName);
        se_wjoin(g_scan_native_dir, SE_PATH_CAP, g_scan_mod_dir, L"native");
        DWORD attr = GetFileAttributesW(g_scan_native_dir);
        if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) continue;

        char folder_utf8[128];
        se_wide_to_utf8(fd.cFileName, folder_utf8, (int)sizeof(folder_utf8));
        char manifest_id[128];
        int has_mid = se_extract_manifest_id(g_scan_mod_dir, manifest_id, sizeof(manifest_id));
        const char *effective_id = has_mid ? manifest_id : folder_utf8;

        if (se_plugin_mod_already_loaded(effective_id)) continue;
        if (se_is_mod_id_disabled(effective_id) || se_is_mod_id_disabled(folder_utf8)) {
            char msg[256];
            msg[0] = '\0';
            se_append_cstr(msg, sizeof(msg), "Skipping disabled early native plugin mod: ");
            se_append_cstr(msg, sizeof(msg), effective_id);
            se_log(msg);
            continue;
        }

        se_wjoin(g_scan_dll_pat, SE_PATH_CAP, g_scan_native_dir, L"*.dll");
        WIN32_FIND_DATAW dfd;
        HANDLE hDll = FindFirstFileW(g_scan_dll_pat, &dfd);
        if (hDll == INVALID_HANDLE_VALUE) continue;

        do {
            if (dfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            if (g_native_plugin_count >= SE_MAX_NATIVE_PLUGINS) break;

            se_wjoin(g_scan_dll_path, SE_PATH_CAP, g_scan_native_dir, dfd.cFileName);
            HMODULE hMod = LoadLibraryW(g_scan_dll_path);
            if (!hMod) {
                char msg[512];
                char pbuf[320];
                se_wide_to_utf8(g_scan_dll_path, pbuf, (int)sizeof(pbuf));
                msg[0] = '\0';
                se_append_cstr(msg, sizeof(msg), "WARNING: Failed to LoadLibraryW native plugin '");
                se_append_cstr(msg, sizeof(msg), pbuf);
                se_append_cstr(msg, sizeof(msg), "' (err=");
                se_append_u64(msg, sizeof(msg), (uint64_t)GetLastError());
                se_append_cstr(msg, sizeof(msg), ")");
                se_log(msg);
                continue;
            }

            fn_defiladese_native_init init_fn =
                (fn_defiladese_native_init)GetProcAddress(hMod, "defiladese_native_init");
            if (!init_fn) {
                FreeLibrary(hMod);
                continue;
            }

            SENativePluginSlot *slot = &g_native_plugins[g_native_plugin_count];
            memset(slot, 0, sizeof(*slot));
            slot->module = hMod;
            se_wcopy(slot->mod_dir, SE_PATH_CAP, g_scan_mod_dir);
            slot->mod_name[0] = '\0';
            se_append_cstr(slot->mod_name, sizeof(slot->mod_name), effective_id);

            slot->host.api_version = DEFILADESE_NATIVE_API_VERSION;
            slot->host.struct_size = (uint32_t)sizeof(DefiladeSEPluginHost);
            slot->host.exe_dir = g_exe_dir;
            slot->host.dll_dir = g_dll_dir;
            slot->host.appdata_dir = g_appdata_dir;
            slot->host.mod_dir = slot->mod_dir;
            slot->host.godot_get_proc_address = (void *)g_real_get_proc;
            slot->host.godot_library = (void *)g_library;
            slot->host.log_msg = se_log_tagged;
            slot->host.is_headless = g_is_headless;
            slot->host.boot_qpc_start = g_boot_qpc_start;
            slot->host.boot_qpc_freq = g_boot_qpc_freq;

            int keep = init_fn(&slot->host, &slot->cbs);
            if (keep) {
                slot->active = 1;
                g_native_plugin_count++;
                char msg[256];
                msg[0] = '\0';
                se_append_cstr(msg, sizeof(msg), "Loaded early native plugin: ");
                se_append_cstr(msg, sizeof(msg), effective_id);
                se_log(msg);
                if (slot->cbs.on_scene_init) {
                    slot->cbs.on_scene_init();
                }
            } else {
                FreeLibrary(hMod);
            }
        } while (FindNextFileW(hDll, &dfd));
        FindClose(hDll);
    } while (FindNextFileW(hFind, &fd));

    FindClose(hFind);
}

static void se_load_early_native_plugins(void) {
    if (g_native_plugins_loaded) return;
    g_native_plugins_loaded = 1;
    se_load_disabled_mods_slice();

    se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_dll_dir, L"mods");
    se_scan_native_plugins_in_dir(g_tmp_wpath);

    if (g_exe_dir[0] != L'\0' && !se_weq(g_exe_dir, g_dll_dir)) {
        se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_exe_dir, L"mods");
        se_scan_native_plugins_in_dir(g_tmp_wpath);
    }

    if (g_appdata_dir[0] != L'\0') {
        se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_appdata_dir, L"Godot\\app_userdata\\Defilade\\mods");
        se_scan_native_plugins_in_dir(g_tmp_wpath);
    }
}

/* ---- Chained Main Loop Callbacks ---- */

static void se_on_startup(void) {
    if (g_orig_loop_cbs.startup_func) {
        g_orig_loop_cbs.startup_func();
    }
    se_log("MainLoop startup_func invoked (deferring DefiladeSE mount to first frame).");
    for (int i = 0; i < g_native_plugin_count; i++) {
        if (g_native_plugins[i].active && g_native_plugins[i].cbs.on_startup) {
            g_native_plugins[i].cbs.on_startup();
        }
    }
}

static void se_on_frame(void) {
    if (g_orig_loop_cbs.frame_func) {
        g_orig_loop_cbs.frame_func();
    }
    if (!g_plugins_notified_first_frame) {
        g_plugins_notified_first_frame = 1;
        for (int i = 0; i < g_native_plugin_count; i++) {
            if (g_native_plugins[i].active && g_native_plugins[i].cbs.on_first_frame) {
                g_native_plugins[i].cbs.on_first_frame();
            }
        }
    }
    if (!g_se_bootstrapped) {
        try_bootstrap_gdscript("frame");
    }
}

static void se_on_shutdown(void) {
    se_log("MainLoop shutdown_func invoked.");
    for (int i = 0; i < g_native_plugin_count; i++) {
        if (g_native_plugins[i].active && g_native_plugins[i].cbs.on_shutdown) {
            g_native_plugins[i].cbs.on_shutdown();
        }
    }
    if (g_orig_loop_cbs.shutdown_func) {
        g_orig_loop_cbs.shutdown_func();
    }
}

static const GDExtensionMainLoopCallbacks g_chained_loop_cbs = {
    se_on_startup,
    se_on_shutdown,
    se_on_frame,
};

/* Intercept Sentry's register_main_loop_callbacks so BOTH Sentry and DefiladeSE callbacks run */
static void hooked_register_main_loop_callbacks(
    GDExtensionClassLibraryPtr p_library,
    const GDExtensionMainLoopCallbacks *p_callbacks
) {
    if (p_callbacks) {
        g_orig_loop_cbs = *p_callbacks;
        g_orig_registered_loop_cbs = 1;
    }
    se_log("Captured libsentry_orig main_loop_callbacks; chaining DefiladeSE callbacks.");
    if (api_register_main_loop_callbacks) {
        api_register_main_loop_callbacks(p_library, &g_chained_loop_cbs);
        g_se_registered_loop_cbs = 1;
    }
}

static GDExtensionInterfaceFunctionPtr wrapped_get_proc_address(const char *p_function_name) {
    if (p_function_name && se_strcmp(p_function_name, "register_main_loop_callbacks") == 0) {
        if (!api_register_main_loop_callbacks && g_real_get_proc) {
            api_register_main_loop_callbacks =
                (fn_register_main_loop_callbacks)g_real_get_proc("register_main_loop_callbacks");
        }
        return (GDExtensionInterfaceFunctionPtr)hooked_register_main_loop_callbacks;
    }
    return g_real_get_proc ? g_real_get_proc(p_function_name) : NULL;
}

/* ---- Chained Extension Init / Deinit ---- */

static void se_initialize(void *userdata, GDExtensionInitializationLevel p_level) {
    (void)userdata;
    if (g_has_orig_init && g_orig_init.initialize) {
        g_orig_init.initialize(g_orig_init.userdata, p_level);
    }

    if (p_level == GDEXTENSION_INITIALIZATION_SCENE) {
        se_log("Reached GDEXTENSION_INITIALIZATION_SCENE.");
        resolve_godot_api();
        if (!g_se_registered_loop_cbs && api_register_main_loop_callbacks) {
            api_register_main_loop_callbacks(g_library, &g_chained_loop_cbs);
            g_se_registered_loop_cbs = 1;
            se_log("Registered DefiladeSE main_loop_callbacks directly.");
        }
        se_load_early_native_plugins();
    }
}

static void se_deinitialize(void *userdata, GDExtensionInitializationLevel p_level) {
    (void)userdata;
    if (g_has_orig_init && g_orig_init.deinitialize) {
        g_orig_init.deinitialize(g_orig_init.userdata, p_level);
    }
}

/* ---- GDExtension Entrypoint ---- */

__declspec(dllexport) GDExtensionBool sentry_gdextension_init(
    GDExtensionInterfaceGetProcAddress p_get_proc_address,
    GDExtensionClassLibraryPtr p_library,
    GDExtensionInitialization *r_initialization
) {
    LARGE_INTEGER qpc_now = {0}, qpc_freq = {0};
    QueryPerformanceCounter(&qpc_now);
    QueryPerformanceFrequency(&qpc_freq);
    g_boot_qpc_start = (uint64_t)qpc_now.QuadPart;
    g_boot_qpc_freq = (uint64_t)qpc_freq.QuadPart;
    se_detect_headless();

    se_init_paths(1);
    se_log("DefiladeSE Native Bootstrap v1.1.2 (Zero-CRT / UTF-16 / Native Plugin ABI v1) initializing...");

    g_real_get_proc = p_get_proc_address;
    g_library = p_library;
    api_register_main_loop_callbacks =
        (fn_register_main_loop_callbacks)p_get_proc_address("register_main_loop_callbacks");

    /* Load optional original Sentry GDExtension from game directory (UTF-16 safe) */
    se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_dll_dir, L"libsentry_orig.dll");
    g_orig_sentry = LoadLibraryW(g_tmp_wpath);
    if (!g_orig_sentry && g_exe_dir[0] != L'\0' && !se_weq(g_exe_dir, g_dll_dir)) {
        se_wjoin(g_tmp_wpath, SE_PATH_CAP, g_exe_dir, L"libsentry_orig.dll");
        g_orig_sentry = LoadLibraryW(g_tmp_wpath);
    }

    if (g_orig_sentry) {
        GDExtensionInitFunc orig_fn =
            (GDExtensionInitFunc)GetProcAddress(g_orig_sentry, "sentry_gdextension_init");
        if (orig_fn) {
            memset(&g_orig_init, 0, sizeof(g_orig_init));
            GDExtensionBool ok = orig_fn(wrapped_get_proc_address, p_library, &g_orig_init);
            if (ok) {
                g_has_orig_init = 1;
                se_log("Original libsentry_orig.dll initialized and chained cleanly.");
            } else {
                se_log("WARNING: Original libsentry_orig.dll returned false; continuing with DefiladeSE.");
            }
        } else {
            se_log("WARNING: sentry_gdextension_init not found in libsentry_orig.dll.");
        }
    } else {
        se_wide_to_utf8(g_tmp_wpath, g_utf8_path, (int)sizeof(g_utf8_path));
        char msg[512];
        msg[0] = '\0';
        se_append_cstr(msg, sizeof(msg), "NOTE: libsentry_orig.dll not found at '");
        se_append_cstr(msg, sizeof(msg), g_utf8_path);
        se_append_cstr(msg, sizeof(msg), "'; running DefiladeSE standalone.");
        se_log(msg);
    }

    r_initialization->minimum_initialization_level =
        (g_has_orig_init && g_orig_init.minimum_initialization_level < GDEXTENSION_INITIALIZATION_SCENE)
            ? g_orig_init.minimum_initialization_level
            : GDEXTENSION_INITIALIZATION_SCENE;
    r_initialization->userdata = NULL;
    r_initialization->initialize = se_initialize;
    r_initialization->deinitialize = se_deinitialize;

    return 1;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_self_module = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    }
    return TRUE;
}
