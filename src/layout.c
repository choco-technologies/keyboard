#include "dmod.h"
#include "dmini.h"
#include "private.h"
#include <errno.h>
#include <string.h>

/*
 * The file of a layout (docs/layout.md):
 *
 *   [keyboard]
 *   name=en
 *   slots=33                    ; the slots of every layer (the keys of the view, in its order)
 *   layers=abc, ABC, 123        ; the first one is shown first
 *
 *   [abc]
 *   shift=ABC                   ; the layer of the same keys with shift (and `ABC` is its base)
 *   k0=q|key:Q                  ; a slot: <label>|<action>
 *   k19=Shift|shift
 *   k28=?123|layer:123
 *
 * A label is the text of the key (UTF-8), or U+XXXX for a character the file cannot hold (a comment sign, a space, a bar).
 * An action: key:<key>[+shift][+ctrl][+alt] (a key by name or HID usage, the modifiers are held while it is down), shift,
 * layer:<name>, close.
 */

#define SLOT_KEY_FORMAT     "k%u"

void kb_layout_clear(kb_layout_t* layout)
{
    for (unsigned i = 0; i < KB_LAYERS_MAX; i++)
    {
        Dmod_Free(layout->layers[i].slots);
        layout->layers[i].slots = NULL;
    }
    memset(layout, 0, sizeof(*layout));
}

static const char* skip_blanks(const char* text)
{
    while (*text == ' ' || *text == '\t')
        text++;
    return text;
}

/* [from, to) without the blanks around it */
static size_t trimmed(const char* from, const char* to, const char** start)
{
    from = skip_blanks(from);
    while (to > from && (to[-1] == ' ' || to[-1] == '\t'))
        to--;
    *start = from;
    return (size_t)(to - from);
}

static size_t utf8_encode(uint32_t cp, char* out)
{
    if (cp < 0x80u)
    {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800u)
    {
        out[0] = (char)(0xC0u | (cp >> 6));
        out[1] = (char)(0x80u | (cp & 0x3Fu));
        return 2;
    }
    if (cp < 0x10000u)
    {
        out[0] = (char)(0xE0u | (cp >> 12));
        out[1] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        out[2] = (char)(0x80u | (cp & 0x3Fu));
        return 3;
    }
    out[0] = (char)(0xF0u | (cp >> 18));
    out[1] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
    out[2] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
    out[3] = (char)(0x80u | (cp & 0x3Fu));
    return 4;
}

/* The label: the text as it is, or U+XXXX */
static bool parse_label(const char* text, size_t length, char* label)
{
    if (length >= 3u && text[0] == 'U' && text[1] == '+')
    {
        uint32_t cp = 0;
        for (size_t i = 2; i < length; i++)
        {
            char c = text[i];
            uint32_t digit = (c >= '0' && c <= '9') ? (uint32_t)(c - '0')
                           : (c >= 'a' && c <= 'f') ? (uint32_t)(c - 'a' + 10)
                           : (c >= 'A' && c <= 'F') ? (uint32_t)(c - 'A' + 10) : 16u;
            if (digit > 15u || cp > 0x10FFFu)
                return false;
            cp = cp * 16u + digit;
        }
        if (cp == 0u || cp > 0x10FFFFu)
            return false;
        label[utf8_encode(cp, label)] = '\0';
        return true;
    }
    if (length >= LIBKEYBOARD_LABEL_MAX)
        return false;
    memcpy(label, text, length);
    label[length] = '\0';
    return true;
}

/* key:Q+shift: the modifiers and the key, split by '+' */
static bool parse_key_action(const char* text, size_t length, kb_slot_t* slot)
{
    bool have_key = false;
    const char* end = text + length;
    while (text < end)
    {
        const char* plus = text;
        while (plus < end && *plus != '+')
            plus++;
        size_t n = (size_t)(plus - text);
        if (n == 5u && strncmp(text, "shift", 5) == 0)
            slot->mods |= KB_MOD_SHIFT;
        else if (n == 4u && strncmp(text, "ctrl", 4) == 0)
            slot->mods |= KB_MOD_CTRL;
        else if (n == 3u && strncmp(text, "alt", 3) == 0)
            slot->mods |= KB_MOD_ALT;
        else if (!have_key && kb_key_code(text, n, &slot->code))
            have_key = true;
        else
            return false;
        text = plus + 1;
    }
    slot->action = KB_ACTION_KEY;
    return have_key;
}

static int find_layer(const kb_layout_t* layout, const char* name, size_t length)
{
    for (unsigned i = 0; i < layout->layer_count; i++)
    {
        if (strlen(layout->layers[i].name) == length && strncmp(layout->layers[i].name, name, length) == 0)
            return (int)i;
    }
    return -1;
}

