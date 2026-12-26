#pragma once

#include <cstdint>
#include <string>

#include "DogEngine.h"

// App-facing glue for the dog companion: owns the trusted clock, randomness,
// the page-credit tracker and when DogStore saves. Activities and readers call
// these instead of the engine directly.
namespace dog::app {

// Load saved state and apply decay since the last run. Call once at boot,
// after trustedtime::init() and the SD card are ready.
void begin();
// Whether the feature is turned on in Settings.
bool enabled();

// Trusted epoch seconds, or 0 when the clock cannot be trusted.
uint32_t now();
// Apply decay up to now; records a death in the cemetery. Cheap; call when
// entering dog screens and the Home screen.
void tickNow();

// ---- Reader hooks -----------------------------------------------------------
// Call after a page is displayed (render path: RAM only, no SD access).
// `position` must grow through the book.
void notePageShown(const std::string& bookPath, uint32_t position);
// Call when a book is marked finished (main loop). Saves immediately.
void bookCompleted(const std::string& bookPath);
// Forget the current page so the next book starts cleanly (reader exit).
void readerClosed();

// Save if anything changed. Call on reader exit and before sleep.
void flush();
// Main loop: save every kSaveEveryPages paid pages, so a crash or a flat
// battery mid-book loses at most that much reading.
void saveIfDue();
// Save now (after care actions, adoption, etc.).
void commit();

// Loot earned since the user last saw it (shown once on Home / Dog Care).
LootOutcome takeLootAnnouncement();
bool hasLootAnnouncement();
// A death recorded at the last tick that the user has not seen yet.
bool takeDeathAnnouncement(MemorialRecord& out);

uint32_t random32();

// The breed for the next adoption: a pet rock after kPetRockDeaths deaths in a
// row, otherwise a random roll (with the rare chameleon). Reads the memorial
// files; call from the main loop, not during render.
Breed nextAdoptionBreed();
// Local 20:00-06:00 by the clock offset in Settings; false when untrusted.
bool isNight();
// Seconds east of UTC from the clock offset in Settings (night drain uses it).
int32_t utcOffsetSeconds();

}  // namespace dog::app
