/*
 * DefiladeSE — Defilade Script Extender (Native GDExtension Bootstrap v1.1.1 — macOS Universal)
 *
 * Cross-compiled for Apple Silicon (arm64, macOS 11.0+) and Intel (x86_64, macOS 10.15+)
 * as a Universal Mach-O dynamic library (libsentry.macos.release.dylib).
 *
 * Links ONLY against Apple's system library (/usr/lib/libSystem.B.dylib).
 * Uses Godot 4.x's official GDExtension C ABI to mount mods/DefiladeSE/core/DefiladeSE.gd
 * onto SceneTree.root while optionally chaining libsentry_orig.macos.release.dylib.
 */

#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>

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

typedef struct { _Alignas(16) uint8_t bytes[64]; } OpaqueVariant;
typedef struct { _Alignas(16) uint8_t bytes[32]; } OpaqueString;
typedef struct { _Alignas(16) uint8_t bytes[32]; } OpaqueStringName;

/* ---- Global State ---- */

#define SE_PATH_CAP 2048

static void *g_orig_sentry = NULL;
static GDExtensionInterfaceGetProcAddress g_real_get_proc = NULL;
static GDExtensionClassLibraryPtr g_library = NULL;

static GDExtensionInitialization g_orig_init = {0};
static int g_has_orig_init = 0;

static GDExtensionMainLoopCallbacks g_orig_loop_cbs = {0};
static int g_orig_registered_loop_cbs = 0;
static int g_se_registered_loop_cbs = 0;
static int g_se_bootstrapped = 0;
static int g_se_bootstrap_attempts = 0;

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

static int  g_paths_ready = 0;
static char g_fw_dir[SE_PATH_CAP];        /* .../Defilade.app/Contents/Frameworks */
static char g_app_dir[SE_PATH_CAP];       /* .../Defilade.app */
static char g_game_dir[SE_PATH_CAP];      /* folder containing Defilade.app */
static char g_userdata_dir[SE_PATH_CAP];  /* ~/Library/Application Support/Godot/app_userdata/Defilade */
static char g_log_path[SE_PATH_CAP];

/* ---- Forward Declaration for dladdr() ---- */
__attribute__((visibility("default"))) GDExtensionBool sentry_gdextension_init(
    GDExtensionInterfaceGetProcAddress p_get_proc_address,
    GDExtensionClassLibraryPtr p_library,
    GDExtensionInitialization *r_initialization
);

/* ---- Path & Logging Helpers ---- */

static void se_strip_component(char *path) {
    char *slash = strrchr(path, '/');
    if (slash) {
        if (slash == path) {
            path[1] = '\0';
        } else {
            *slash = '\0';
        }
    } else {
        path[0] = '\0';
    }
}

static void se_mkdir_p(const char *dir) {
    char tmp[SE_PATH_CAP];
    snprintf(tmp, sizeof(tmp), "%s", dir);
    size_t len = strlen(tmp);
    if (len == 0) return;
    if (tmp[len - 1] == '/') tmp[len - 1] = '\0';
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    mkdir(tmp, 0755);
}

static int se_file_exists(const char *path) {
    struct stat st;
    return (path && path[0] != '\0' && stat(path, &st) == 0 && S_ISREG(st.st_mode));
}

static int se_dir_exists(const char *path) {
    struct stat st;
    return (path && path[0] != '\0' && stat(path, &st) == 0 && S_ISDIR(st.st_mode));
}

