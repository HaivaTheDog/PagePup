#!/usr/bin/env python3
"""Draw the placeholder 1-bit art for the dog companion.

Writes PNGs (black ink, white fill, transparent background) into
assets/dog/ plus assets/dog/anchors.json. Replace any PNG with real art of
the same size and re-run scripts/png_to_dog_sprites.py; nothing in the
firmware needs to change. All art is drawn at native size and shown at 2x.

Usage: python3 scripts/dog_art/make_placeholder_sprites.py [--preview out.png]
"""

import argparse
import json
import math
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "assets" / "dog"

BLACK = (0, 0, 0, 255)
WHITE = (255, 255, 255, 255)
CLEAR = (0, 0, 0, 0)

DOG_W, DOG_H = 64, 64
SCENE_W, SCENE_H = 112, 64
TOY = 24
BREEDS = ["husky", "newfoundland"]
STAGES = ["puppy", "adult", "senior"]


def canvas(w, h):
    return Image.new("RGBA", (w, h), CLEAR)


# ---------------------------------------------------------------- dogs ----


class Pen:
    """Maps adult-frame coordinates (feet on y=63) into a scaled frame."""

    def __init__(self, draw, scale=1.0, ox=0.0, oy=0.0):
        self.d = draw
        self.s = scale
        self.ox = ox
        self.oy = oy

    def p(self, x, y):
        return (round(self.ox + x * self.s), round(self.oy + y * self.s))

    def box(self, x0, y0, x1, y1):
        a, b = self.p(x0, y0), self.p(x1, y1)
        return [a[0], a[1], b[0], b[1]]

    def ellipse(self, x0, y0, x1, y1, fill, outline=None):
        self.d.ellipse(self.box(x0, y0, x1, y1), fill=fill, outline=outline)

    def rect(self, x0, y0, x1, y1, fill, outline=None):
        self.d.rectangle(self.box(x0, y0, x1, y1), fill=fill, outline=outline)

    def poly(self, pts, fill, outline=None):
        self.d.polygon([self.p(x, y) for x, y in pts], fill=fill, outline=outline)

    def line(self, pts, fill, width=1):
        self.d.line([self.p(x, y) for x, y in pts], fill=fill, width=max(1, round(width * self.s)))


