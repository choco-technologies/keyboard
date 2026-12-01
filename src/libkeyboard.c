#define DMOD_ENABLE_REGISTRATION ON
#include "dmod.h"
#include "libinput.h"
#include "private.h"
#include <errno.h>
#include <string.h>

#define CFG_DIR_DEFAULT     "/cfg"
#define CFG_DIR_EXT         "/ext/cfg"
#define CFG_DIR_ENV         "LIBKEYBOARD_CFG_DIR"
#define DEFAULT_LAYOUT      "en"

static bool valid(const struct libkeyboard* kb)
{
    return kb != NULL && kb->magic == KB_MAGIC;
}

struct libkeyboard* kb_create(const libkeyboard_sink_t* sink)
{
    if (sink == NULL || sink->post == NULL)
        return NULL;
    struct libkeyboard* kb = Dmod_Malloc(sizeof(*kb));
    if (kb == NULL)
        return NULL;
    memset(kb, 0, sizeof(*kb));
    kb->magic = KB_MAGIC;
    kb->sink = *sink;
    return kb;
}

void kb_destroy(struct libkeyboard* kb)
{
    if (!valid(kb))
        return;
    kb_engine_release_all(kb);
    if (kb->sink.end != NULL)
        kb->sink.end(kb->sink.context);
    kb_layout_clear(&kb->layout);
    kb->magic = 0;
    Dmod_Free(kb);
}

/* A name of the string into the buffer, or -ERANGE */
static int copy_out(const char* text, char* out, size_t size)
{
    size_t n = strlen(text);
    if (out == NULL || n >= size)
        return -ERANGE;
    memcpy(out, text, n + 1u);
    return 0;
}

dmod_libkeyboard_api_declaration(1.0, libkeyboard_t, _create, ( const libkeyboard_sink_t* sink ))
{
    return kb_create(sink);
}

dmod_libkeyboard_api_declaration(1.0, libkeyboard_t, _create_for_node, ( const char* path ))
{
    return kb_input_create(path);
}

dmod_libkeyboard_api_declaration(1.0, void, _destroy, ( libkeyboard_t kb ))
{
    kb_destroy(kb);
}

dmod_libkeyboard_api_declaration(1.0, int, _load, ( libkeyboard_t kb, const char* path ))
{
    if (!valid(kb) || path == NULL)
        return -EINVAL;
    kb_layout_t loaded;
    memset(&loaded, 0, sizeof(loaded));
    int ret = kb_layout_load(&loaded, path);
    if (ret != 0)
        return ret;
    kb_engine_release_all(kb);
    kb_layout_clear(&kb->layout);
    kb->layout = loaded;
    kb_engine_reset(kb);
    return 0;
}

/* The language of libinput when no name is given */
static void default_name(char* name, size_t size)
{
    if (libinput_keymap_language(name, size) != 0 || name[0] == '\0')
        Dmod_SnPrintf(name, size, "%s", DEFAULT_LAYOUT);
}

/* The layout of a name in one cfg directory: where the installer puts the files of a module (<root>/keyboards/libkeyboard/<name>.ini,
   the module's own directory, as the keymaps of libinput are), else directly in <root>/keyboards/<name>.ini */
static int load_path(libkeyboard_t kb, const char* root, const char* dir, const char* name)
{
    size_t size = strlen(root) + strlen(dir) + strlen(name) + 16u;
    char* path = Dmod_Malloc(size);
    if (path == NULL)
        return -ENOMEM;
    Dmod_SnPrintf(path, size, "%s/keyboards/%s%s.ini", root, dir, name);
    int ret = libkeyboard_load(kb, path);
    Dmod_Free(path);
    return ret;
}

static int load_from(libkeyboard_t kb, const char* root, const char* name)
{
    int ret = load_path(kb, root, "libkeyboard/", name);
    return (ret == -ENOENT) ? load_path(kb, root, "", name) : ret;
}

/* The cfg directory of the environment, or else the one of the system and the one of the external flash (where it is not read-only) */
static int load_from_cfg(libkeyboard_t kb, const char* name)
{
    const char* env = Dmod_GetEnv(CFG_DIR_ENV);
    if (env != NULL && env[0] != '\0')
        return load_from(kb, env, name);
    int ret = load_from(kb, CFG_DIR_DEFAULT, name);
    return (ret == -ENOENT) ? load_from(kb, CFG_DIR_EXT, name) : ret;
}

dmod_libkeyboard_api_declaration(1.0, int, _load_named, ( libkeyboard_t kb, const char* name ))
{
    char language[LIBINPUT_LANGUAGE_MAX];
    if (name == NULL || name[0] == '\0')
    {
        default_name(language, sizeof(language));
        name = language;
    }
    int ret = load_from_cfg(kb, name);
    if (ret == -ENOENT && strcmp(name, DEFAULT_LAYOUT) != 0)
    {
        DMOD_LOG_WARN("libkeyboard: no layout %s, the English one\n", name);
        ret = load_from_cfg(kb, DEFAULT_LAYOUT);
    }
    return ret;
}

dmod_libkeyboard_api_declaration(1.0, int, _layout_name, ( libkeyboard_t kb, char* name, size_t size ))
{
    return valid(kb) ? copy_out(kb->layout.name, name, size) : -EINVAL;
}

dmod_libkeyboard_api_declaration(1.0, unsigned, _slot_count, ( libkeyboard_t kb ))
{
    return valid(kb) ? kb->layout.slot_count : 0u;
}

dmod_libkeyboard_api_declaration(1.0, uint32_t, _generation, ( libkeyboard_t kb ))
{
    return valid(kb) ? kb->generation : 0u;
}

dmod_libkeyboard_api_declaration(1.0, int, _layer_name, ( libkeyboard_t kb, char* name, size_t size ))
{
    if (!valid(kb) || kb->layout.layer_count == 0u)
        return -EINVAL;
    return copy_out(kb->layout.layers[kb->layer].name, name, size);
}

dmod_libkeyboard_api_declaration(1.0, bool, _shift_locked, ( libkeyboard_t kb ))
{
    return valid(kb) && kb->locked;
}

dmod_libkeyboard_api_declaration(1.0, int, _label, ( libkeyboard_t kb, unsigned slot, char* label, size_t size ))
{
    if (!valid(kb) || kb->layout.layer_count == 0u || slot >= kb->layout.slot_count)
        return -EINVAL;
    return copy_out(kb->layout.layers[kb->layer].slots[slot].label, label, size);
}

dmod_libkeyboard_api_declaration(1.0, int, _press, ( libkeyboard_t kb, unsigned slot ))
{
    return valid(kb) ? kb_engine_press(kb, slot) : -EINVAL;
}

dmod_libkeyboard_api_declaration(1.0, int, _release, ( libkeyboard_t kb, unsigned slot ))
{
    return valid(kb) ? kb_engine_release(kb, slot) : -EINVAL;
}

dmod_libkeyboard_api_declaration(1.0, int, _tap, ( libkeyboard_t kb, unsigned slot ))
{
    if (!valid(kb))
        return -EINVAL;
    int ret = kb_engine_press(kb, slot);
    if (ret == 0)
        ret = kb_engine_release(kb, slot);
    return ret;
}

dmod_libkeyboard_api_declaration(1.0, bool, _take_close, ( libkeyboard_t kb ))
{
    if (!valid(kb) || !kb->close_requested)
        return false;
    kb->close_requested = false;
    return true;
}

/* The library keeps no state of its own: everything is in the keyboards that are created */
int dmod_init(const Dmod_Config_t* Config)
{
    (void)Config;
    return 0;
}

int dmod_deinit(void)
{
    return 0;
}
