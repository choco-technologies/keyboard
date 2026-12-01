# libkeyboard API

`#include "libkeyboard.h"`. A keyboard is created with a *sink* - where the key events go - and a layout; the application tells it
which slot is touched. All functions return 0 or a negative errno.

| function | |
|---|---|
| `libkeyboard_create(sink)` / `libkeyboard_create_for_display(display)` | a keyboard that posts to the sink / to a libinput feed of the group of the display |
| `libkeyboard_destroy(kb)` | releases the keys held, ends the sink |
| `libkeyboard_load(kb, path)` / `libkeyboard_load_named(kb, name)` | a layout from a file / from `<cfg>/keyboards/<name>.ini` (`NULL`: the language of libinput, fallback `en`). A bad file leaves the old layout |
| `libkeyboard_layout_name`, `_layer_name`, `_slot_count`, `_shift_locked` | the state |
| `libkeyboard_generation(kb)` | changes with every layer change - the labels have to be read again |
| `libkeyboard_label(kb, slot, buf, size)` | what is on the key now (`-ERANGE` when it does not fit) |
| `libkeyboard_press` / `_release` / `_tap(kb, slot)` | a touch of a slot: down / up / both |
| `libkeyboard_take_close(kb)` | true once after a `close` key |

The sink: `{ int (*post)(void* context, uint16_t code, bool down); void (*end)(void* context); void* context; }` - `code` is a HID usage
(`0x04` = A, `0xE1` = left shift).
