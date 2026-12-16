# Dog Companion — Design Spec

Status: agreed design, not yet implemented. Target: **Xteink X3 only** (`env:default`,
gated by `-DCROSSINK_DOG=1` and a setting). Personal fork feature — out of upstream
CrossInk scope (`SCOPE.md`: no games), so keep reader-code touch points minimal.

## 1. Dog

- Breeds (random on adoption): **Husky**, **Newfoundland**. Breed is an enum so the
  other three (Retriever, Corgi, Shiba) can be added later with art + one table row.
- Name: picked from a built-in list; button re-roll on adoption.
- Growth by lifetime pages read with this dog: **Puppy** 0–199, **Adult** 200–999,
  **Senior** 1,000+.
- Stats: Hunger 0–100, Happiness 0–100. Both decay **20/day** (computed from elapsed
  trusted time on boot/wake and while running).
- Moods: Happy / Okay / Hungry or Sad (a stat at 0) / Deceased.
- **Old age never kills.** A Senior can be **Retired** by choice → moves to the
  "Good Dogs" hall ("retired to a cozy cottage"), separate from the Cemetery.

## 2. Death

- Warning state starts when hunger reaches 0.
- Death after **120 hours continuously at 0 hunger** (no feed in between).
  From full, that is ~day 5 to empty + 5 days = ~day 10.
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

- +1 biscuit when a page turn moves past the furthest page previously reached in that
  book **and** the previous page was shown ≥ 3 s. Re-reading earns nothing.
- No anti-farming beyond that (font-size re-pagination etc. is accepted).
- Wallet cap: **150** biscuits. Pages read at the cap still count toward growth.

| Action | Cost | Effect |
|---|---|---|
| Feed | 8 | +25 hunger (blocked when hunger > 90) |
| Treat | 12 | +10 hunger, +25 happiness |
| Play | 10 | +30 happiness, −5 hunger |
| Pet/Brush | 0 | +5 happiness, 4 h cooldown |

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
- **Dog Care activity**: Feed / Treat / Play / Pet / Backpack / Pet Sitter / Cemetery /
  Good Dogs / Retire (Senior only).
- **Cemetery**: scrollable headstones — breed icon, name, final stage, days lived,
  total pages, favorite item.
- **Good Dogs hall**: same stats, portrait instead of headstone.
- **Adopt**: breed revealed, name re-roll, confirm.

## 8. Storage

- `/.crosspoint/dog_state.bin` — active dog, wallet, backpack, paid-out book hashes,
  furthest-page records. Versioned header. Written via the `TwoSlotFile` pattern
  (`src/activities/reader/TwoSlotFile.h`), debounced: on reader exit, sleep, and care
  actions — never per page turn.
- `/.crosspoint/dog_cemetery.bin`, `/.crosspoint/dog_retired.bin` — append-only records.
- Document layouts in `docs/file-formats.md` once implemented.

## 9. Art

- Placeholders now; real sprites later via `scripts/png_to_dog_sprites.py`.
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
| Book completed (TXT) | no setter found — to be located/added |
| Stats-screen completion edit | `src/activities/reader/BookStatsActivity.cpp:169` |
| Home theme | `src/components/themes/lyra/LyraTheme.cpp` |
| Settings | `src/CrossPointSettings.h`, `src/SettingsList.cpp` |

## 11. Build order

1. `src/dog/` pure logic (state, decay, economy, sitter, loot, backpack) + host tests in `test/`.
2. Persistence (`DogStore`).
3. Reader hooks (biscuits, loot).
4. Dog Care / Adopt / Cemetery / Good Dogs activities with placeholder sprites.
5. Lyra Home card.
6. Sprite converter script.
