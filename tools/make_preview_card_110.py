"""The "what's new" card for Deshrouded 1.1.0: the Shroud Root Progress settings and the map.
Raw 2560x1600 shots in _release/deshrouded-110/raw: menu-progress (menu, the row pointed at), map-start (3 roots), map-all
(66 roots, by Count earlier roots)."""
import os
import sys
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, "make_nexus_images.py"), encoding="utf-8").read()
exec(src[: src.index("def wordmark")])
R = os.path.join(HERE, "..", "..", "_release", "deshrouded-110", "raw") + "/"
W, PAD, HEAD, CAP = 2400, 28, 150, 118
card_h = HEAD + 1010 + CAP + PAD + 520 + CAP + PAD + 70
card = Image.new("RGBA", (W, card_h), (18, 15, 13, 255))
d = ImageDraw.Draw(card)


def shot(name, box, size):
    return Image.open(R + name + ".png").convert("RGB").crop(box).resize(size, Image.LANCZOS).convert("RGBA")


def fit(text, f, room):
    if d.textlength(text, font=f) > room:
        print("TOO WIDE:", text, d.textlength(text, font=f), room)


def panel(x, y, art, title, sub):
    w, h = art.width, art.height + CAP
    card.paste(art, (x, y))
    d.text((x + 24, y + h - CAP + 12), title, font=font(True, 38), fill=HOT + (255,))
    d.text((x + 25, y + h - CAP + 66), sub, font=font(False, 26), fill=TXT + (255,))
    fit(title, font(True, 38), w - 48); fit(sub, font(False, 26), w - 48)
    d.rounded_rectangle((x - 2, y - 2, x + w + 1, y + h + 1), radius=6, outline=GOLD + (255,), width=4)


def label(im, x, y, text, size=32):
    f = font(True, size)
    o = Image.new("RGBA", im.size, (0, 0, 0, 0)); q = ImageDraw.Draw(o)
    q.rounded_rectangle((x, y, x + q.textlength(text, font=f) + size * 1.1, y + size * 1.6), radius=9, fill=BOX, outline=GOLD + (235,), width=2)
    q.text((x + size * .55, y + size * .2), text, font=f, fill=HOT + (255,))
    im.alpha_composite(o)


d.text((PAD + 6, 28), "DESHROUDED", font=font(True, 74), fill=HOT + (255,))
f = font(False, 52); t = "What's new in 1.1.0"
d.text((W - PAD - 6 - d.textlength(t, font=f), 46), t, font=f, fill=TXT + (255,))
d.line((PAD, HEAD - 18, W - PAD, HEAD - 18), fill=GOLD + (255,), width=3)

# the settings: the menu and its explanation, cut out of the map around them
mh = 1010
box = (96, 244, 1862, 1530)
mw = round((box[2] - box[0]) * mh / (box[3] - box[1]))
menu = shot("menu-progress", box, (mw, mh))
k = mw / (box[2] - box[0])
ImageDraw.Draw(menu).rounded_rectangle(tuple((v - box[i % 2]) * k for i, v in enumerate((122, 1186, 1164, 1366))), radius=10, outline=(255, 90, 60, 255), width=5)
panel(PAD, HEAD, menu, "Shroud Root Progress", "Destroy Shroud Roots to free the world of Shroud, area by area and for good. Off by default, Alt+F7 or Kiln.")
# the map
rw = W - PAD * 3 - mw
bw = round(1190 * rw / mh)
m = shot("map-start", (640, 250, 640 + bw, 1440), (rw, mh))
callout(m, 24, 24, "Green: cleared for good", "no fog, no timer, build there", size=34)
callout(m, 24, 130, "Red: its root still stands", "every marker is a Shroud Root", size=34)
panel(PAD * 2 + mw, HEAD, m, "See it on the map", "The Worst Map Mod 1.5.0 > Settings > World Map")
# count earlier roots
y = HEAD + mh + CAP + PAD
full = W - PAD * 2
hw = (full - 6) // 2
box = (640, 840, 640 + round(560 * hw / 520), 1400)
art = Image.new("RGBA", (full, 520), GOLD + (255,))
a, b = shot("map-start", box, (hw, 520)), shot("map-all", box, (hw, 520))
label(a, 20, 20, "Off: a fresh start"); label(b, 20, 20, "On: roots you destroyed before count too")
art.paste(a, (0, 0)); art.paste(b, (hw + 6, 0))
panel(PAD, y, art, "Count earlier roots", "Already destroyed your Shroud Roots, even in another world? They can count at once. Whoever runs the world or server decides.")
t = "Also new: Cleared Shroud stays gone, every setting explained next to the menu, and No Shroud at all is silent in deadly Shroud (tyberis11)."
d.text((PAD + 6, card_h - 62), t, font=font(False, 29), fill=TXT + (255,)); fit(t, font(False, 29), W - PAD * 2)
card.convert("RGB").save(os.path.join(OUT, "preview-card-1.1.0.jpg"), quality=92)
