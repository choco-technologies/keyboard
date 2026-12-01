#!/usr/bin/env python3
"""Generates screens/480x800/index.html: the keyboard strip for a color screen (480 x 700: the rent of an application, the keys at the bottom).

The geometry is fixed here (34 slots in 4 rows, see docs/layout.md), what is on the keys is not: the application sets the properties
"l0" ... "l33" (the labels of the layer that is shown) and is told of a touch by the event "tap" (the value is the number of the slot).
Run it from apps/keyboard: python3 scripts/gen_page.py > screens/480x800/index.html
"""
import glob
import re

W, H = 480, 700
KBH = 300                           # the height of the keys
M, G = 8, 8
KH = (KBH - 2 * M - 3 * G) // 4
TOP = H - KBH

# (slot, width in units) of every row - a unit is the width of a letter key
ROWS = [
    [(i, 1.0) for i in range(0, 10)],
    [(i, 1.0) for i in range(10, 19)],
    [(19, 1.5)] + [(i, 1.0) for i in range(20, 27)] + [(27, 1.5)],
    [(28, 1.5), (29, 1.0), (30, 4.0), (31, 1.0), (32, 1.5), (33, 1.0)],
]
KIND = {19: "f", 27: "f", 28: "f", 32: "e", 33: "f"}

# every character that a layout may put on a key (the font of the view has only the characters of the page and of its scripts)
chars = set(" abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")
for path in glob.glob("../../configs/keyboards/*.ini"):
    for m in re.finditer(r"^k\d+=([^|\n]*)\|", open(path, encoding="utf-8").read(), re.M):
        label = re.sub(r"U\+([0-9A-Fa-f]{4,6})", lambda u: chr(int(u.group(1), 16)), m.group(1))
        chars.update(label)

keys, handlers, props = [], [], []
for r, row in enumerate(ROWS):
    units = sum(w for _, w in row)
    avail = W - 2 * M - (len(row) - 1) * G
    unit = avail / units
    x = float(M)
    y = TOP + M + r * (KH + G)
    for slot, w in row:
        kw = int(round(unit * w))
        kind = KIND.get(slot, "k")
        keys.append('<button class="key %s" id="b%d" style="left:%dpx;top:%dpx;width:%dpx"><span class="lab" id="t%d" style="width:%dpx"></span></button>'
                    % (kind, slot, int(round(x)), y, kw, slot, kw))
        handlers.append("$('b%d').onclick=()=>dmod.emit('tap',%d);" % (slot, slot))
        props.append("dmod.prop('l%d','');dmod.onchange('l%d',()=>{$('t%d').innerText=dmod.get('l%d');});" % (slot, slot, slot, slot))
        x += unit * w + G

CSS = """
*{box-sizing:border-box}
body{margin:0;background:#10131d;color:#fff;font:16px Inter,sans-serif}
button{font:inherit;color:inherit;border:0;background:none}
#kb{width:%(W)dpx;height:%(H)dpx;position:relative;overflow:hidden;background:#141a2e}
#pad{position:absolute;left:0;top:%(TOP)dpx;width:%(W)dpx;height:%(KBH)dpx;background:#1a2138}
#text{position:absolute;left:24px;top:48px;width:432px;height:44px;text-align:left;font-size:28px;font-weight:600;line-height:44px;color:#e6e9ff}
.key{position:absolute;height:%(KH)dpx;border-radius:12px;font-size:28px;font-weight:600}
.lab{position:absolute;left:0;top:0;height:%(KH)dpx;text-align:center;line-height:%(KH)dpx}
.k{background:#323c5e}
.f{background:#242c49;color:#b9c5e8}
.e{background:linear-gradient(135deg,#7b8cff,#a479c4);color:#fff}
""" % dict(W=W, H=H, KH=KH, TOP=TOP, KBH=KBH)

JS = """
const $=id=>document.getElementById(id);
const CHARS=@CHARS@;
dmod.prop('text','');dmod.onchange('text',()=>{$('text').innerText=dmod.get('text');});
@PROPS@
@HANDLERS@
""".replace("@CHARS@", repr("".join(sorted(chars)))).replace("@PROPS@", "\n".join(props)).replace("@HANDLERS@", "\n".join(handlers))

print('<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>Keyboard</title>'
      '<link rel="stylesheet" href="../../assets/fonts/inter.css"><style>%s</style></head><body>' % CSS)
print('<div id="kb"><div id="pad"></div><div id="text"></div>')
print("\n".join(keys))
print('</div><script src="../../assets/dmod.js"></script><script>%s</script></body></html>' % JS)
