# Maintaining PagePup

A handoff note for whoever looks after PagePup: how to change the game, make a
release, update the website, and where everything lives. No programming needed
for the everyday jobs.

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
| `website/` | The download website |
| `.github/workflows/release.yml` | Builds and publishes a release |
| `.github/workflows/pages.yml` | Publishes the website |
| `.github/workflows/ci.yml` | Checks each change: pet tests and an X3 build |
| `src/dog/` | Pet rules, save files and drawing |
| `src/activities/dog/` | The PagePup screens |
| `assets/dog/` | All pet art (CC BY-SA 4.0, see `assets/dog/LICENSE.md`) |
| `scripts/dog_art/compose_scenes.py` | Builds the SD-card art pack from `assets/dog/pack/` |
| `scripts/gen_pagepup_tuning.py` | Checks `pagepup-tuning.yaml` and turns it into code |
| `test/dog_engine/`, `test/dog_store/` | Tests for the pet rules and save files |
| `docs/dog-companion.md` | The full design notes: every rule and why |
| `lib/I18n/translations/english.yaml` | Every word PagePup shows on screen |

## Things worth knowing

- **Versions.** PagePup has its own version (1.0.0 first), set by the release
  workflow. "Check for Updates" on the reader only ever installs PagePup
  releases from this repository, never plain CrossInk.
- **Save files.** Pets are saved in `/.crosspoint/dog_*.bin` on the SD card. The
  format is versioned (now 7) and every older version still loads; see
  `docs/file-formats.md` before changing what's saved.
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
