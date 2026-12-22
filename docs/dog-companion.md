# Dog Companion — Design Spec

Status: agreed design, not yet implemented. Target: **Xteink X3 only** (`env:default`,
gated by `-DCROSSINK_DOG=1` and a setting). Personal fork feature — out of upstream
CrossInk scope (`SCOPE.md`: no games), so keep reader-code touch points minimal.

## 1. Dog

- Breeds (random on adoption): **Husky**, **Newfoundland**. Breed is an enum so the
  other three (Retriever, Corgi, Shiba) can be added later with art + one table row.
- Name: picked from a built-in list; button re-roll on adoption.
- Growth by lifetime pages read with this dog: **Puppy** 0–399, **Adult** 400–1,199,
  **Senior** 1,200+. A pet never grows backwards: the save keeps the furthest stage
  reached (`stageReached`, save version 6), so retuning the thresholds is safe.
- Stats: Hunger 0–100, Happiness 0–100. Both decay **150/day** (full to empty in
  16 hours; see section 16) (computed from elapsed trusted time on boot/wake and
  while running).
- Moods: Happy / Okay / Hungry or Sad (a stat at 0) / Deceased.
- **Old age never kills.** A Senior can be **Retired** by choice → moves to the
  **The Farmhouse** ("moved to The Farmhouse"), separate from the Cemetery. The pet
  rock is instead "released to the garden" (same list, different wording).

## 2. Death

- Warning state starts when hunger reaches 0.
- Death after **24 hours continuously at 0 hunger** (no feed in between).
  From full, that is 16 hours to empty + 24 hours starving = dead after 40 hours.
- On death: **all items are lost** (equipped and backpack), **biscuits reset to 0**.
  Dog is appended to the Cemetery; then Adopt New Dog.
- On retirement: items and biscuits carry over to the next dog.

## 3. Time

- Use `trustedtime::trustedNow()` (`lib/TrustedTime/`, seeded from the X3 DS3231 via
  `lib/hal/HalClock`). No new RTC code.
- If trusted time is unavailable (returns 0), **pause all decay**. Never kill a dog
  on an untrusted clock.

## 4. Pet Sitter mode

- Toggle on the Dog Care screen. Available any time, including while starving.
- While on, **everything freezes exactly as is**: hunger, happiness, the 120 h death
  countdown, growth. No top-up on return.
- While on: books earn **no biscuits** and **no loot**; care actions are locked.
- Home card shows a "With sitter" badge instead of the dog's mood.

## 5. Page Biscuits

- +1 biscuit for each page the first time it is read: turning forward off a page that was
  shown ≥ 3 s and has never paid before. Re-reading earns nothing. Pages anywhere in the
  book count, so an accidental jump ahead never locks out the pages in between (see 23).
- No anti-farming beyond that (font-size re-pagination etc. is accepted).
- Wallet cap: **250** biscuits. Pages read at the cap still count toward growth.

| Action | Cost | Effect |
|---|---|---|
| Feed | 8 | +25 hunger (blocked when hunger > 90) |
| Treat | 12 | +10 hunger, +25 happiness |
| Play | 10 | +30 happiness, −5 hunger |
| Pet/Brush | 0 | +5 happiness, 2 h cooldown |

Upkeep ≈ 16 biscuits/day.

## 6. Loot & gear

