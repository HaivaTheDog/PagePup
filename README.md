# PagePup

**A virtual pet that lives in your e-reader and eats the pages you read.**

PagePup is a pet companion built into the e-reader firmware for the **Xteink X3**. Every new page you read earns a biscuit. Spend biscuits to feed your pup, give treats and play. Keep reading and it grows from a puppy into an adult and then a senior, and fills its bookshelf with little rewards. Forget about it and it goes hungry.

![A husky in its room in every pose, as a puppy, adult and senior](docs/images/pagepup/husky-poses.png)

## How it works

- **Read to earn.** You get 1 biscuit for every page you turn forward to that you haven't reached before in that book, after at least 3 seconds on the page you're leaving. Re-reading earns nothing. You can hold up to 250 biscuits.
- **Take care of it.** Hunger and happiness both drop from full to empty in about 16 waking hours, so check in a few times a day. Your pet sleeps from 20:00 to 06:00, and overnight it gets hungry four times more slowly.

  | Action | Cost | Effect |
  | --- | --- | --- |
  | Feed | 8 biscuits | +25 hunger |
  | Treat | 12 biscuits | +10 hunger, +25 happiness |
  | Play | 10 biscuits | +30 happiness, −5 hunger |
  | Pet & Brush | free | +5 happiness, once every 2 hours |

- **Watch it grow.** It's a puppy until 400 pages read together, an adult until 1,200, then a senior.
- **Fill the Shelf.** Reading milestones put a little dog-and-book item on your pet's bookshelf: a first finished book, page milestones, a reading streak, a late-night read and more. There are 12 to collect.
- **Don't let it starve.** After a full day at zero hunger, your pet dies and is laid to rest in the **Cemetery**. Old age never kills it.
- **Retire it.** A senior can retire to **The Farmhouse**. Your biscuits carry over to the next pet.
- **Start the shelf again.** When a pet dies or retires, its shelf empties. Anything a past pet earned stays as a faded shadow, so you can see what to earn again.
- **Going away?** Turn on the **Pet Sitter**. Everything pauses until you turn it off, and the room stays empty while your pet is away.
- **Its mood shows.** Your pet is happy right after you care for it, sad when it's hungry or unhappy, and asleep at night (20:00 to 06:00). Otherwise it sits or stands around the room. The window shows the sun by day and the moon and stars at night.

![The room at night](docs/images/pagepup/husky-night.png)

![The Shelf: earned items, faded shadows from a past pet, and spots still to earn](docs/images/pagepup/shelf.png)

## The pets

Each adoption picks one of five breeds at random: Husky, Newfoundland, Dalmatian, Corgi or Golden Retriever.

Every breed has 15 drawings: 3 ages, each in 5 poses (stand, sit, happy, sad and sleep).

### Make your own pet

Anyone can add a pet, no coding needed. Draw it (one small black-and-white picture is enough), turn it into a pet with the [Pet Maker](https://haivathedog.github.io/PagePup/make-a-pet.html), and copy the result to the SD card. It then shows up under **Choose Another Pet** on the adopt screen. The [pet making guide](docs/make-a-pet.md) has the details, and pets are easy to share: just send the folder.

## Why a whole firmware?

E-readers like the X3 can't add apps. Xteink's own software has no way to add them, and CrossInk's plugins can only fetch books or pictures from the internet: they can't draw screens, react to buttons or keep a pet fed while you read. So PagePup is built into the reader's software: it is [CrossInk](https://github.com/uxjulia/CrossInk) with the pet added. Everything else works exactly like CrossInk, your books stay on the card, and you can switch back to plain CrossInk the same way you installed PagePup (or to Xteink's own software by following CrossInk's install guide).

## Install

**The easy way:** follow the step-by-step guide on the [PagePup website](https://haivathedog.github.io/PagePup/).

You need an **Xteink X3** and its microSD card. Get `firmware-x3-x4.bin` and `dog-pack.zip` from the [latest release](https://github.com/HaivaTheDog/PagePup/releases/latest).

1. **Firmware.** Copy `firmware-x3-x4.bin` to the SD card (delete any older `.bin` files). On the reader, go to **Settings > System > SD Card Firmware Update** and pick the file.
2. **Art pack.** Unzip `dog-pack.zip` and copy the `dog` folder to the top level of the SD card, so you have `/dog/pack.txt` and the `.bmp` scenes. Without the pack, PagePup uses smaller built-in drawings.
3. Go back to Home, open **PagePup** (the paw icon) and adopt your first pet. If it's missing, check **Settings > System > Device > PagePup** is on.

**Updating:** on the reader, **Settings > System > Check for Updates** installs the newest PagePup over Wi-Fi. Your pet's save lives in `/.crosspoint/` on the SD card and is kept.

The clock needs to be set (it syncs over Wi-Fi). If the reader can't trust its clock, hunger and happiness stop dropping, so your pet can never die because of a wrong time.

## Build from source

PagePup builds with [PlatformIO](https://platformio.org/).

```sh
git clone --recursive https://github.com/HaivaTheDog/PagePup.git
cd PagePup
pio run -e default        # Xteink X3 firmware
```

The firmware is written to `.pio/build/default/firmware.bin`. The game numbers come from `pagepup-tuning.yaml`. To try it on a computer, build the `simulator-X3` environment.

To rebuild the art pack:

```sh
python3 scripts/dog_art/compose_scenes.py OUT_DIR --preview PREVIEW_DIR
```

Then copy `OUT_DIR` to the SD card as `/dog/`. The pet drawings are in `assets/dog/pack/pets/`, and the room is `assets/dog/pack/room_day.png`.

## Where things are

| Path | What it is |
| --- | --- |
| `src/dog/` | Pet rules (hunger, growth, poses, achievements), save files and drawing |
| `src/activities/dog/` | The PagePup screens: care, adoption, the Shelf, Cemetery and The Farmhouse |
| `test/dog_engine/` | Tests for the pet rules |
| `scripts/dog_art/` | Scripts that build the art pack, the Shelf items and drop-in pets (`make_pet.py`) |
| `docs/dog-companion.md` | Full design notes and rules |
| `pagepup-tuning.yaml` | Every game number (see [MAINTAINING.md](MAINTAINING.md)) |
| `website/` | The download website and the Pet Maker |
| `docs/file-formats.md` | Save file and art pack formats |

## Not finished yet

- **Outfits and toys.** Finishing a book also finds a toy, wearable or comfort item. These are saved, but the Backpack stays hidden until they're drawn into the new scenes.
- **Other devices.** PagePup is made for and tested on the Xteink X3 only.

## Credits

PagePup is built on [CrossInk](https://github.com/uxjulia/CrossInk), which is based on [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader). Everything the reader can do is still here; see the [CrossInk README](docs/crossink-readme.md) for its features and guides.

The pet and room art is by HaivaTheDog, made with [PixelLab](https://www.pixellab.ai/) and cleaned up for the 1-bit screen. The paw icon is from [Lucide](https://lucide.dev/).

## License

- **Code:** the [MIT License](LICENSE), like the projects it builds on.
- **Art:** the pets, rooms, trophies, icons, the SD-card art pack and the screenshots are © HaivaTheDog, licensed under [Creative Commons Attribution-ShareAlike 4.0 (CC BY-SA 4.0)](https://creativecommons.org/licenses/by-sa/4.0/). You can share and adapt them for any purpose, as long as you give credit and share your changed versions under the same license. See [`assets/dog/LICENSE.md`](assets/dog/LICENSE.md) for what it covers and how to credit it.
