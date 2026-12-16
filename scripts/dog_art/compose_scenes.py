#!/usr/bin/env python3
"""Builds the SD-card dog art pack: one finished 1-bit scene per pet pose.

Each scene is the room (day or night) with one pet pose standing on the rug,
drawn at 2x so the room and the pet share one pixel grid. The firmware only has
to draw the BMP and its own badges on top.

Usage: python3 scripts/dog_art/compose_scenes.py OUT_DIR [--preview DIR]

Inputs, all under assets/dog/pack/:
  room_day.png                 240x144, opaque 1-bit
  room_night.png               optional; made from room_day.png when missing
  pets/<pet>_<stage>_<pose>.png  transparent 1-bit pose art, any size

Output (copy OUT_DIR to the SD card as /dog/):
  <pet>_<stage>_<pose>_<day|night>.bmp   480x288, 1-bit
  pack.txt                               format version and the file list
"""
import argparse
import sys
from collections import deque
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
PACK = ROOT / "assets" / "dog" / "pack"
SCALE = 2
ROOM_SIZE = (240, 144)
# Where a pet's feet touch the rug (room pixels): bottom-centre of its art.
STAGE_X, STAGE_Y = 120, 131
FORMAT_VERSION = 1

# Window glass in room_day.png: flood-fill seeds and the box they stay inside.
WINDOW_SEEDS = [(150, 28), (148, 55)]
WINDOW_BOX = (118, 12, 176, 70)
# Crescent: a radius-6 disc minus the same disc shifted right by 4.
MOON_R = 6
MOON = [(dx, dy) for dy in range(-MOON_R, MOON_R + 1) for dx in range(-MOON_R, MOON_R + 1)
        if dx * dx + dy * dy <= MOON_R * MOON_R and (dx - 4) ** 2 + dy * dy > (MOON_R - 1) ** 2]
STARS = [(158, 20), (140, 33), (162, 50), (133, 60), (152, 64)]


def to_bits(img):
    """Snaps any image to (black, white, transparent) RGBA."""
    img = img.convert("RGBA")
    px = img.load()
    for y in range(img.height):
        for x in range(img.width):
            r, g, b, a = px[x, y]
            if a < 128:
                px[x, y] = (0, 0, 0, 0)
            else:
                px[x, y] = (0, 0, 0, 255) if (r + g + b) / 3 < 128 else (255, 255, 255, 255)
    return img


def make_night(day):
    """Darkens only the window glass; the frame turns white, a moon and stars appear."""
    night = day.copy()
    px = night.load()
    x0, y0, x1, y1 = WINDOW_BOX
    glass = set()
    for seed in WINDOW_SEEDS:
        queue = deque([seed])
        while queue:
            x, y = queue.popleft()
            if (x, y) in glass or not (x0 <= x <= x1 and y0 <= y <= y1):
                continue
            if px[x, y][:3] != (255, 255, 255):
                continue
            glass.add((x, y))
            queue.extend(((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))
    frame = set()
    for x, y in glass:
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                p = (x + dx, y + dy)
                if p not in glass and x0 <= p[0] <= x1 and y0 <= p[1] <= y1 and px[p][:3] == (0, 0, 0):
                    frame.add(p)
    for p in glass:
        px[p] = (0, 0, 0, 255)
    for p in frame:
        px[p] = (255, 255, 255, 255)
    mx, my = 140, 24
    for dx, dy in MOON:
        if (mx + dx, my + dy) in glass:
            px[mx + dx, my + dy] = (255, 255, 255, 255)
    for p in STARS:
        if p in glass:
            px[p] = (255, 255, 255, 255)
    return night


def place(room, pet):
    """Pet on the rug with a 1px white halo so it reads on the busy room."""
    pet = pet.crop(pet.getbbox())
    scene = room.copy()
    sx = STAGE_X - pet.width // 2
    sy = STAGE_Y - pet.height
    spx = scene.load()
    ppx = pet.load()
    for y in range(-1, pet.height + 1):
        for x in range(-1, pet.width + 1):
            near = any(
                0 <= x + dx < pet.width and 0 <= y + dy < pet.height and ppx[x + dx, y + dy][3]
                for dx in (-1, 0, 1)
                for dy in (-1, 0, 1)
            )
            tx, ty = sx + x, sy + y
            if near and 0 <= tx < scene.width and 0 <= ty < scene.height:
                spx[tx, ty] = (255, 255, 255, 255)
    scene.alpha_composite(pet, (sx, sy))
    return scene


def save_bmp(scene, path):
    big = scene.convert("L").resize((scene.width * SCALE, scene.height * SCALE), Image.NEAREST)
    big.point(lambda v: 255 if v >= 128 else 0).convert("1").save(path, "BMP")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out", type=Path)
    parser.add_argument("--preview", type=Path, help="also write PNG previews here")
    args = parser.parse_args()

    day = to_bits(Image.open(PACK / "room_day.png"))
    if day.size != ROOM_SIZE:
        sys.exit(f"room_day.png is {day.size}, expected {ROOM_SIZE}")
    night_path = PACK / "room_night.png"
    night = to_bits(Image.open(night_path)) if night_path.exists() else make_night(day)
    rooms = {"day": day, "night": night}

    args.out.mkdir(parents=True, exist_ok=True)
    if args.preview:
        args.preview.mkdir(parents=True, exist_ok=True)
    names = []
    for pet_path in sorted((PACK / "pets").glob("*.png")):
        pet = to_bits(Image.open(pet_path))
        for when, room in rooms.items():
            scene = place(room, pet)
            name = f"{pet_path.stem}_{when}.bmp"
            save_bmp(scene, args.out / name)
            names.append(name)
            if args.preview:
                scene.convert("RGB").resize((480, 288), Image.NEAREST).save(args.preview / f"{pet_path.stem}_{when}.png")
    (args.out / "pack.txt").write_text(f"crossink-dog-pack {FORMAT_VERSION}\n" + "\n".join(names) + "\n")
    print(f"Wrote {len(names)} scenes to {args.out}")


if __name__ == "__main__":
    main()