def draw_dog(breed, stage):
    """Returns (image, anchors) for one dog. Anchors are in dog-image pixels."""
    img = canvas(DOG_W, DOG_H)
    d = ImageDraw.Draw(img)
    dark = breed == "newfoundland"
    fur = BLACK if dark else WHITE
    edge = BLACK

    puppy = stage == "puppy"
    senior = stage == "senior"
    # Puppies are smaller with a relatively bigger head.
    body_s = 0.68 if puppy else 1.0
    head_s = 0.86 if puppy else 1.0
    body = Pen(d, body_s, ox=(64 - 64 * body_s) * 0.35, oy=64 - 64 * body_s)
    sag = 1 if senior else 0
    bulk = 2 if dark else 0  # Newfoundlands are stockier

    # Tail (behind body).
    if dark:
        body.poly([(12, 30), (6, 40), (5, 50), (8, 51), (10, 42), (15, 34)], fur, edge)
    else:
        body.line([(13, 30), (6, 24), (6, 16), (12, 13), (16, 17)], edge, width=5)
        body.line([(13, 30), (6, 24), (6, 16), (12, 13), (16, 17)], fur, width=3)

    # Legs.
    leg_top = 40
    for lx in (13, 19, 35, 41):
        body.rect(lx, leg_top, lx + 5 + (1 if dark else 0), 62, fur, edge)
        body.rect(lx - 1, 61, lx + 6 + (1 if dark else 0), 63, BLACK)  # paws

    # Body.
    body.ellipse(9, 24 + sag - bulk, 46, 46 + bulk, fur, edge)
    if not dark:
        # Husky saddle: dark back, white belly.
        body.d.chord(body.box(9, 24 + sag, 46, 46), 180, 360, fill=BLACK)
        body.ellipse(12, 33 + sag, 43, 45, WHITE)

    # Neck joint in the body frame, then the head is placed relative to it.
    neck_bx, neck_by = 42, 28 + sag
    nx, ny = body.p(neck_bx, neck_by)
    head_drop = 4 if senior else 0
    head = Pen(d, head_s, ox=nx - 43 * head_s, oy=ny - (26 - head_drop) * head_s)

    # Neck.
    head.poly([(36, 30), (43, 17), (51, 21), (47, 36)], fur, edge)
    if not dark:
        head.poly([(37, 29), (43, 19), (46, 21), (42, 33)], BLACK)

    # Ears.
    if dark:
        head.ellipse(40, 13, 47, 27, fur, edge)  # floppy
    else:
        head.poly([(41, 14), (43, 2), (48, 12)], BLACK, edge)
        head.poly([(47, 12), (51, 3), (54, 13)], BLACK, edge)
        head.poly([(43, 11), (44, 6), (46, 11)], WHITE)

    # Head and snout.
    head.ellipse(40, 10, 56, 26, fur, edge)
    head.ellipse(50, 17, 63, 27, fur, edge)
    if not dark:
        # Husky mask: dark cap, white face.
        head.d.chord(head.box(40, 10, 56, 26), 180, 340, fill=BLACK)
        head.ellipse(46, 15, 54, 23, WHITE)
        head.ellipse(50, 17, 63, 27, WHITE, edge)
    # Nose and mouth.
    head.rect(60, 18, 63, 21, BLACK)
    head.line([(56, 24), (61, 24)], WHITE if dark else BLACK)
    # Eye.
    if dark:
        head.rect(48, 15, 51, 18, WHITE)
        head.rect(49, 16, 50, 17, BLACK)
    else:
        head.rect(49, 16, 51, 18, BLACK)
        head.rect(48, 14, 52, 14, BLACK)  # brow line (Husky mask)

    if senior:
        # Grey muzzle: checker dither over the snout, plus a brow tuft.
        x0, y0 = head.p(51, 19)
        x1, y1 = head.p(59, 26)
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if (x + y) % 2 == 0 and img.getpixel((x, y))[3]:
                    img.putpixel((x, y), WHITE if dark else BLACK)
        bx, by = head.p(48, 13)
        d.line([(bx, by), (bx + 4, by - 1)], fill=WHITE if dark else BLACK)

    # Clean edge: any opaque pixel touching transparency becomes ink, so the
    # dog always has a crisp outline on any background.
    outline(img)

    if dark:
        # White seams so a black dog's far legs read as separate legs.
        for lx in (19, 41):
            x0, y0 = body.p(lx, leg_top + 3)
            _, y1 = body.p(lx, 60)
            d.line([(x0, y0), (x0, y1)], fill=WHITE)

    # Anchors: neck = just under the jaw; head = a little below the crown of
    # the skull so hats sit on the head rather than float above it.
    anchors = {
        "neck": list(head.p(46, 27)),
        "head": list(head.p(48, 13)),
    }
    return img, anchors


def outline(img):
    w, h = img.size
    px = img.load()
    edge = []
    for y in range(h):
        for x in range(w):
            if px[x, y][3] == 0:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if not (0 <= nx < w and 0 <= ny < h) or px[nx, ny][3] == 0:
                    edge.append((x, y))
                    break
    for x, y in edge:
        px[x, y] = BLACK


# --------------------------------------------------------------- items ----