/* <label>|<action> */
static bool parse_slot(const kb_layout_t* layout, const char* value, kb_slot_t* slot)
{
    const char* start = NULL;
    size_t length = strlen(value);
    const char* bar = value + length;
    while (bar > value && bar[-1] != '|')
        bar--;
    if (bar == value)
        return false;
    size_t label_length = trimmed(value, bar - 1, &start);
    if (!parse_label(start, label_length, slot->label))
        return false;
    size_t action_length = trimmed(bar, value + length, &start);
    if (action_length > 4u && strncmp(start, "key:", 4) == 0)
        return parse_key_action(start + 4, action_length - 4u, slot);
    if (action_length == 5u && strncmp(start, "shift", 5) == 0)
    {
        slot->action = KB_ACTION_SHIFT;
        return true;
    }
    if (action_length == 5u && strncmp(start, "close", 5) == 0)
    {
        slot->action = KB_ACTION_CLOSE;
        return true;
    }
    if (action_length > 6u && strncmp(start, "layer:", 6) == 0)
    {
        int target = find_layer(layout, start + 6, action_length - 6u);
        if (target < 0)
            return false;
        slot->action = KB_ACTION_LAYER;
        slot->layer = (uint8_t)target;
        return true;
    }
    return false;
}

static int load_layer(kb_layout_t* layout, dmini_context_t ini, unsigned index)
{
    kb_layer_t* layer = &layout->layers[index];
    layer->slots = Dmod_Malloc(sizeof(kb_slot_t) * layout->slot_count);
    if (layer->slots == NULL)
        return -ENOMEM;
    memset(layer->slots, 0, sizeof(kb_slot_t) * layout->slot_count);
    for (unsigned i = 0; i < layout->slot_count; i++)
    {
        char key[8];
        Dmod_SnPrintf(key, sizeof(key), SLOT_KEY_FORMAT, i);
        const char* value = dmini_get_string(ini, layer->name, key, "");
        if (value[0] != '\0' && !parse_slot(layout, value, &layer->slots[i]))
        {
            DMOD_LOG_ERROR("libkeyboard: layer %s, %s=%s: not a slot\n", layer->name, key, value);
            return -EINVAL;
        }
    }
    return 0;
}

/* layers=abc, ABC: the names, so that the slots can point at each other */
static int load_names(kb_layout_t* layout, const char* list)
{
    const char* end = list + strlen(list);
    while (list < end)
    {
        const char* comma = list;
        while (comma < end && *comma != ',')
            comma++;
        const char* start = NULL;
        size_t n = trimmed(list, comma, &start);
        if (n == 0u || n >= LIBKEYBOARD_NAME_MAX || layout->layer_count >= KB_LAYERS_MAX)
            return -EINVAL;
        memcpy(layout->layers[layout->layer_count].name, start, n);
        layout->layers[layout->layer_count].shifted = -1;
        layout->layers[layout->layer_count].base = -1;
        layout->layer_count++;
        list = comma + 1;
    }
    return (layout->layer_count > 0u) ? 0 : -EINVAL;
}

/* shift=<layer> of a layer: its twin with shift */
static int link_shifted(kb_layout_t* layout, dmini_context_t ini)
{
    for (unsigned i = 0; i < layout->layer_count; i++)
    {
        const char* twin = dmini_get_string(ini, layout->layers[i].name, "shift", "");
        if (twin[0] == '\0')
            continue;
        int target = find_layer(layout, twin, strlen(twin));
        if (target < 0 || (unsigned)target == i)
            return -EINVAL;
        layout->layers[i].shifted = (int8_t)target;
        layout->layers[target].base = (int8_t)i;
    }
    return 0;
}

static int build(kb_layout_t* layout, dmini_context_t ini)
{
    const char* name = dmini_get_string(ini, "keyboard", "name", "");
    int slots = dmini_get_int(ini, "keyboard", "slots", 0);
    if (name[0] == '\0' || strlen(name) >= LIBKEYBOARD_NAME_MAX || slots <= 0 || (unsigned)slots > KB_SLOTS_MAX)
        return -EINVAL;
    memcpy(layout->name, name, strlen(name) + 1u);
    layout->slot_count = (uint8_t)slots;
    int ret = load_names(layout, dmini_get_string(ini, "keyboard", "layers", ""));
    if (ret == 0)
        ret = link_shifted(layout, ini);
    for (unsigned i = 0; ret == 0 && i < layout->layer_count; i++)
        ret = load_layer(layout, ini, i);
    return ret;
}

int kb_layout_load(kb_layout_t* layout, const char* path)
{
    dmini_context_t ini = dmini_create();
    if (ini == NULL)
        return -ENOMEM;
    int ret = dmini_parse_file(ini, path);
    if (ret != 0)
    {
        dmini_destroy(ini);
        return -ENOENT;
    }
    ret = build(layout, ini);               /* (into an empty layout: the caller's old one stays when this fails) */
    dmini_destroy(ini);
    if (ret != 0)
        kb_layout_clear(layout);
    return ret;
}