static void se_init_paths(int truncate_log) {
    if (!g_paths_ready) {
        g_paths_ready = 1;
        g_fw_dir[0] = '\0';
        g_app_dir[0] = '\0';
        g_game_dir[0] = '\0';
        g_userdata_dir[0] = '\0';
        g_log_path[0] = '\0';

        Dl_info dli;
        memset(&dli, 0, sizeof(dli));
        if (dladdr((const void *)&sentry_gdextension_init, &dli) != 0 && dli.dli_fname) {
            char resolved[PATH_MAX];
            if (realpath(dli.dli_fname, resolved)) {
                snprintf(g_fw_dir, sizeof(g_fw_dir), "%s", resolved);
            } else {
                snprintf(g_fw_dir, sizeof(g_fw_dir), "%s", dli.dli_fname);
            }
            se_strip_component(g_fw_dir); /* .../Defilade.app/Contents/Frameworks */

            snprintf(g_app_dir, sizeof(g_app_dir), "%s", g_fw_dir);
            char *contents = strstr(g_app_dir, "/Contents/");
            if (contents) {
                *contents = '\0'; /* .../Defilade.app */
            } else {
                se_strip_component(g_app_dir);
                se_strip_component(g_app_dir);
            }

            snprintf(g_game_dir, sizeof(g_game_dir), "%s", g_app_dir);
            se_strip_component(g_game_dir); /* folder beside Defilade.app */
        }

        const char *home = getenv("HOME");
        if (home && home[0] != '\0') {
            snprintf(g_userdata_dir, sizeof(g_userdata_dir),
                     "%s/Library/Application Support/Godot/app_userdata/Defilade", home);
        }

        /* Pick best writable log path (never write inside signed Defilade.app!) */
        char cand[SE_PATH_CAP];
        if (g_userdata_dir[0] != '\0') {
            snprintf(cand, sizeof(cand), "%s/mods/DefiladeSE", g_userdata_dir);
            if (se_dir_exists(cand)) {
                snprintf(g_log_path, sizeof(g_log_path), "%s/defiladese_native.log", cand);
            }
        }
        if (g_log_path[0] == '\0' && g_game_dir[0] != '\0') {
            snprintf(cand, sizeof(cand), "%s/mods/DefiladeSE", g_game_dir);
            if (se_dir_exists(cand)) {
                snprintf(g_log_path, sizeof(g_log_path), "%s/defiladese_native.log", cand);
            }
        }
        if (g_log_path[0] == '\0' && g_userdata_dir[0] != '\0') {
            se_mkdir_p(g_userdata_dir);
            snprintf(g_log_path, sizeof(g_log_path), "%s/defiladese_native.log", g_userdata_dir);
        }
    }

    if (truncate_log && g_log_path[0] != '\0') {
        FILE *f = fopen(g_log_path, "w");
        if (f) {
            fclose(f);
        } else if (g_userdata_dir[0] != '\0') {
            se_mkdir_p(g_userdata_dir);
            snprintf(g_log_path, sizeof(g_log_path), "%s/defiladese_native.log", g_userdata_dir);
            f = fopen(g_log_path, "w");
            if (f) fclose(f);
        }
    }
}

static void se_log(const char *msg) {
    se_init_paths(0);
    if (g_log_path[0] == '\0') return;
    FILE *f = fopen(g_log_path, "a");
    if (!f) return;
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm tm_now;
    localtime_r(&tv.tv_sec, &tm_now);
    fprintf(f, "[%02d:%02d:%02d.%03d] [DefiladeSE] %s\n",
            tm_now.tm_hour, tm_now.tm_min, tm_now.tm_sec, (int)(tv.tv_usec / 1000), msg);
    fclose(f);
}

static void se_log_fmt(const char *fmt, ...) {
    char buf[2048];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    se_log(buf);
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
        se_log_fmt("variant_call('%s') failed: error=%d arg=%d expected=%d",
                   method_name, (int)err.error, err.argument, err.expected);
        return 0;
    }
    return 1;
}

/* ---- File Reader ---- */

