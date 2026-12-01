#ifndef LIBKEYBOARD_PRIVATE_H
#define LIBKEYBOARD_PRIVATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "libkeyboard.h"

#define KB_MAGIC            0x4B424431u     /* "KBD1" */
#define KB_LAYERS_MAX       8u
#define KB_SLOTS_MAX        40u
#define KB_HELD_MAX         4u              /* Keys held at the same moment: fingers */

/** What a slot of a layer does when it is touched */
typedef enum
{
    KB_ACTION_NONE = 0,                     /**< Nothing: an empty slot */
    KB_ACTION_KEY,                          /**< Gives a key (a code, with the modifiers held for it) */
    KB_ACTION_SHIFT,                        /**< Shift: the next letter, or the letters (a second touch) */
    KB_ACTION_LAYER,                        /**< Another layer */
    KB_ACTION_CLOSE,                        /**< The user is done: the keyboard asks to be closed */
} kb_action_t;

#define KB_MOD_SHIFT        (1u << 0)
#define KB_MOD_CTRL         (1u << 1)
#define KB_MOD_ALT          (1u << 2)

typedef struct
{
    char        label[LIBKEYBOARD_LABEL_MAX];
    uint8_t     action;                     /**< kb_action_t */
    uint8_t     mods;                       /**< KB_MOD_*, for a key */
    uint16_t    code;                       /**< A USB HID usage, for a key */
    uint8_t     layer;                      /**< The layer it goes to, for a layer */
} kb_slot_t;

typedef struct
{
    char        name[LIBKEYBOARD_NAME_MAX];
    int8_t      shifted;                    /**< The layer of the same keys with shift (-1: none) */
    int8_t      base;                       /**< The layer this one is the shifted one of (-1: it is not) */
    kb_slot_t*  slots;                      /**< `slot_count` of the layout */
} kb_layer_t;

typedef struct
{
    char        name[LIBKEYBOARD_NAME_MAX];
    uint8_t     slot_count;
    uint8_t     layer_count;
    kb_layer_t  layers[KB_LAYERS_MAX];
} kb_layout_t;

/** A key that is down: what to let go of */
typedef struct
{
    bool        used;
    uint8_t     slot;
    uint8_t     mods;
    uint16_t    code;
} kb_held_t;

struct libkeyboard
{
    uint32_t                magic;
    libkeyboard_sink_t      sink;
    kb_layout_t             layout;                         /**< layer_count 0: none loaded */
    uint8_t                 layer;                          /**< The layer shown */
    bool                    oneshot;                        /**< Shift is for the next key only */
    bool                    locked;                         /**< Shift stays (caps) */
    bool                    close_requested;
    uint32_t                generation;
    kb_held_t               held[KB_HELD_MAX];
};

/* keys.c */
bool kb_key_code(const char* text, size_t length, uint16_t* code);

/* layout.c */
void kb_layout_clear(kb_layout_t* layout);
/** Into an empty layout (zeroed): it stays empty when this fails */
int  kb_layout_load(kb_layout_t* layout, const char* path);

/* engine.c */
int  kb_engine_press(struct libkeyboard* kb, unsigned slot);
int  kb_engine_release(struct libkeyboard* kb, unsigned slot);
void kb_engine_release_all(struct libkeyboard* kb);
void kb_engine_reset(struct libkeyboard* kb);

/* libkeyboard.c */
struct libkeyboard* kb_create(const libkeyboard_sink_t* sink);
void kb_destroy(struct libkeyboard* kb);

/* input.c */
libkeyboard_t kb_input_create(const char* display);

#endif
