#!/usr/bin/env python3
"""Shrinks the SD pack room to the built-in 112x64 room sprites.

The firmware draws these when the SD art pack is missing, so they should look
like the pack room rather than a placeholder.

  python3 scripts/dog_art/make_builtin_rooms.py
  python3 scripts/png_to_dog_sprites.py
"""
from pathlib import Path

from PIL import Image

from compose_scenes import make_night, to_bits

ROOT = Path(__file__).resolve().parents[2]
PACK = ROOT / "assets" / "dog" / "pack"
OUT = ROOT / "assets" / "dog" / "rooms"
SIZE = (112, 64)
THRESHOLD = 170  # grey above this turns white; keeps the shelves and window readable


def shrink(room):
    # Crop the 240x144 room to the sprite's 7:4 shape, keeping the floor.
    h = round(room.width * SIZE[1] / SIZE[0])
    grey = room.convert("L").crop((0, room.height - h, room.width, room.height))
    small = grey.resize(SIZE, Image.LANCZOS).point(lambda v: 255 if v > THRESHOLD else 0)
    return small.convert("RGBA")


def main():
    day = to_bits(Image.open(PACK / "room_day.png"))
    night_path = PACK / "room_night.png"
    night = to_bits(Image.open(night_path)) if night_path.exists() else make_night(day)
    for name, room in (("room_day", day), ("room_night", night)):
        shrink(room).save(OUT / f"{name}.png")
        print("wrote", OUT / f"{name}.png")


if __name__ == "__main__":
    main()