static char *read_entire_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0 || sz > (64L * 1024L * 1024L)) { fclose(f); return NULL; }
    fseek(f, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t n = fread(buf, 1, (size_t)sz, f);
    buf[n] = '\0';
    fclose(f);

    /* Strip UTF-8 BOM if present */
    if (n >= 3 && (uint8_t)buf[0] == 0xEF && (uint8_t)buf[1] == 0xBB && (uint8_t)buf[2] == 0xBF) {
        n -= 3;
        memmove(buf, buf + 3, n + 1);
    }

    if (out_len) *out_len = n;
    return buf;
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

    OpaqueStringName sn_engine;
    make_string_name(&sn_engine, "Engine");
    GDExtensionObjectPtr engine_obj = api_global_get_singleton(&sn_engine);
    free_string_name(&sn_engine);
    if (!engine_obj) return;

    OpaqueVariant ret_loop;
    if (!call_obj_method(engine_obj, "get_main_loop", NULL, 0, &ret_loop)) {
        return;
    }
    GDExtensionObjectPtr main_loop = object_from_var(&ret_loop);
    api_variant_destroy(&ret_loop);
    if (!main_loop) return;

    OpaqueVariant ret_root;
    if (!call_obj_method(main_loop, "get_root", NULL, 0, &ret_root)) {
        return;
    }
    GDExtensionObjectPtr root_node = object_from_var(&ret_root);
    api_variant_destroy(&ret_root);
    if (!root_node) return;

    /* Locate DefiladeSE.gd across standard macOS user_data and game folder locations */
    char candidates[4][SE_PATH_CAP];
    int n_cand = 0;
    if (g_userdata_dir[0] != '\0') {
        snprintf(candidates[n_cand++], SE_PATH_CAP, "%s/mods/DefiladeSE/core/DefiladeSE.gd", g_userdata_dir);
    }
    if (g_game_dir[0] != '\0') {
        snprintf(candidates[n_cand++], SE_PATH_CAP, "%s/mods/DefiladeSE/core/DefiladeSE.gd", g_game_dir);
    }
    if (g_app_dir[0] != '\0') {
        snprintf(candidates[n_cand++], SE_PATH_CAP, "%s/Contents/MacOS/mods/DefiladeSE/core/DefiladeSE.gd", g_app_dir);
        snprintf(candidates[n_cand++], SE_PATH_CAP, "%s/Contents/Resources/mods/DefiladeSE/core/DefiladeSE.gd", g_app_dir);
    }

    size_t src_len = 0;
    char *source_code = NULL;
    const char *found_path = NULL;
    for (int i = 0; i < n_cand; i++) {
        source_code = read_entire_file(candidates[i], &src_len);
        if (source_code) {
            found_path = candidates[i];
            break;
        }
    }

    if (!source_code) {
        se_log_fmt("WARNING (%s): DefiladeSE.gd not found. Checked user_data ('%s/mods/DefiladeSE/core/DefiladeSE.gd') and game dir ('%s/mods/DefiladeSE/core/DefiladeSE.gd').",
                   trigger, g_userdata_dir, g_game_dir);
        g_se_bootstrapped = 1;
        return;
    }

    se_log_fmt("Bootstrapping DefiladeSE (%s) from: %s (%zu bytes)", trigger, found_path, src_len);

    OpaqueStringName sn_gdscript;
    make_string_name(&sn_gdscript, "GDScript");
    GDExtensionObjectPtr gdscript_obj = api_classdb_construct_object2(&sn_gdscript);
    free_string_name(&sn_gdscript);
    if (!gdscript_obj) {
        se_log("ERROR: Failed to construct GDScript instance via ClassDB.");
        free(source_code);
        g_se_bootstrapped = 1;
        return;
    }

    OpaqueVariant v_gdscript;
    var_from_object(&v_gdscript, gdscript_obj);

    OpaqueVariant v_src;
    var_from_cstr(&v_src, source_code);
    free(source_code);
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
        se_log_fmt("ERROR: GDScript set_source_code(err=%d) or reload(err=%d) failed.",
                   (int)err_src.error, (int)err_reload.error);
        api_variant_destroy(&v_gdscript);
        g_se_bootstrapped = 1;
        return;
    }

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

/* ---- Chained Main Loop Callbacks ---- */

static void se_on_startup(void) {
    if (g_orig_loop_cbs.startup_func) {
        g_orig_loop_cbs.startup_func();
    }
    se_log("MainLoop startup_func invoked (deferring DefiladeSE mount to first frame).");
}

