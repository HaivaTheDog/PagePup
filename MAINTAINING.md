# Maintaining PagePup

A handoff note for whoever looks after PagePup: how to change the game, make a
release, update the website, and where everything lives. No programming needed
for the everyday jobs.

## Dev mode: your bookmarks

Everything behind the scenes happens on GitHub, signed in as HaivaTheDog.
Players never see any of it. Start at the dev-mode page, which gathers it all
and shows the current game numbers and recent builds (it isn't linked from the
website, and changing anything still needs your GitHub login):

**https://haivathedog.github.io/PagePup/dev.html**

Or bookmark these directly:

- **Change game numbers:** https://github.com/HaivaTheDog/PagePup/edit/main/pagepup-tuning.yaml
- **Make a release / see builds:** https://github.com/HaivaTheDog/PagePup/actions/workflows/release.yml
- **All releases:** https://github.com/HaivaTheDog/PagePup/releases
- **Website:** https://haivathedog.github.io/PagePup/ (its text: `website/index.html`)
- **Reports from players and CrossInk reminders:** https://github.com/HaivaTheDog/PagePup/issues

## The everyday jobs

### Change a game number (decay, biscuits, growth, costs…)

1. On GitHub, open **`pagepup-tuning.yaml`** and click the pencil (Edit).
2. Change the number. Each line says what it does; the build refuses values
   outside a safe range and tells you which one.
3. Click **Commit changes** (straight to `main`).

That's it. Changing this file starts the **Release PagePup** workflow, which
builds the firmware and publishes a new release (the last number of the version
goes up, for example 1.0.3 → 1.0.4). It takes about 25 minutes; watch it under
the **Actions** tab. When it's done:

- the website's download buttons give the new version,
- readers get it with **Settings → System → Check for Updates**.

Players can't see or change any of this. Only people with write access to the
repository can edit the file or run the workflow.

The README's "How it works" quotes some numbers (biscuits per page, hours to
empty, the night hours, the wallet size, the growth pages). If you change one of
those, update the README too so it stays true.

Pets survive retuning: hunger and happiness keep their points when the decay
changes, and a pet never shrinks back to an earlier stage.

### Make a release by hand (after code or art changes)

**Actions → Release PagePup → Run workflow.** Pick how much the version goes up
(patch for fixes, minor for new features, major for big changes) and write a
sentence about what changed; it appears on the release page.

If the pet art changed, say so in that sentence ("Download the pet art again"):
Wi-Fi updates only change the firmware, not the `dog` folder on the SD card.

### Update the website

The website is the `website/` folder (`index.html` and `style.css`, plain HTML;
the pictures come from `docs/images/pagepup/`). Edit and commit; the **Website**
workflow publishes it in a minute or two. It always shows the newest release by
itself, so releases don't need website edits.

### Updating to a new CrossInk

PagePup is CrossInk with the pet added, and carries CrossInk's full history, so
a new CrossInk merges straight in. Every Monday the **Watch CrossInk** workflow
checks for a new stable CrossInk release and opens an issue when there is one.
You don't have to update every time; do it when the release has something worth
having. On a computer (or ask Claude to do it):

```sh
git remote add crossink https://github.com/uxjulia/CrossInk.git   # once
git fetch crossink --tags
git checkout -b crossink-v2.1.0 main
git merge v2.1.0          # the CrossInk release tag from the issue
```

Expect a handful of clashes, mostly where the pet plugs in: the Home screen card
(`src/activities/home/`), page counting in the EPUB and XTC readers
(`src/activities/reader/`), `platformio.ini` (keep PagePup's version, the
`gen_pagepup_tuning.py` pre-script and the update address in
`src/network/OtaUpdater.cpp`), `CHANGELOG.md` and generated icon headers.
Then check: the pet tests, `pio run -e simulator-X3`, the X3 build, and a few
days on a real reader. CrossInk updates often touch the reader, so also run the
biscuit check, which reads real pages in the simulator and fails unless they
pay (6 paid pages expected):

```sh
SDL_VIDEODRIVER=dummy CROSSINK_SIMULATOR_SMOKE_TEST=1 CROSSINK_SIMULATOR_SMOKE_DOG_READING=1 \
  CROSSINK_SIMULATOR_SMOKE_BOOK=/books/font-prewarm-benchmark.epub .pio/build/simulator-X3/program
``` Merge into `main`, set `.github/crossink-version` to the
new tag, and run **Release PagePup** with "minor" and a note like "Now with
CrossInk 2.1.0".

