"""Nexus listing images for Deshrouded, in the Embervale Teleport style (helpers copied from Radiance's script).
Raw shots: Deshrouded/assets/raw, taken 2026-12-11 in the user's game: 01/02 the same spot in the Shroud with
Deshrouded off/on, 03/04 the HD world map on/off, 05 the menu, 06/07 a Shroud Root with and without its cloud (768x480).
Header and card from art/deshrouded-banner-1b.png (Codex). Output: Deshrouded/dist/nexus/images.

    python Deshrouded/tools/make_nexus_images.py
"""
import math
import os
from PIL import Image, ImageDraw, ImageFont, ImageEnhance

HERE = os.path.dirname(os.path.abspath(__file__))
RAW = os.path.join(HERE, "..", "assets", "raw")
OUT = os.path.join(HERE, "..", "dist", "nexus", "images")
GOLD = (232, 200, 130)
HOT = (255, 214, 140)
TXT = (230, 220, 200)
BOX = (22, 18, 14, 215)
# The part of a 2560x1600 shot with the character and the ground, without the HUD (bars, minimap, hotbar).
SCENE = (480, 330, 2000, 1400)


def font(bold, size, italic=False):
    name = "georgiaz" if bold and italic else "georgiab" if bold else "georgiai" if italic else "georgia"
    return ImageFont.truetype(f"C:/Windows/Fonts/{name}.ttf", size)


def load(name, box=SCENE):
    im = Image.open(os.path.join(RAW, name + ".png")).convert("RGB").crop(box)
    im = ImageEnhance.Contrast(im).enhance(1.06)
    return ImageEnhance.Color(im).enhance(1.06).convert("RGBA")


def callout(im, x, y, title, sub, target=None, size=40, width=None, anchor_side=None):
    """Box at (x, y) with a title and sub line; optional dashed line + arrow to target."""
    over = Image.new("RGBA", im.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(over)
    ft, fs = font(True, size), font(False, int(size * 0.72))
    w = width or int(max(d.textlength(title, font=ft), d.textlength(sub, font=fs) if sub else 0) + size * 1.2)
    h = int(size * (2.45 if sub else 1.55))
    d.rounded_rectangle((x, y, x + w, y + h), radius=int(size * 0.35), fill=BOX, outline=GOLD + (235,), width=3)
    d.text((x + size * 0.55, y + size * 0.28), title, font=ft, fill=HOT + (255,))
    if sub:
        d.text((x + size * 0.57, y + size * 1.42), sub, font=fs, fill=TXT + (240,))
    if target:
        side = anchor_side or ("right" if target[0] > x + w else "left" if target[0] < x else "bottom")
        sx, sy = {"right": (x + w, y + h / 2), "left": (x, y + h / 2), "bottom": (x + w / 2, y + h), "top": (x + w / 2, y)}[side]
        tx, ty = target
        dist = math.hypot(tx - sx, ty - sy)
        ux, uy = (tx - sx) / dist, (ty - sy) / dist
        dash, gap, t, end = 16, 10, 0.0, dist - 22
        while t < end:
            a, b = t, min(t + dash, end)
            d.line((sx + ux * a, sy + uy * a, sx + ux * b, sy + uy * b), fill=GOLD + (240,), width=5)
            t += dash + gap
        px, py = -uy, ux
        base = (tx - ux * 26, ty - uy * 26)
        d.polygon([(tx, ty), (base[0] + px * 12, base[1] + py * 12), (base[0] - px * 12, base[1] - py * 12)], fill=GOLD + (250,))
    im.alpha_composite(over)
    return w, h


def wordmark(im, x=28, y=24, sub="Less Shroud"):
    over = Image.new("RGBA", im.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(over)
    wm, ws = font(True, 54), font(False, 28)
    w = int(max(d.textlength("DESHROUDED", font=wm), d.textlength(sub, font=ws)) + 56)
    d.rounded_rectangle((x, y, x + w, y + 122), radius=16, fill=BOX, outline=GOLD + (235,), width=3)
    d.text((x + 28, y + 12), "DESHROUDED", font=wm, fill=HOT + (255,))
    d.text((x + 30, y + 78), sub, font=ws, fill=TXT + (240,))
    im.alpha_composite(over)


def tag(im, x, y, text, size=34):
    """A small label box."""
    return callout(im, x, y, text, None, size=size)


def frame(im):
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, im.width - 1, im.height - 1), outline=GOLD + (255,), width=4)


def save(im, name):
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, name)
    im.convert("RGB").save(path, quality=92)
    print(path, im.size)



BANNER = os.path.join(HERE, "..", "art", "deshrouded-banner-1b.png")


