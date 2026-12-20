# Make your own PagePup pet

Anyone can add a pet to PagePup: a cat, a dragon, a drawing of your own dog.
You don't need to code or change the firmware. A pet is just a folder on the SD
card, and the reader finds it by itself.

## The easy way: the Pet Maker

1. Draw your pet (see "Drawing tips" below).
2. Open the [Pet Maker](https://haivathedog.github.io/PagePup/make-a-pet.html),
   say what your pet is, and add your drawing(s). The preview shows how it looks
   on the reader, by day and by night.
3. Press **Download my pet** and unzip the download. It holds a `dog` folder.
4. Copy that `dog` folder to the top of the SD card. It merges with the art pack
   already there: your pet lands in `dog/pets/<name>/`.
5. The next time you adopt, choose **Choose Another Pet** until yours shows up,
   then **Adopt**.

Everything happens in your browser; your drawings are never uploaded.

## Drawing tips

- **Size:** about 40 to 60 pixels tall. That is the size of the built-in dogs.
  Bigger drawings are shrunk, which blurs pixel art, so draw small.
- **Colours:** black and white only, on a transparent background. A white
  background works too: tick **My drawings have a white background**. Grey turns
  into black or white, whichever is closer.
- **Outlines:** the screen is black and white, so give your pet a bold outline.
  Any white edge of the drawing is turned black automatically.
- **Facing:** the built-in pets face right.
- **Feet down:** the bottom of the drawing is where the pet touches the rug.
- **Apps:** any pixel-art app works, for example Piskel (free, in the browser),
  Pixilart or Aseprite. Export as PNG.

## Which drawings to make

One drawing is enough: **grown-up, standing**. Add more whenever you like:

| Ages | Poses |
| --- | --- |
| Baby (`puppy`), Grown-up (`adult`), Senior (`senior`) | Standing (`stand`), Sitting (`sit`), Happy (`happy`), Sad (`sad`), Sleeping (`sleep`) |

That is up to 15 drawings, like the built-in dogs. When one is missing the reader
uses the closest one you made: another pose of the same age first, then
another age.

When the pet shows each pose:

- **Standing / Sitting:** most of the time; it changes every hour.
- **Happy:** right after you feed, treat, play with or pet it.
- **Sad:** when it is hungry or unhappy.
- **Sleeping:** at night (20:00 to 06:00).

## The names

- **What is it?** The kind of animal, shown as "Senior Cat" and so on.
- **What is a baby called?** (optional) Shown instead of "Puppy Cat", for
  example "Kitten".
- **Always the same name?** (optional) Every pet of this kind gets this name.
  Leave it empty for a random name you can change on the adopt screen.

Each is at most 15 characters. Plain letters are safest: the reader's fonts may
not have every symbol.

## Sharing pets

A pet is just its folder. Zip it and send it to a friend, or post it where other
PagePup owners will find it. They copy it the same way. If you share it
publicly, choose a license for your drawings (for example
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/), like PagePup's
own art). The room your pet sits in is PagePup art by HaivaTheDog under CC BY-SA
4.0, so a shared pet's scenes carry that license too.

## Questions

- **My pet doesn't show up.** Check the folder is at `dog/pets/<name>/` on the
  SD card and holds `pet.txt`. Folder names may only use letters, numbers, `-`
  and `_`, at most 11 characters. The adopt screen lists up to 16 pets.
- **The pet on the Home screen is a husky.** That pet has no Home card picture
  yet (`card_<age>.bmp`). The Pet Maker always makes one; open the PagePup
  screen once and go back to Home if you just adopted.
- **Can I change a pet I've adopted?** Replace its drawings in the folder and
  they show up next time. Its names are kept from when you adopted it.
- **Does it play differently?** No. Your own pets eat, grow and earn the Shelf
  exactly like the dogs.

## Making a pet without the website

`scripts/dog_art/make_pet.py` does the same as the Pet Maker. Name your PNGs
`<age>_<pose>.png` (for example `adult_stand.png`, `puppy_sleep.png`), or put a
single drawing in `pet.png`, then:

```sh
python3 scripts/dog_art/make_pet.py my-drawings out --id cat --species Cat --young Kitten
```

and copy `out/dog` to the SD card. The folder format is described in
[file-formats.md](file-formats.md#drop-in-pets).

## For the maintainer

The Pet Maker draws pets into `website/maker/room_day.png` and
`room_night.png`. They are made from the pack room; if `assets/dog/pack/`'s
room changes, export them again:

```sh
python3 -c "import sys; sys.path.insert(0, 'scripts/dog_art'); import compose_scenes as cs; from PIL import Image; \
d = cs.to_bits(Image.open(cs.PACK / 'room_day.png')); n = cs.PACK / 'room_night.png'; \
d.convert('RGB').save('website/maker/room_day.png'); \
(cs.to_bits(Image.open(n)) if n.exists() else cs.make_night(d)).convert('RGB').save('website/maker/room_night.png')"
```