def toy(name):
    img = canvas(TOY, TOY)
    d = ImageDraw.Draw(img)
    if name == "tennis_ball":
        d.ellipse([5, 9, 19, 23], fill=WHITE, outline=BLACK)
        d.arc([1, 11, 13, 25], 280, 60, fill=BLACK)
        d.arc([11, 7, 23, 21], 100, 240, fill=BLACK)
    elif name == "rope_tug":
        for i in range(0, 14, 2):
            d.line([(3 + i, 18 - i // 2), (5 + i, 16 - i // 2)], fill=BLACK, width=3)
        d.line([(3, 19), (18, 11)], fill=BLACK, width=1)
        d.ellipse([0, 16, 6, 23], fill=WHITE, outline=BLACK)
        d.ellipse([17, 7, 23, 14], fill=WHITE, outline=BLACK)
    elif name == "plush_squirrel":
        d.ellipse([3, 6, 13, 22], fill=BLACK)  # tail
        d.ellipse([5, 9, 11, 19], fill=WHITE)
        d.ellipse([9, 12, 19, 23], fill=WHITE, outline=BLACK)  # body
        d.ellipse([13, 7, 21, 15], fill=WHITE, outline=BLACK)  # head
        d.polygon([(15, 8), (16, 4), (18, 8)], fill=BLACK)
        d.point((18, 10), fill=BLACK)
    elif name == "squeaky_bone":
        d.rectangle([5, 14, 18, 18], fill=WHITE, outline=BLACK)
        for cx, cy in ((4, 13), (4, 19), (19, 13), (19, 19)):
            d.ellipse([cx - 3, cy - 3, cx + 3, cy + 3], fill=WHITE, outline=BLACK)
        d.rectangle([5, 15, 18, 17], fill=WHITE)
    return img


WEARABLE_SIZE = {"small": 12, "large": 16}


def wearable(name, size):
    n = WEARABLE_SIZE[size]
    img = canvas(n, n)
    d = ImageDraw.Draw(img)
    m = n - 1
    if name == "plaid_bandana":  # anchored at its top centre (neck)
        d.polygon([(0, 0), (m, 0), (n // 2, m)], fill=WHITE, outline=BLACK)
        for i in range(2, m, 3):
            d.line([(i, 0), (n // 2 + (i - n // 2) * (m - 0) // m, 0)], fill=BLACK)
        for y in range(2, m - 2, 3):
            half = (m - y) * n // (2 * m)
            d.line([(n // 2 - half, y), (n // 2 + half, y)], fill=BLACK)
        for x in range(3, m, 3):
            d.line([(x, 0), (n // 2, m)], fill=BLACK) if x == n // 2 else None
    elif name == "bow_tie":  # anchored at its centre (neck)
        c = n // 2
        # White with a black edge so it shows on both light and dark dogs.
        d.polygon([(0, c - c // 2 - 1), (c, c), (0, c + c // 2 + 1)], fill=WHITE, outline=BLACK)
        d.polygon([(m, c - c // 2 - 1), (c, c), (m, c + c // 2 + 1)], fill=WHITE, outline=BLACK)
        d.rectangle([c - 1, c - 2, c + 1, c + 2], fill=BLACK)
    elif name == "little_crown":  # anchored at its bottom centre (head)
        base = m - 1
        d.polygon([(0, base), (0, n // 3), (n // 4, n // 2), (n // 2, 0), (3 * n // 4, n // 2), (m, n // 3), (m, base)],
                  fill=WHITE, outline=BLACK)
        d.rectangle([0, base - 2, m, base], fill=BLACK)
        d.point((n // 2, n // 3 + 1), fill=BLACK)
    elif name == "knitted_beanie":  # anchored at its bottom centre (head)
        d.pieslice([0, 2, m, 2 * m - 2], 180, 360, fill=WHITE, outline=BLACK)
        d.rectangle([0, m - 3, m, m], fill=BLACK)
        for x in range(1, m, 2):
            d.point((x, m - 2), fill=WHITE)
        d.ellipse([n // 2 - 2, 0, n // 2 + 2, 4], fill=BLACK)
    return img


def comfort(name):
    """A full-scene layer drawn behind the dog (scene is 112x64)."""
    img = canvas(SCENE_W, SCENE_H)
    d = ImageDraw.Draw(img)
    if name == "plush_bed":
        d.rounded_rectangle([8, 48, 88, 63], radius=7, fill=WHITE, outline=BLACK)
        d.rounded_rectangle([14, 52, 82, 60], radius=4, fill=WHITE, outline=BLACK)
        for x in range(16, 82, 4):
            d.point((x, 56), fill=BLACK)
    elif name == "cozy_blanket":
        d.polygon([(4, 63), (12, 52), (86, 52), (93, 63)], fill=WHITE, outline=BLACK)
        for x in range(10, 90, 6):
            d.line([(x, 53), (x - 3, 62)], fill=BLACK)
        d.line([(9, 57), (89, 57)], fill=BLACK)
    elif name == "fancy_bowl":
        d.chord([2, 50, 24, 70], 180, 360, fill=WHITE, outline=BLACK)
        d.rectangle([2, 59, 24, 63], fill=BLACK)
        d.ellipse([3, 50, 23, 55], fill=WHITE, outline=BLACK)
        d.text((10, 54), "", fill=BLACK)
        for x in (8, 13, 18):
            d.point((x, 57), fill=BLACK)
    elif name == "doghouse_banner":
        # Bunting strung across the top of the scene.
        d.line([(0, 3), (48, 9), (95, 3)], fill=BLACK)
        for i, x in enumerate(range(4, 92, 11)):
            y = 3 + round(6 * math.sin(math.pi * x / 95))
            fill = BLACK if i % 2 else WHITE
            d.polygon([(x, y), (x + 8, y), (x + 4, y + 8)], fill=fill, outline=BLACK)
    return img


# ---------------------------------------------------------------- icons ---


def icon(name):
    sizes = {"headstone": (32, 40), "portrait": (32, 40), "empty_slot": (24, 24), "sitter": (16, 16)}
    w, h = sizes.get(name, (12, 12))
    img = canvas(w, h)
    d = ImageDraw.Draw(img)
    if name == "biscuit":  # bone-shaped biscuit
        d.rectangle([3, 4, 8, 7], fill=WHITE, outline=BLACK)
        for cx, cy in ((2, 3), (2, 8), (9, 3), (9, 8)):
            d.ellipse([cx - 2, cy - 2, cx + 2, cy + 2], fill=WHITE, outline=BLACK)
        d.rectangle([3, 5, 8, 6], fill=WHITE)
        d.point((5, 5), fill=BLACK)
    elif name == "hunger":  # food bowl
        d.chord([0, 2, 11, 14], 180, 360, fill=BLACK)
        d.rectangle([0, 8, 11, 11], fill=BLACK)
        d.ellipse([2, 3, 5, 6], fill=BLACK)
        d.ellipse([6, 2, 9, 5], fill=BLACK)
    elif name == "happiness":  # heart
        d.ellipse([0, 1, 6, 7], fill=BLACK)
        d.ellipse([5, 1, 11, 7], fill=BLACK)
        d.polygon([(0, 5), (11, 5), (6, 11), (5, 11)], fill=BLACK)
    elif name == "mood_hungry":  # empty bowl with a drop
        d.chord([0, 4, 11, 14], 180, 360, fill=WHITE, outline=BLACK)
        d.rectangle([0, 9, 11, 11], fill=BLACK)
        d.ellipse([5, 0, 7, 4], fill=BLACK)
    elif name == "mood_sad":  # raincloud
        d.ellipse([0, 2, 6, 7], fill=BLACK)
        d.ellipse([4, 0, 11, 7], fill=BLACK)
        for x in (2, 5, 8):
            d.line([(x, 9), (x - 1, 11)], fill=BLACK)
    elif name == "mood_happy":  # small heart outline
        d.ellipse([0, 1, 6, 7], fill=WHITE, outline=BLACK)
        d.ellipse([5, 1, 11, 7], fill=WHITE, outline=BLACK)
        d.polygon([(0, 5), (11, 5), (6, 11), (5, 11)], fill=WHITE, outline=BLACK)
        d.rectangle([2, 4, 9, 6], fill=WHITE)
    elif name == "sitter":  # little house
        d.polygon([(0, 7), (8, 0), (15, 7)], fill=BLACK)
        d.rectangle([2, 7, 13, 15], fill=WHITE, outline=BLACK)
        d.rectangle([6, 10, 9, 15], fill=BLACK)
    elif name == "breed_husky":
        d.polygon([(1, 5), (2, 0), (5, 3)], fill=BLACK)
        d.polygon([(7, 3), (10, 0), (11, 5)], fill=BLACK)
        d.ellipse([1, 2, 11, 11], fill=BLACK)
        d.ellipse([3, 5, 9, 11], fill=WHITE)
        d.point((4, 6), fill=BLACK)
        d.point((8, 6), fill=BLACK)
        d.rectangle([5, 8, 7, 9], fill=BLACK)
    elif name == "breed_newfoundland":
        d.ellipse([0, 3, 4, 10], fill=BLACK)
        d.ellipse([8, 3, 12, 10], fill=BLACK)
        d.ellipse([2, 1, 10, 11], fill=BLACK)
        d.point((4, 5), fill=WHITE)
        d.point((8, 5), fill=WHITE)
        d.rectangle([5, 8, 7, 9], fill=WHITE)
    elif name == "headstone":
        d.rounded_rectangle([4, 2, 27, 36], radius=10, fill=WHITE, outline=BLACK)
        d.rectangle([4, 14, 27, 36], fill=WHITE, outline=BLACK)
        d.rectangle([5, 14, 26, 15], fill=WHITE)
        d.line([(15, 8), (15, 18)], fill=BLACK)
        d.line([(11, 11), (19, 11)], fill=BLACK)
        d.rectangle([0, 36, 31, 39], fill=BLACK)
        for x in range(1, 31, 3):
            d.point((x, 35), fill=BLACK)
    elif name == "portrait":
        d.rectangle([0, 0, 31, 39], fill=WHITE, outline=BLACK)
        d.rectangle([2, 2, 29, 37], fill=WHITE, outline=BLACK)
        d.polygon([(6, 18), (16, 9), (26, 18)], fill=BLACK)  # cottage roof
        d.rectangle([8, 18, 24, 31], fill=WHITE, outline=BLACK)
        d.rectangle([14, 23, 18, 31], fill=BLACK)
        d.rectangle([4, 31, 27, 35], fill=WHITE, outline=BLACK)
        for x in range(5, 27, 2):
            d.point((x, 33), fill=BLACK)
    elif name == "empty_slot":
        for i in range(0, 24, 2):
            for p in ((i, 0), (i, 23), (0, i), (23, i)):
                d.point(p, fill=BLACK)
    return img


TOYS = ["tennis_ball", "rope_tug", "plush_squirrel", "squeaky_bone"]
WEARABLES = ["plaid_bandana", "bow_tie", "little_crown", "knitted_beanie"]
COMFORTS = ["plush_bed", "cozy_blanket", "fancy_bowl", "doghouse_banner"]
ICONS = ["biscuit", "hunger", "happiness", "mood_happy", "mood_hungry", "mood_sad", "sitter", "breed_husky",
         "breed_newfoundland", "headstone", "portrait", "empty_slot"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preview", type=Path, help="also write a 4x contact sheet")
    parser.add_argument("--overwrite", action="store_true", help="replace the real art in assets/dog/")
    args = parser.parse_args()
    if (OUT / "dogs").exists() and not args.overwrite:
        raise SystemExit("assets/dog/ already holds the real art; pass --overwrite to replace it with placeholders")

    for sub in ("dogs", "toys", "wearables", "comfort", "icons"):
        (OUT / sub).mkdir(parents=True, exist_ok=True)

    anchors = {}
    dogs = []
    for breed in BREEDS:
        for stage in STAGES:
            img, a = draw_dog(breed, stage)
            img.save(OUT / "dogs" / f"{breed}_{stage}.png")
            anchors[f"{breed}_{stage}"] = a
            dogs.append(img)
    (OUT / "anchors.json").write_text(json.dumps(anchors, indent=2) + "\n")

    toys = [toy(n) for n in TOYS]
    for n, img in zip(TOYS, toys):
        img.save(OUT / "toys" / f"{n}.png")
    wear = []
    for n in WEARABLES:
        for size in WEARABLE_SIZE:
            img = wearable(n, size)
            img.save(OUT / "wearables" / f"{n}_{size}.png")
            wear.append(img)
    comforts = [comfort(n) for n in COMFORTS]
    for n, img in zip(COMFORTS, comforts):
        img.save(OUT / "comfort" / f"{n}.png")
    icons = [icon(n) for n in ICONS]
    for n, img in zip(ICONS, icons):
        img.save(OUT / "icons" / f"{n}.png")

    if args.preview:
        rows = [dogs, comforts, toys + wear, icons]
        cell_w = max(i.width for r in rows for i in r) + 4
        cell_h = max(i.height for r in rows for i in r) + 4
        cols = max(len(r) for r in rows)
        sheet = Image.new("RGB", (cols * cell_w, len(rows) * cell_h), (200, 200, 200))
        for ry, r in enumerate(rows):
            for cx, im in enumerate(r):
                bg = Image.new("RGBA", im.size, WHITE)
                bg.alpha_composite(im)
                sheet.paste(bg.convert("RGB"), (cx * cell_w + 2, ry * cell_h + 2))
        sheet = sheet.resize((sheet.width * 4, sheet.height * 4), Image.NEAREST)
        sheet.save(args.preview)
    print(f"Wrote placeholder art to {OUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