static void se_on_frame(void) {
    if (g_orig_loop_cbs.frame_func) {
        g_orig_loop_cbs.frame_func();
    }
    if (!g_se_bootstrapped) {
        try_bootstrap_gdscript("frame");
    }
}

static void se_on_shutdown(void) {
    se_log("MainLoop shutdown_func invoked.");
    if (g_orig_loop_cbs.shutdown_func) {
        g_orig_loop_cbs.shutdown_func();
    }
}

static const GDExtensionMainLoopCallbacks g_chained_loop_cbs = {
    se_on_startup,
    se_on_shutdown,
    se_on_frame,
};

static void hooked_register_main_loop_callbacks(
    GDExtensionClassLibraryPtr p_library,
    const GDExtensionMainLoopCallbacks *p_callbacks
) {
    if (p_callbacks) {
        g_orig_loop_cbs = *p_callbacks;
        g_orig_registered_loop_cbs = 1;
    }
    se_log("Captured original Sentry main_loop_callbacks; chaining DefiladeSE callbacks.");
    if (api_register_main_loop_callbacks) {
        api_register_main_loop_callbacks(p_library, &g_chained_loop_cbs);
        g_se_registered_loop_cbs = 1;
    }
}

static GDExtensionInterfaceFunctionPtr wrapped_get_proc_address(const char *p_function_name) {
    if (p_function_name && strcmp(p_function_name, "register_main_loop_callbacks") == 0) {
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
    }
}

static void se_deinitialize(void *userdata, GDExtensionInitializationLevel p_level) {
    (void)userdata;
    if (g_has_orig_init && g_orig_init.deinitialize) {
        g_orig_init.deinitialize(g_orig_init.userdata, p_level);
    }
}

/* ---- GDExtension Entrypoint ---- */

__attribute__((visibility("default"))) GDExtensionBool sentry_gdextension_init(
    GDExtensionInterfaceGetProcAddress p_get_proc_address,
    GDExtensionClassLibraryPtr p_library,
    GDExtensionInitialization *r_initialization
) {
    se_init_paths(1);
    se_log("DefiladeSE Native Bootstrap v1.1.1 (macOS Universal) initializing...");

    g_real_get_proc = p_get_proc_address;
    g_library = p_library;
    api_register_main_loop_callbacks =
        (fn_register_main_loop_callbacks)p_get_proc_address("register_main_loop_callbacks");

    /* Optionally chain original Sentry dylib (supports both libsentry_orig.macos.release.dylib and libsentry_orig.dylib) */
    char orig_path[SE_PATH_CAP];
    const char *orig_names[2] = {
        "libsentry_orig.macos.release.dylib",
        "libsentry_orig.dylib",
    };
    for (int i = 0; i < 2; i++) {
        snprintf(orig_path, sizeof(orig_path), "%s/%s", g_fw_dir, orig_names[i]);
        if (se_file_exists(orig_path)) {
            g_orig_sentry = dlopen(orig_path, RTLD_NOW | RTLD_LOCAL);
            if (g_orig_sentry) {
                se_log_fmt("Loaded original Sentry library: %s", orig_path);
                break;
            } else {
                const char *de = dlerror();
                se_log_fmt("WARNING: dlopen('%s') failed: %s", orig_path, de ? de : "unknown");
            }
        }
    }

    if (g_orig_sentry) {
        GDExtensionInitFunc orig_fn =
            (GDExtensionInitFunc)dlsym(g_orig_sentry, "sentry_gdextension_init");
        if (orig_fn) {
            memset(&g_orig_init, 0, sizeof(g_orig_init));
            GDExtensionBool ok = orig_fn(wrapped_get_proc_address, p_library, &g_orig_init);
            if (ok) {
                g_has_orig_init = 1;
                se_log("Original Sentry GDExtension initialized and chained cleanly.");
            } else {
                se_log("WARNING: Original Sentry returned false; continuing with DefiladeSE.");
            }
        } else {
            se_log("WARNING: sentry_gdextension_init not found in original Sentry dylib.");
        }
    } else {
        se_log("NOTE: No libsentry_orig dylib found in Frameworks; running DefiladeSE standalone.");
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
