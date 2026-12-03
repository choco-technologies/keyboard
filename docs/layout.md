# Layout files

`<cfg>/keyboards/libkeyboard/<name>.ini` (where the installer puts the files of the module; else `<cfg>/keyboards/<name>.ini`) - `<cfg>` is `/cfg` or the directory in the environment variable `LIBKEYBOARD_CFG_DIR`.

```ini
[keyboard]
name   = en
slots  = 34              ; the number of slots (keys of the view), at most 40
layers = abc,ABC,123,sym ; at most 8; the first one is shown at the start

[abc]
shift = ABC              ; the layer that the key `shift` goes to (and back from)
k0  = q|key:Q            ; k<slot> = <label>|<action>
k19 = U+21E7|shift
k28 = ?123|layer:123
k33 = U+2304|close

[ABC]
shift = abc
k0  = Q|key:Q+shift
```

- `label`: what is written on the key, up to 11 bytes of UTF-8. Characters that the ini format cannot hold (`=`, `;`, `|`, `[`) and
  symbols are written as `U+XXXX`.
- `action`:
  - `key:<KEY>[+shift][+ctrl][+alt]` - a key (`A`..`Z`, `0`..`9`, `ENTER`, `ESCAPE`, `BACKSPACE`, `TAB`, `SPACE`, `MINUS`, `EQUAL`,
    `LBRACKET`, `RBRACKET`, `BACKSLASH`, `SEMICOLON`, `APOSTROPHE`, `GRAVE`, `COMMA`, `DOT`, `SLASH`, `DELETE`, the arrows, or `0xNN` of the
    HID usage table), with the modifiers that go with it;
  - `shift` - one-shot shift / caps lock (see [architecture.md](architecture.md));
  - `layer:<name>` - switch to a layer;
  - `close` - ask the application to close the keyboard;
  - empty - no action (the slot stays empty).
- A file that is wrong (an unknown layer, a missing slot count) is refused with `-EINVAL` and the layout that was there stays.

The slots of the page of the application (`apps/keyboard`) are: 0-9 the first row, 10-18 the second, 19 shift, 20-26 letters, 27
backspace, 28 the layer key, 29 comma, 30 space, 31 dot, 32 enter, 33 close. A layout for another page has its own slot count.
