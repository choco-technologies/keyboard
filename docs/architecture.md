# Architecture

The on-screen keyboard is two modules of one repository:

| module | what it is |
|---|---|
| `libkeyboard` | the logic: layouts, layers, shift, the state of the keys held. It knows nothing about a screen or about a touch. |
| `keyboard` | an application with a view (the strip of keys). It draws, it is told which key was touched, it shows the labels the library says. |

```
 touch of a key  ──►  view (keyboard.dmv)  ──"tap" slot──►  keyboard (app)
                                                                │ libkeyboard_tap(kb, slot)
                                                                ▼
                                                          libkeyboard (engine)
                                                                │ post(code, down)   ◄── the sink
                                                                ▼
                         libinput feed of the display's group ──►  the application with the focus
```

## The keyboard is an input device

The keys do not go to a special channel. `libkeyboard` writes them to the node of a **virtual keyboard** - a device of the driver
[dmvinput](https://github.com/choco-technologies/dmvinput) (`/dev/dmvinput0`; `write(dmdrvi_key_event_t)`). From there the keys take the way of
the keys of any keyboard: `inputd@dmvinput0` (started by the rule of the class `input`) -> libinput (keymap, language) -> dmview, which gives the
events of the inputs of a group to the display of that group -> the application that has the focus. So:

- an application needs no support for the on-screen keyboard; there is no "show keyboard" API, no text field protocol;
- the hardware keyboard and the screen one work at the same time;
- the group of the device (its `friends_group` in the configuration of the board) decides which display the keys are for;
- the on-screen keyboard is one writer of the node; a remote keyboard or a test can be another.

The sink (`libkeyboard_sink_t`: `post`, `end`, `context`) is what the library posts to. `libkeyboard_create_for_node()` makes the one that
writes to a node; `libkeyboard_create()` takes any other (the tests use one that records).

## Layouts are data

A layout is an `.ini` file (`<cfg>/keyboards/<name>.ini`, see [layout.md](layout.md)): the layers of keys (`abc`, `ABC`, `123`,
`sym`, ...), for every slot a label and an action. Nothing about a layout is in the code: a new language, a numeric pad or a
terminal keyboard (`ctrl`, `esc`, arrows) is a file. The library picks the layout of the language that libinput has (`pl` → `pl.ini`)
and falls back to `en`.

## The engine

`slot` is the number of a key place: a layout has up to 40 slots, the view has a button for each. The engine is a small state
machine (`engine.c`):

- a key action posts the modifiers down, the key down; on release the key up, then the modifiers up (the order of a real keyboard);
- `shift` is *one-shot*: the next key is shifted and the layer goes back; a second touch **locks** it (caps), a third unlocks;
- `layer:<name>` switches the layer and resets shift; every change of the layer increments `libkeyboard_generation()`, which is how
  the application knows that the labels have to be sent again;
- `close` does not post anything: it sets a flag (`libkeyboard_take_close()`) for the application, because only it owns the rent;
- destroying the keyboard releases the keys that are held, so a key never stays down in the application with the focus.

Polish letters are `alt + letter` (what the `pl` language of libinput maps them from), so the layout needs no codepoints, the
keyboard sends keys only.

## The application

`keyboard` is a normal launcher application: it claims the display (or the rent it is given with `--display`), sets the properties
`l0 ... lN` (labels) and takes the event `tap` with the slot number. The page is generated (`apps/keyboard/scripts/gen_page.py`)
because the converter of pages has no loops over elements (every button has its own handler). The page is the geometry; what is on the
keys comes only from properties - so one page serves every layout.

## Limits and follow-ups

- Views have only click events (no press/release), so there is **no key repeat** and no long press yet; `libkeyboard_press()` and
  `libkeyboard_release()` are there for when the converter has them, `tap` is press + release.
- Showing and hiding on demand (when a text field gets the focus) needs the owner of the screen (phoneui) to rent a strip under the
  application and start `keyboard --display <strip>`; that is a change of phoneui, not of this repository.
- The layouts are not yet shipped by dmod-boot (it has `keymap=` and `layout=` tags, no `keyboard=` one): until then they come from the
  package of `libkeyboard` (`configs/keyboards/`).
