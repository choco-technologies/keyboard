#ifndef LIBKEYBOARD_H
#define LIBKEYBOARD_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "dmod_types.h"
#include "libkeyboard_defs.h"

/*
 * libkeyboard - the keyboard on the screen: what a touch of a key does.
 *
 *   view (the keys to touch) --slot--> libkeyboard --keys--> a sink = libinput --> dmview --> the application
 *
 * The keyboard of the screen is an input device like a keyboard of keys: what it types are the keys (USB HID usages, down and up,
 * with the modifiers held for them) and they go into libinput - the one place where the inputs of the system come together -
 * tagged with the group of the display they are shown on. From there on they are the same as the keys of a keyboard: the keymap and
 * the language of libinput turn them into characters, dmview hands them to the application that has the focus ("char", "key"
 * events), and no application needs to know that there is a keyboard on the screen.
 *
 * libkeyboard keeps the layout (the layers of a keyboard: letters, shifted letters, digits, symbols, the letters of a language),
 * what layer is shown and what shift is doing, and nothing of the looks: a view draws the slots and tells which one was touched; it
 * asks what to write on them (libkeyboard_label()) when the generation changes. The same layout therefore serves any view of any size.
 * docs/layout.md describes the file of a layout, docs/architecture.md the rest.
 */

/** The longest label of a slot (UTF-8), with the terminator. */
#define LIBKEYBOARD_LABEL_MAX       12u

/** The longest name of a layout or a layer, with the terminator. */
#define LIBKEYBOARD_NAME_MAX        16u

/** The keyboard. */
typedef struct libkeyboard* libkeyboard_t;

/** Where the keys go: `code` is a USB HID usage, `down` false is the key let go. Returns 0, or a negative errno. */
typedef int (*libkeyboard_post_t)(void* context, uint16_t code, bool down);

/** Ends a sink: called with its context when the keyboard is destroyed (NULL: nothing to end). */
typedef void (*libkeyboard_end_t)(void* context);

typedef struct
{
    libkeyboard_post_t  post;
    libkeyboard_end_t   end;
    void*               context;
} libkeyboard_sink_t;

/**
 * A keyboard that gives its keys to `sink` (what is copied; its context belongs to the sink). No layout yet: libkeyboard_load().
 * NULL when there is no memory or no sink.
 */
dmod_libkeyboard_api(1.0, libkeyboard_t, _create, ( const libkeyboard_sink_t* sink ));

/**
 * A keyboard on the display `display` (its name in /dev, "dmlcdtft0"; the name of a rent, "dmlcdtft0/5", is the display of it):
 * its keys go into libinput as the keys of a keyboard of that display - dmview of the display hands them to its application.
 * NULL when there is no such display, no libinput or no memory.
 */
dmod_libkeyboard_api(1.0, libkeyboard_t, _create_for_display, ( const char* display ));

/** Lets go of the keys that are down, ends the sink. Safe with NULL. */
dmod_libkeyboard_api(1.0, void, _destroy, ( libkeyboard_t kb ));

/* ---- The layout ---------------------------------------------------------------------------------------------------------- */

/**
 * The layout of a file (docs/layout.md). The first layer is shown. -ENOENT: no such file, -EINVAL: it is not a layout (the old one
 * stays). The keys that are down are let go of.
 */
dmod_libkeyboard_api(1.0, int, _load, ( libkeyboard_t kb, const char* path ));

/**
 * The layout of a name: <cfg>/keyboards/<name>.ini; <cfg> is /cfg, or the environment variable LIBKEYBOARD_CFG_DIR (a host without
 * /cfg, the tests). "" and NULL: the language of libinput (libinput_keymap_language()), "en" without one.
 */
dmod_libkeyboard_api(1.0, int, _load_named, ( libkeyboard_t kb, const char* name ));

/** The name of the layout into `name` (`size` bytes, LIBKEYBOARD_NAME_MAX are enough); "" when none is loaded. -ERANGE: it does not fit. */
dmod_libkeyboard_api(1.0, int, _layout_name, ( libkeyboard_t kb, char* name, size_t size ));

/** How many slots a layer has (the keys of the view, in its order): 0 without a layout. */
dmod_libkeyboard_api(1.0, unsigned, _slot_count, ( libkeyboard_t kb ));

/* ---- What to show ------------------------------------------------------------------------------------------------------------ */

/** Changes whenever the labels may be other than they were: a layer was switched. A view asks for them again when it sees another value. */
dmod_libkeyboard_api(1.0, uint32_t, _generation, ( libkeyboard_t kb ));

/** The name of the layer shown into `name` (see _layout_name). */
dmod_libkeyboard_api(1.0, int, _layer_name, ( libkeyboard_t kb, char* name, size_t size ));

/** True while shift is locked (caps lock): a view may show it. */
dmod_libkeyboard_api(1.0, bool, _shift_locked, ( libkeyboard_t kb ));

/** What is written on a slot of the layer shown (UTF-8), "" for a slot that is empty. -EINVAL: no such slot, -ERANGE: it does not fit. */
dmod_libkeyboard_api(1.0, int, _label, ( libkeyboard_t kb, unsigned slot, char* label, size_t size ));

/* ---- What was touched ------------------------------------------------------------------------------------------------------------ */

/**
 * A slot went down: a key goes down (with its modifiers); shift and a layer change are done at once; a slot that is "close" asks for it.
 * -EINVAL: no such slot, -EBUSY: too many keys are down, other: what the sink said.
 */
dmod_libkeyboard_api(1.0, int, _press, ( libkeyboard_t kb, unsigned slot ));

/** The slot went up: the key is let go of (and a letter typed after shift for one key is over: the layer goes back). */
dmod_libkeyboard_api(1.0, int, _release, ( libkeyboard_t kb, unsigned slot ));

/** A touch that is a press and a release: all that a view that knows only a click needs. */
dmod_libkeyboard_api(1.0, int, _tap, ( libkeyboard_t kb, unsigned slot ));

/** True once after a slot of the action "close" was touched: the owner of the keyboard takes it off the screen. */
dmod_libkeyboard_api(1.0, bool, _take_close, ( libkeyboard_t kb ));

#endif // LIBKEYBOARD_H