- Finishing a book awards 1 random item from the 12-item catalog. **Once per book**
  (record a book-path hash of paid-out books, so toggling "completed" can't re-pay).
- Slots (all three equipped at once):
  - **Toy** (beside dog): Tennis Ball, Rope Tug, Plush Squirrel, Squeaky Bone
  - **Wearable** (on dog): Plaid Bandana, Bow Tie, Little Crown, Knitted Beanie
  - **Comfort** (behind/under dog): Plush Bed, Cozy Blanket, Fancy Bowl, Doghouse Banner
- **Items never wear out.** Backpack holds **6** + 3 equipped; swap freely.
- Loot with a full backpack: discard one (refund **10** biscuits, capped by wallet) or
  skip the new item.
- Track pages-equipped per item, for the Cemetery's "favorite item".

## 7. Screens

- **Home card** (Lyra, the default theme, first): sprite + equipped overlays, mood,
  biscuits. Drawing lives in one `drawDogCard()` so other themes can opt in later.
- **Dog Care activity**: Feed / Treat / Play / Pet / Shelf / Pet Sitter / Cemetery /
  The Farmhouse / Retire (Senior only).
- **Cemetery**: scrollable headstones — breed icon, name, final stage, days lived,
  total pages, favorite item.
- **The Farmhouse**: retired pets; same stats, portrait instead of headstone.
- **Adopt**: breed revealed, name re-roll, confirm.

## 8. Storage

- `/.crosspoint/dog_state.bin` — active dog, wallet, backpack, paid-out book hashes,
  per-book read-page ledgers. Versioned header. Written via the `TwoSlotFile` pattern
  (`src/activities/reader/TwoSlotFile.h`), debounced: on reader exit, sleep, and care
  actions — never per page turn.
- `/.crosspoint/dog_cemetery.bin`, `/.crosspoint/dog_retired.bin` — append-only records.
- Layouts are documented in `docs/file-formats.md` (Dog companion files).

## 9. Art

- The art in `assets/dog/` was generated with PixelLab (1-bit palette), picked by hand,
  and snapped to pure black, white and transparent. `scripts/png_to_dog_sprites.py` turns
  it into `src/dog/DogSprites.{h,cpp}`. Replace a PNG (same size) and rerun the converter.
  The 12x12 icons and the breed and mood badges are still hand-drawn placeholders.
- `scripts/dog_art/make_placeholder_sprites.py` draws the original placeholders; it refuses
  to run over real art unless given `--overwrite`.
- Six dogs (2 breeds x 3 stages), 64x64, one pose each; mood is a badge in the corner.
  Toys and wearables are overlays; comfort items are 112x64 scene layers behind the dog
  (dog at x=20, toy at x=86). Wearables use one 16x16 size for every stage.
- 1-bit sprites with a **separate mask plane** so overlays can paint white over a dark
  dog. Per breed × stage anchor points for wearables. `static const` tables (flash).

## 10. Integration points (current code)

| Hook | Location |
|---|---|
| Forward page turn (EPUB) | `src/activities/reader/EpubReaderActivity.cpp:6602` (`pluginEvents.noteTurn(true)`) |
| Forward page turn (TXT) | `src/activities/reader/TxtReaderActivity.cpp:355` |
| Forward page turn (XTC) | `src/activities/reader/XtcReaderActivity.cpp:528` |
| Book completed (EPUB) | `EpubReaderActivity::setBookCompleted` — `EpubReaderActivity.cpp:6222` |
| Book completed (XTC) | `XtcReaderActivity::setBookCompleted` — `XtcReaderActivity.cpp:820` |
| Book completed (TXT) | none: TXT books earn biscuits but no loot |
| Stats-screen completion edit | `src/activities/reader/BookStatsActivity.cpp:169` |
| Home theme | `src/components/themes/lyra/LyraTheme.cpp` |
| Settings | `src/CrossPointSettings.h`, `src/SettingsList.cpp` |

## 11. Build order

1. `src/dog/` pure logic (state, decay, economy, sitter, loot, backpack) + host tests in `test/`.
2. Persistence (`DogStore`).
3. Reader hooks (biscuits, loot).
4. Dog Care / Adopt / Cemetery / The Farmhouse activities with placeholder sprites.
5. Lyra Home card.
6. Sprite converter script.

## 12. Rule details settled during implementation

- Feed is refused above 90 hunger; Play above 90 happiness or at 5 hunger or less;
  Treat only when both stats are above 90.
- If the backpack is full, a newer found item replaces an older undecided one.
- Books finished while the sitter is on are not marked as looted, so they can still
  give an item later.
- The per-book page and loot ledgers are shared across dogs, so a new dog can't
  re-earn a book that was already paid out.

## 13. Art picks (PixelLab, seeds in `scripts/dog_art/pixellab_prompts.json`)

| Asset | Prompt key / option |
|---|---|
| Husky puppy / adult / senior | `husky_puppy` 0, `husky_adult` 0, `husky_senior2` 9 |
| Newfoundland puppy / adult / senior | `newf_puppy` 9, `newf_adult` 7, `newf_senior` 3 |
| Toys | tennis ball 9, rope tug 0, plush squirrel 2, squeaky bone 0 |
| Wearables | bandana (`wear_plaid_bandana2`) 3, bow tie 10, crown 0, beanie 2 |
| Comfort | bed 14, blanket (`comfort_cozy_blanket2`) 8, bowl 7, banner 0 |
| Icons | headstone 22, cottage portrait 13, sitter suitcase (`icon_sitter2`) 2 |

| Dalmatian puppy / adult / senior | `dalmatian_puppy` 11, `dalmatian_adult` 2, `dalmatian_senior` 0 |
| Corgi puppy / adult / senior | `corgi_puppy` 1, `corgi_adult` 1, `corgi_senior` 4 |
| Golden Retriever puppy / adult / senior | `golden_retriever_puppy` 5, `golden_retriever_adult` 8, `golden_retriever_senior` 0 |
| Chameleon hatchling / adult / senior | `chameleon_puppy` 9, `chameleon_adult` 0, `chameleon_senior` 3 |
| Pet rock | `pet_rock` 1 |
| Breed icons (16x16) | husky 0, newfoundland 0, dalmatian 6, corgi 0, golden 8, chameleon 5, rock 0 |
| Rooms | hand-composed in 1-bit; the paw picture is cropped from `room_day` 2 |

Candidates for reaction poses later: `husky_puppy` 1 and 6 (tail wagging, mouth open).

## 14. More companions

- **Breeds:** Husky, Newfoundland, Dalmatian, Corgi and Golden Retriever. An adoption
  rolls one of the five at random.
- **Chameleon:** one adoption roll in 100 is a chameleon instead ("Hatchling" at the
  first stage). It follows the normal dog rules.
- **Pet rock:** if the 3 newest cemetery entries are all newer than the newest
  retirement (3 deaths in a row), the next adoption is a pet rock. It is always at 100
  hunger and happiness, never dies, earns biscuits, finds items, wears them, and can
  retire at any time. Retiring it ends the streak. This is computed from the memorial
  files, so the save format did not change.
- Backing out of the adoption screen and coming back rolls again, so a determined
  player can fish for a breed (or the chameleon). The pet rock cannot be dodged.
- **Room:** the Dog screen draws a room behind the scene (plank floor, dotted
  wallpaper, a paw picture, a window). The window shows a sun by day and a moon and
  stars from 20:00 to 06:00 local time (Settings clock offset). The Home card leaves
  the room out.

## 15. SD scene pack and poses

The built-in 112x64 sprites were too small for the art to read well, so the Dog
screen now prefers finished 480x288 scenes from the SD card (format in
`docs/file-formats.md`, "Dog scene pack"). Each one is a PixelLab room
(`assets/dog/pack/room_day.png`, 240x144) with one pet pose composited at 2x by
`scripts/dog_art/compose_scenes.py`; the night version blacks out the window glass
and adds a moon and stars. Puppies are drawn at about 60% of adult size.

- **Pet sitter:** the pet is away, so the screen shows the empty room
  (`room_<day|night>.bmp`); the built-in fallback draws only the room and sitter badge.
- **Backpack hidden:** the Backpack row, the loot message and the backpack-full swap
  screen are off (`kShowBackpack` in `DogActivity.cpp`). Items are still found and
  kept, so turning it back on later restores everything.
- **Home menu:** the entry is called PagePup and uses Lucide's `paw-print` icon.
- **Poses** (`dog::choosePose`): right after a successful
  care action it is happy; hungry or sad shows the sad pose; at night it sleeps; okay
  sits; otherwise it alternates stand and sit by the hour.
- **Items are paused in the scene:** pack scenes do not draw wearables, toys or
  comfort items. The economy, loot and backpack are unchanged; the built-in sprite
  fallback still draws them.
- **Art:** every dog breed and the chameleon has 15 poses (3 stages x 5 poses) in
  `assets/dog/pack/pets/`; the chameleon always sits on a branch on a little stand.
  The pet rock has `stand`, `happy` and `sleep` (`pets/pet_rock_<pose>.png`, used for
  every stage; it never sits or mopes, so those fall back to `stand`).
- **Making more:** each pet's adult stand was generated first (style: the Husky stand,
  reference: the pet's built-in sprite), then every other pose used that stand as both
  style and reference. Adult and senior poses use a 64 px canvas, puppies 52 px; at
  PixelLab's pricing a 64 px job costs about 10 generations and an 85 px one about 15.
- **Compositing:** the builder closes broken outlines (white silhouette edge pixels
  turn black) and clears a 2 px white gap around the pet so it reads against the rug.
- **Build the pack:** `python3 scripts/dog_art/compose_scenes.py OUT --preview DIR`,
  then copy `OUT` to the SD card as `/dog/`.

## 16. More attention, and the Shelf

Playtesting asked for a pet that needs looking after more often, and for rewards
that are about reading rather than outfits.

- **Decay:** 150 points a day (`kSecondsPerPoint` 576): a full pet is empty after
  16 hours, then starves (Hungry, sad pose) and dies 24 hours after reaching
  zero, 40 hours from full. A fresh pet at 80 runs out in about 13 hours.
- **Earning:** 1 biscuit per new page (`kPagesPerBiscuit`; tried 5, 3 and 2 per biscuit), counted from the
  pet's lifetime page total so no extra save field is needed.
- **No reading drain.** An earlier build drained stats 6x as fast while reading;
  it was dropped as too punishing next to the faster base decay.
- **Wallet cap 250** so a reading session can bank about two days of food.
- **Pet & Brush** every 2 hours.
- **The Shelf** replaces the Backpack row. Twelve achievements, each a small 40x40
  item drawn at 2x on a 4x3 bookshelf (`src/dog/DogTrophies.*`, generated from
  `assets/dog/trophies/` by `scripts/dog_art/png_to_trophies.py`):

  | Achievement | Item |
  | --- | --- |
  | Finish a book together | Dog Bookend |
  | 100 / 500 / 1,000 pages together | Chewed Bookmark / Golden Bone / Good Dog Trophy |
  | Finish 5 books together | Paw-Print Books |
  | Read 7 local days in a row | Tiny Doghouse |
  | Read 50 pages in one local day | Tennis Ball |
  | Read between 22:00 and 04:00 | Reading Lamp |
  | Read between 04:00 and 07:00 | Puppy Mug |
  | Grow into an adult / a senior | Puppy Photo / Grey-Muzzle Portrait |
  | Never hit 0 hunger for 7 days (sitter time excluded) | Well-Fed Bowl |

  Books count once each, using the same paid-out ledger as loot. Day and hour
  achievements need a trusted clock and use the Settings clock offset.
- **Losing the shelf:** death and retirement empty the pet's shelf. `everEarned`
  remembers every achievement any pet reached, and those spots show a dithered
  shadow of the item. Spots nobody has earned show a question mark.
- **Telling the player:** a new item shows "New on your shelf" on the Dog screen and
  "New on the shelf!" on the Home card until the Shelf is opened. The Shelf opens on
  the newest item.
- **Loot:** finishing a book still rolls a backpack item in the background (the
  backpack stays hidden), so nothing is lost if it comes back.


## 17. Home card and small wording fixes

- The Home card (rounded, 2px border) shows the room scene at 2x on the left.
  On the right: the name, the mood with its icon (or a black alert pill:
  "Starving! N h left", "New shelf item!"), Hunger and Happiness as filled bars
  with their icons and values, and the biscuit count.
- The Pet & Brush cooldown says "<name> just had cuddles. Again in N min."
- The chameleon passes as "A... puppy?" ("What a weird-looking dog...") on the
  adoption screen, and is revealed as a chameleon once adopted.
- The pet rock's retire row reads "Release to the Garden".
- While the sitter has the pet, the room stands empty and the Home card's mood
  line reads "At the sitter" beside the suitcase icon.
- The Home card always draws the pet on plain white, even while the sitter has
  it; only the mood line ("At the sitter") tells.
- The built-in rooms (`assets/dog/rooms/`, 112x64) are the pack room shrunk by
  `scripts/dog_art/make_builtin_rooms.py`. Without the SD pack, the PagePup
  screen shows that room only while the pet is away; a pet is drawn on white.

## 18. Special names

Names are indices into one table (`src/dog/DogNames.*`): 40 ordinary names, then
special ones appended so saved indices never move (Reverie 40, Zero 41, Grim 42,
Haiva 43).

- The chameleon is always **Reverie**; New Name keeps it.
- A Newfoundland is named **Grim**, and a Husky **Haiva**, one roll in 10
  (`kSpecialNameOdds`), against 2.5% for any one ordinary name. Other breeds
  never get a special name.
- **Zero** is the hedgehog's only name (section 19).

## 19. The hedgehog

A rare pet earned by reading, never rolled at random (`Breed::Hedgehog` = 7).

- **Unlock:** when a pet leaves (retires or dies) with all 12 achievements on
  its shelf, `DogState::hedgehogDue` is set and the next adoption is a hedgehog,
  ahead of the pet rock. Adopting it clears the flag; filling the shelf again
  earns another. When the 12th item arrives the pet screen hints "Shelf full! A
  surprise awaits your next pet." without naming it.
- **Name:** always **Zero**; New Name keeps it. The baby stage is a **Hoglet**.
- **Adoption:** "What's this? Your reading earned a surprise!", then "Zero
  curls up in a happy ball. Welcome home!" Status lines stay under about 46
  characters so they fit one line on the X3.
- **Art:** PixelLab, two looks to save generations: a 32 px hoglet and a 40 px
  grown-up that the senior stage reuses (`assets/dog/pack/pets/hedgehog_*`,
  copied to the senior names). Firmware sprites `assets/dog/dogs/hedgehog_*.png`
  are the stand poses on the 64x64 canvas; the 16x16 breed icon is hand-drawn.
  Smaller than the dogs on purpose.
- Decay, care, biscuits and achievements are the same as for a dog.

## 20. Night sleep and the longer puppy stage

- From 20:00 to 06:00 local time (`kNightStartHour`, `kNightEndHour`, Settings
  clock offset) the pet sleeps and hunger, happiness and the starving clock run
  4 times slower (`kNightDrainDivisor`). Ten night hours cost 2.5 hours of drain,
  so a full pet lasts about 16 waking hours plus the night.
- `tick()` takes the UTC offset; without one (`kNoLocalTime`) there is no night.
  Unspent night seconds carry to the next tick so frequent ticks stay exact.
- Puppy until 400 pages (was 200), adult until 1,200 (was 1,000).
- Save version 6 stores `stageReached`. Older saves get it from the old
  thresholds, so a pet that was already grown stays grown.
- One biscuit per new page again; the faster daytime drain stays.

## 21. Tuning file and save version 7

- Every game number lives in `pagepup-tuning.yaml` at the repository root.
  `scripts/gen_pagepup_tuning.py` (a PlatformIO `pre:` script) checks each value
  against a safe range and writes `include/PagePupTuning.h` (not committed);
  `DogTypes.h` and `DogNames.h` read their constants from it.
- The host tests build their own header from `test/dog_engine/tuning.yaml`, so
  they test the rules with fixed numbers whatever the live tuning says.
- `biscuits_per_finished_book` (default 0) pays bonus biscuits the first time
  each book is finished with the current pet.
- Save version 7 appends `secondsPerPoint`, the decay rate the stat seconds were
  written at. Loading under another rate rescales them so the pet keeps its
  points; versions 2 to 6 (one field shorter) use their fixed historical rates.
- Wi-Fi updates (Settings > Check for Updates) read
  `HaivaTheDog/PagePup` releases, never CrossInk's, and the version is PagePup's
  own (`[crossink] version` in `platformio.ini`, 1.0.0 first).

## 22. Drop-in pets and save version 8

- Anyone can make a pet without touching the firmware: draw it, turn it into a
  folder with the website's Pet Maker (`website/make-a-pet.html`) or
  `scripts/dog_art/make_pet.py`, and copy it to `/dog/pets/<id>/`. The
  creator guide is `docs/make-a-pet.md`; the format is in `docs/file-formats.md`.
- The adopt screen gains **Choose Another Pet** when any drop-in pets are
  installed. It cycles from the pet the shelter rolled through each drop-in pet
  and back. It is hidden when the adoption is an earned pet (rock or hedgehog).
- A drop-in pet is `Breed::Custom` plus `DogState::custom` (folder id, species,
  baby-stage word, optional fixed name), copied in at adoption so render never
  reads `pet.txt` and the pet keeps its words if the folder goes away. It plays
  by the same rules as a dog: no special odds, names from the usual list unless
  `name=` fixes one. It wears nothing (there are no anchor points for its art).
- Scenes load through `SceneBuffer::loadCustom` with wide fallbacks, so a single
  drawing makes a whole pet. Home card art (`card_<stage>.bmp`, 64x64) loads in
  `app::tickNow()` into a 512-byte static buffer; until it loads, or without it,
  the card shows the built-in husky.
- Memorials of drop-in pets keep their words in `dog_custom_memorials.bin`.
- Save version 8 appends `custom` (60 bytes). Version 7 files still load.

## 23. Every page pays once, wherever it is (save version 9)

- Until version 8 each book kept only its furthest paid page, so a jump ahead
  (a peek at the ending, a wrong tap in the contents, a search result) locked
  out every page between there and where the reader really was.
- Each book now keeps up to `kLedgerRanges` (3) stretches of paid pages in
  `DogState::ledger` (ring of `kLedgerBooks`, 32). A page pays when it is not
  in any stretch. A plain page turn (`isNextPage`: the next page, or the first
  page of one of the next two chapters) records the whole step, so reading on
  across chapters stays one stretch; after a jump only the page itself is
  recorded. Stretches that meet are joined.
- With every slot in use, the stretch being read replaces the shortest one;
  that forgotten stretch could pay once more if reread, which never hurts.
- A page redrawn while it is showing keeps its 3-second timer (menus, status
  bar and refreshes used to restart it).
- Save version 9 appends the ledger. Older saves start it empty, so every page
  pays once more after the update; that also frees any book an old jump locked.
  The version 1 to 8 `progress` array stays in place, unused, as `legacyProgress`.