def split(left, right, box, l_title, l_sub, r_title, r_sub, name, size=38):
    a, b = load(left, box), load(right, box)
    w, h = a.size
    im = Image.new("RGBA", (w, h))
    im.paste(a.crop((0, 0, w // 2, h)), (0, 0))
    im.paste(b.crop((w // 2, 0, w, h)), (w // 2, 0))
    ImageDraw.Draw(im).line((w // 2, 0, w // 2, h), fill=GOLD + (255,), width=4)
    wordmark(im)
    callout(im, 40, h - 150, l_title, l_sub, size=size)
    callout(im, w // 2 + 40, h - 150, r_title, r_sub, size=size)
    frame(im)
    save(im, name)


def side_by_side(left, right, box, scale, l_title, l_sub, r_title, r_sub, name, size=34, wm_right=False):
    a = load(left, box); b = load(right, box)
    a = a.resize((int(a.width * scale), int(a.height * scale)), Image.LANCZOS)
    b = b.resize(a.size, Image.LANCZOS)
    gap = 6
    im = Image.new("RGBA", (a.width * 2 + gap, a.height), GOLD + (255,))
    callout(a, 24, a.height - 130, l_title, l_sub, size=size)
    callout(b, 24, b.height - 130, r_title, r_sub, size=size)
    im.paste(a, (0, 0)); im.paste(b, (a.width + gap, 0))
    wordmark(im, x=im.width - 515 if wm_right else 28)
    frame(im)
    save(im, name)


def menu():
    """The menu (Alt+F7). Full-res rows: Deshrouded 455, Shroud fog 535, Unlimited time 620, deadly 702, Fast Travel
    785; panel right edge x 1385. Crop (60, 250, 2300, 1150)."""
    ox, oy = 60, 250
    im = load("05-menu", (ox, oy, 2300, 1150))
    ex = 1385 - ox + 20
    callout(im, 1440, 20, "Alt + F7 opens the menu", "F7 turns Deshrouded on or off; both can be rebound", size=34)
    callout(im, 1440, 160, "Shroud fog", "a slider from the game's own fog down to none", target=(ex, 535 - oy), size=32)
    callout(im, 1440, 300, "Unlimited time", "the Shroud timer never runs down", target=(ex, 620 - oy), size=32)
    callout(im, 1440, 440, "Also in deadly Shroud", "above your Flame level, if you want it", target=(ex, 702 - oy), size=32)
    callout(im, 1440, 580, "Fast Travel in the Shroud", "no more \"not possible while in the Shroud\"", target=(ex, 785 - oy), size=32)
    callout(im, 1440, 720, "Mouse or controller", "every setting is also in deshrouded.ini", size=32)
    wordmark(im, x=40, y=im.height - 150)
    frame(im)
    save(im, "04-menu.jpg")


def ruins():
    """The user's own shot (2026-12-11, 2000x1249): ruins inside the Shroud at 0% fog, the timer showing infinity at
    (1000, 77). Cut below the timer bar and above the hotbar; the minimap is left out."""
    im = load("08-ruins-clear", (0, 0, 1560, 1130))
    callout(im, 1040, 160, "Unlimited time", "the Shroud timer never runs down", target=(1000, 98), size=34, anchor_side="top")
    callout(im, 40, 960, "Inside the Shroud, fog at 0%", "the whole view, from the ruins to the sky", size=38)
    wordmark(im, x=40, y=110)
    frame(im)
    save(im, "05-in-the-shroud.jpg")


def minimap():
    """The minimap (The Worst Map Mod with its HD Map add-on), 2026-12-11 at X3996 Z3572 in the Shroud at night: 10 with
    Deshrouded off, 09 with Deshrouded on and MapOnly=true (the world keeps its fog, the minimap loses the Shroud)."""
    box = (1990, 290, 2540, 900)
    cells = []
    for name, title, sub in (("10-minimap-off", "Minimap, Deshrouded off", "the Shroud covers the ground"),
                             ("09-minimap-maponly", "Deshrouded on", "the ground under the Shroud")):
        c = load(name, box)
        c = c.resize((int(c.width * 1.6), int(c.height * 1.6)), Image.LANCZOS)
        callout(c, 30, c.height - 150, title, sub, size=36)
        cells.append(c)
    gap = 6
    im = Image.new("RGBA", (cells[0].width * 2 + gap, cells[0].height), GOLD + (255,))
    im.paste(cells[0], (0, 0)); im.paste(cells[1], (cells[0].width + gap, 0))
    wordmark(im, x=im.width - 515, y=24)
    callout(im, 40, 24, "With The Worst Map Mod + HD Map", "\"Only on the map\": the world keeps its Shroud", size=32)
    frame(im)
    save(im, "06-minimap.jpg")


def header_and_card():
    b = Image.open(BANNER).convert("RGB")
    hh = int(372 * b.width / 1300)
    save(b.crop((0, 0, b.width, hh)).resize((1300, 372), Image.LANCZOS).convert("RGBA"), "header.jpg")
    save(b.resize((1920, 1080), Image.LANCZOS).convert("RGBA"), "card.jpg")


if __name__ == "__main__":
    split("01-off", "02-on", (330, 300, 1890, 1380), "Without Deshrouded", "thick fog, and the timer running down",
          "With Deshrouded", "the fog gone, and unlimited time", "01-before-after.jpg")
    side_by_side("06-root-cloud", "07-root-clear", (40, 80, 590, 440), 1.7, "Shroud Root", "its purple cloud",
                 "With Deshrouded", "the cloud hidden: see the Root clearly", "02-shroud-root.jpg")
    side_by_side("04-map-off", "03-map-on", (560, 240, 1880, 1300), 0.75, "HD map, Deshrouded off",
                 "the Shroud, and no fast travel", "Deshrouded on", "a clear map; F7 works with the map open",
                 "03-hd-map.jpg", size=30, wm_right=True)
    menu()
    ruins()
    minimap()
    header_and_card()
