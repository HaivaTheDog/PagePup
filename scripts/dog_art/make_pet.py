#!/usr/bin/env python3
"""Turns your drawings into a drop-in PagePup pet (no firmware change needed).

The website's Pet Maker does the same in a browser; this is the offline version.

Usage:
  python3 scripts/dog_art/make_pet.py ART_DIR OUT_DIR --id cat --species Cat [--young Kitten] [--name Mochi]
      [--white-background]

ART_DIR holds transparent PNGs named <stage>_<pose>.png, for example
adult_stand.png or puppy_sleep.png:
  stages: puppy, adult, senior        poses: stand, sit, happy, sad, sleep
Only one is needed (adult_stand.png is the best one to start with): any missing
pose shows the standing one, any missing stage shows the closest one that exists.
A single file called pet.png counts as adult_stand.png. Draw about 40 to 60 pixels tall,
black on transparent; bigger than 64 pixels is shrunk to fit.

OUT_DIR/dog/pets/<id>/ then holds pet.txt, the scenes and the Home card art.
Copy OUT_DIR/dog to the SD card root (it merges with the pack already there).
"""
import argparse
import re
import sys
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import compose_scenes as cs  # noqa: E402

POSES = ("stand", "sit", "happy", "sad", "sleep")
MAX_ART = 64  # room pixels: as big as the built-in pets get
CARD = 64     # Home card art, before the card's own 2x


def remove_white_background(img):
    """Makes white pixels connected to the border transparent."""
    img = img.convert("RGBA")
    px = img.load()
    w, h = img.size
    stack = [(x, y) for x in range(w) for y in (0, h - 1)] + [(x, y) for y in range(h) for x in (0, w - 1)]
    seen = set()
    while stack:
        x, y = stack.pop()
        if (x, y) in seen or not (0 <= x < w and 0 <= y < h):
            continue
        seen.add((x, y))
        r, g, b, a = px[x, y]
        if a < 128 or (r + g + b) / 3 >= 200:
            px[x, y] = (0, 0, 0, 0)
            stack.extend(((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))
    return img


def fit(img, limit):
    """Crops to the drawing and shrinks it to fit `limit` pixels."""
    img = img.convert("RGBA")
    box = img.getbbox()
    if not box:
        return None
    img = img.crop(box)
    if max(img.size) > limit:
        s = limit / max(img.size)
        img = img.resize((max(1, round(img.width * s)), max(1, round(img.height * s))), Image.LANCZOS)
    return cs.to_bits(img)


def card_bmp(pet, path):
    """The Home card art: the pet on white, feet on the bottom edge, 1-bit 64x64."""
    pet = cs.close_outline(pet.crop(pet.getbbox()))
    s = min((CARD - 4) / pet.width, (CARD - 4) / pet.height)
    if s >= 2:
        s = int(s)
    big = pet.resize((max(1, round(pet.width * s)), max(1, round(pet.height * s))), Image.NEAREST)
    card = Image.new("RGBA", (CARD, CARD), (255, 255, 255, 255))
    card.alpha_composite(big, ((CARD - big.width) // 2, CARD - big.height))
    card.convert("L").point(lambda v: 255 if v >= 128 else 0).convert("1").save(path, "BMP")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("art", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--id", required=True, help="folder name: up to 11 letters, digits, - or _")
    parser.add_argument("--species", required=True, help='what it is, e.g. "Cat" (up to 15 characters)')
    parser.add_argument("--young", default="", help='what a baby is called, e.g. "Kitten"')
    parser.add_argument("--name", default="", help="a fixed name; leave out for a random one")
    parser.add_argument("--white-background", action="store_true", help="treat white around the drawing as empty")
    args = parser.parse_args()

    if not re.fullmatch(r"[A-Za-z0-9_-]{1,11}", args.id):
        sys.exit("--id must be 1 to 11 letters, digits, - or _")
    for key in ("species", "young", "name"):
        value = getattr(args, key)
        if len(value.encode()) > 15 or "\n" in value:
            sys.exit(f"--{key} must be one line of at most 15 characters")

    art = {}
    for path in sorted(args.art.glob("*.png")):
        stem = "adult_stand" if path.stem == "pet" else path.stem
        if re.fullmatch(r"(puppy|adult|senior)_(stand|sit|happy|sad|sleep)", stem):
            img = Image.open(path)
            if args.white_background:
                img = remove_white_background(img)
            fitted = fit(img, MAX_ART)
            if fitted:
                art[stem] = fitted
        else:
            print(f"Skipping {path.name}: name it <stage>_<pose>.png")
    if not art:
        sys.exit(f"No usable drawings in {args.art}")

    day = cs.to_bits(Image.open(cs.PACK / "room_day.png"))
    night_path = cs.PACK / "room_night.png"
    night = cs.to_bits(Image.open(night_path)) if night_path.exists() else cs.make_night(day)

    out = args.out / "dog" / "pets" / args.id
    out.mkdir(parents=True, exist_ok=True)
    lines = [f"species={args.species}"]
    if args.young:
        lines.append(f"young={args.young}")
    if args.name:
        lines.append(f"name={args.name}")
    (out / "pet.txt").write_text("\n".join(lines) + "\n")
    for stem, pet in art.items():
        for when, room in (("day", day), ("night", night)):
            cs.save_bmp(cs.place(room, pet), out / f"{stem}_{when}.bmp")
    for stage in cs.STAGES:
        stand = art.get(f"{stage}_stand") or next((v for k, v in art.items() if k.startswith(stage)), None)
        if stand:
            card_bmp(stand, out / f"card_{stage}.bmp")
    print(f"Made {out} from {len(art)} drawing(s)")


if __name__ == "__main__":
    main()