## One-time setup (already done, or to do once)

- **Make the repository public:** Settings → General → Danger Zone → Change
  visibility. Releases and the website are only reachable by others once it is.
- **Turn on the website:** Settings → Pages → Build and deployment → Source:
  **GitHub Actions**. Then run Actions → Website → Run workflow once. The address
  is `https://haivathedog.github.io/PagePup/`.
- **Allow the workflows to publish:** Settings → Actions → General → Workflow
  permissions → **Read and write permissions**.

## What's where

| Path | What it is |
| --- | --- |
| `pagepup-tuning.yaml` | Every game number |
| `website/` | The download website; `make-a-pet.html` is the Pet Maker |
| `website/maker/` | The rooms the Pet Maker draws pets into (made from `assets/dog/pack/`) |
| `.github/workflows/release.yml` | Builds and publishes a release |
| `.github/workflows/pages.yml` | Publishes the website |
| `.github/workflows/ci.yml` | Checks each change: pet tests and an X3 build |
| `.github/workflows/crossink-watch.yml` | Weekly check for a new CrossInk release |
| `.github/crossink-version` | The CrossInk release PagePup is built on |
| `src/dog/` | Pet rules, save files and drawing |
| `src/activities/dog/` | The PagePup screens |
| `assets/dog/` | All pet art (CC BY-SA 4.0, see `assets/dog/LICENSE.md`) |
| `scripts/dog_art/compose_scenes.py` | Builds the SD-card art pack from `assets/dog/pack/` |
| `scripts/dog_art/make_pet.py` | The Pet Maker as a script, for drop-in pets |
| `docs/make-a-pet.md` | The guide for people making their own pets |
| `scripts/gen_pagepup_tuning.py` | Checks `pagepup-tuning.yaml` and turns it into code |
| `test/dog_engine/`, `test/dog_store/` | Tests for the pet rules and save files |
| `docs/dog-companion.md` | The full design notes: every rule and why |
| `lib/I18n/translations/english.yaml` | Every word PagePup shows on screen |

## Things worth knowing

- **Versions.** PagePup has its own version (1.0.0 first), set by the release
  workflow. "Check for Updates" on the reader only ever installs PagePup
  releases from this repository, never plain CrossInk.
- **Save files.** Pets are saved in `/.crosspoint/dog_*.bin` on the SD card. The
  format is versioned (now 9) and every older version still loads; see
  `docs/file-formats.md` before changing what's saved.
- **Pets other people make.** Drop-in pets need nothing from you: people make
  them with the Pet Maker and share the folder. If you change the room art in
  `assets/dog/pack/`, re-export the Pet Maker rooms too (see `docs/make-a-pet.md`,
  "For the maintainer"), or new pets will sit in the old room.
- **Surprises.** The rare pets (and how to get them) are kept out of the README
  and website on purpose. They're documented in `docs/dog-companion.md`.
- **Words on screen.** Change text in `lib/I18n/translations/english.yaml`.
  Keep lines short: the X3 screen fits about 46 characters.
- **Only the X3 is tested.** The code builds for other CrossInk readers, but
  PagePup has only been tried on the Xteink X3.
- **CrossInk underneath.** PagePup is CrossInk plus the pet. Its "What's New"
  screen still shows CrossInk's notes, and its own docs live in `docs/`.

## Building on a computer (for code changes)

```sh
git clone --recursive https://github.com/HaivaTheDog/PagePup.git
cd PagePup
pio run -e default          # the X3 firmware
pio run -e simulator-X3     # PagePup in a window on your computer
```

Pet tests:

```sh
cmake -S test -B build && cmake --build build --target DogEngineTest DogStoreTest
./build/dog_engine/DogEngineTest && ./build/dog_store/DogStoreTest
```

The tests use fixed numbers from `test/dog_engine/tuning.yaml`, so changing
`pagepup-tuning.yaml` never breaks them.

## Ideas not done yet

- Install straight from the website over USB (the build already makes
  `firmware.factory.bin`, the file a browser flasher needs; it needs testing on a
  real X3 before it's offered).
- PagePup's own "What's New" screen in place of CrossInk's.
- A "Reset PagePup" button in Settings.
- Show the pet card in the other Home themes (Lyra carousel, minimal, dashboard,
  cover grid).
- Outfits and toys: finishing a book already finds items; they need art.
