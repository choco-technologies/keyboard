#include "dmod.h"
#include "private.h"
#include <errno.h>
#include <string.h>

/* The keys a modifier is held with (USB HID usages of the left side) */
#define CODE_LEFT_CTRL      0xE0u
#define CODE_LEFT_SHIFT     0xE1u
#define CODE_LEFT_ALT       0xE2u

typedef struct
{
    uint8_t     mod;
    uint16_t    code;
} mod_key_t;

static const mod_key_t MOD_KEYS[] =
{
    { KB_MOD_SHIFT, CODE_LEFT_SHIFT },
    { KB_MOD_CTRL,  CODE_LEFT_CTRL },
    { KB_MOD_ALT,   CODE_LEFT_ALT },
};

#define MOD_KEY_COUNT   (sizeof(MOD_KEYS) / sizeof(MOD_KEYS[0]))

static int post(struct libkeyboard* kb, uint16_t code, bool down)
{
    if (kb->sink.post == NULL)
        return -ENODEV;
    return kb->sink.post(kb->sink.context, code, down);
}

static void set_layer(struct libkeyboard* kb, unsigned layer, bool oneshot, bool locked)
{
    kb->layer = (uint8_t)layer;
    kb->oneshot = oneshot;
    kb->locked = locked;
    kb->generation++;
}

void kb_engine_reset(struct libkeyboard* kb)
{
    set_layer(kb, 0, false, false);
    kb->close_requested = false;
}

/* Shift: from a layer that has a twin with shift into it, for one key; from that twin once more: locked; and then back */
static void press_shift(struct libkeyboard* kb)
{
    const kb_layer_t* layer = &kb->layout.layers[kb->layer];
    if (layer->shifted >= 0)
        set_layer(kb, (unsigned)layer->shifted, true, false);
    else if (layer->base >= 0 && kb->oneshot && !kb->locked)
        set_layer(kb, kb->layer, false, true);
    else if (layer->base >= 0)
        set_layer(kb, (unsigned)layer->base, false, false);
}

static kb_held_t* free_held(struct libkeyboard* kb)
{
    for (unsigned i = 0; i < KB_HELD_MAX; i++)
    {
        if (!kb->held[i].used)
            return &kb->held[i];
    }
    return NULL;
}

static kb_held_t* held_of(struct libkeyboard* kb, unsigned slot)
{
    for (unsigned i = 0; i < KB_HELD_MAX; i++)
    {
        if (kb->held[i].used && kb->held[i].slot == slot)
            return &kb->held[i];
    }
    return NULL;
}

/* The modifiers go down first, then the key: a keyboard does the same when they are held for it */
static int press_key(struct libkeyboard* kb, unsigned slot, const kb_slot_t* s)
{
    kb_held_t* held = free_held(kb);
    if (held == NULL)
        return -EBUSY;
    int ret = 0;
    for (unsigned i = 0; ret == 0 && i < MOD_KEY_COUNT; i++)
    {
        if ((s->mods & MOD_KEYS[i].mod) != 0u)
            ret = post(kb, MOD_KEYS[i].code, true);
    }
    if (ret == 0)
        ret = post(kb, s->code, true);
    held->used = true;                      /* (what went down is let go of, even when something after it failed) */
    held->slot = (uint8_t)slot;
    held->mods = s->mods;
    held->code = s->code;
    return ret;
}

int kb_engine_press(struct libkeyboard* kb, unsigned slot)
{
    if (kb->layout.layer_count == 0u || slot >= kb->layout.slot_count)
        return -EINVAL;
    const kb_slot_t* s = &kb->layout.layers[kb->layer].slots[slot];
    switch (s->action)
    {
        case KB_ACTION_KEY:
            return press_key(kb, slot, s);
        case KB_ACTION_SHIFT:
            press_shift(kb);
            return 0;
        case KB_ACTION_LAYER:
            set_layer(kb, s->layer, false, false);
            return 0;
        case KB_ACTION_CLOSE:
            kb->close_requested = true;
            kb->generation++;
            return 0;
        default:
            return 0;
    }
}

static int let_go(struct libkeyboard* kb, kb_held_t* held)
{
    int ret = post(kb, held->code, false);
    for (unsigned i = MOD_KEY_COUNT; i > 0u; i--)
    {
        if ((held->mods & MOD_KEYS[i - 1u].mod) != 0u)
        {
            int up = post(kb, MOD_KEYS[i - 1u].code, false);
            ret = (ret != 0) ? ret : up;
        }
    }
    held->used = false;
    return ret;
}

/* A letter after shift for one key: the keys are the base layer's again */
int kb_engine_release(struct libkeyboard* kb, unsigned slot)
{
    kb_held_t* held = held_of(kb, slot);
    if (held == NULL)
        return 0;
    int ret = let_go(kb, held);
    if (kb->oneshot)
        set_layer(kb, (unsigned)kb->layout.layers[kb->layer].base, false, false);
    return ret;
}

void kb_engine_release_all(struct libkeyboard* kb)
{
    for (unsigned i = 0; i < KB_HELD_MAX; i++)
    {
        if (kb->held[i].used)
            (void)let_go(kb, &kb->held[i]);
    }
}
