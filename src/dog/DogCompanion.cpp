#include "DogCompanion.h"

#include <Arduino.h>
#include <Logging.h>
#include <TrustedTime.h>

#include "CrossPointSettings.h"
#include "DogStore.h"

#ifndef SIMULATOR
#include <esp_random.h>
#else
#include <random>
static uint32_t esp_random() { return std::random_device{}(); }
#endif

namespace dog::app {
namespace {

constexpr const char* TAG = "DOG";

PageCreditTracker gTracker;
LootOutcome gLoot;
bool gLootPending = false;
MemorialRecord gDeath{};
bool gDeathPending = false;

// FNV-1a: stable across boots and builds, so ledgers keep matching a book.
uint32_t hashPath(const std::string& path) {
  uint32_t h = 2166136261u;
  for (const char c : path) {
    h ^= static_cast<uint8_t>(c);
    h *= 16777619u;
  }
  return h ? h : 1;
}

// Seconds east of UTC from the clock offset in Settings (15-minute steps).
int localOffsetSeconds() {
  const int q = SETTINGS.clockUtcOffsetQ > 104 ? 104 : static_cast<int>(SETTINGS.clockUtcOffsetQ);
  return (q - 48) * 15 * 60;
}

LocalClock localClock() {
  LocalClock clock;
  const uint32_t t = now();
  if (t == 0) return clock;
  const int64_t local = static_cast<int64_t>(t) + localOffsetSeconds();
  if (local <= 0) return clock;
  clock.valid = true;
  clock.day = static_cast<uint32_t>(local / kSecondsPerDay);
  clock.minute = static_cast<uint16_t>(local % kSecondsPerDay / 60);
  return clock;
}

}  // namespace

bool enabled() { return SETTINGS.dogCompanion != 0; }

uint32_t now() {
  const int64_t t = trustedtime::trustedNow();
  if (t <= 0 || t > 0xFFFFFFFFll) return 0;
  return static_cast<uint32_t>(t);
}

uint32_t random32() { return esp_random(); }

void begin() {
  DOG_STORE.load();
  tickNow();
  DOG_STORE.saveIfDirty();
}

void tickNow() {
  DogState& s = DOG_STORE.state();
  if (!s.hasDog) return;
  const uint32_t before = s.lastTickTime;
  const TickOutcome out = tick(s, now());
  if (out.died) {
    LOG_INF(TAG, "Dog %u died after %u days", s.nameIndex, out.record.daysLived);
    DOG_STORE.appendMemorial(out.record);
    gDeath = out.record;
    gDeathPending = true;
    DOG_STORE.save();
    return;
  }
  if (s.lastTickTime != before) DOG_STORE.markDirty();
}

void notePageShown(const std::string& bookPath, const uint32_t position) {
  if (!enabled()) return;
  DogState& s = DOG_STORE.state();
  const uint32_t hungerBefore = s.hungerSeconds;
  const uint32_t happinessBefore = s.happinessSeconds;
  const bool credited = dog::notePageShown(s, gTracker, hashPath(bookPath), position, millis(), localClock());
  // Reading drain changes the stats too; the save itself waits for reader exit.
  if (credited || s.hungerSeconds != hungerBefore || s.happinessSeconds != happinessBefore) DOG_STORE.markDirty();
}

void bookCompleted(const std::string& bookPath) {
  if (!enabled()) return;
  tickNow();
  const LootOutcome out = onBookCompleted(DOG_STORE.state(), hashPath(bookPath), random32());
  if (out.result == LootResult::Added || out.result == LootResult::BackpackFull) {
    gLoot = out;
    gLootPending = true;
    LOG_INF(TAG, "Book finished: loot item %u, %u books with this pet", static_cast<unsigned>(out.item),
            DOG_STORE.state().booksFinished);
    commit();
  }
}

void readerClosed() { gTracker.reset(); }

void flush() {
  if (!DOG_STORE.saveIfDirty()) LOG_ERR(TAG, "Deferred dog save failed");
}

void commit() {
  if (!DOG_STORE.save()) LOG_ERR(TAG, "Dog save failed");
}

LootOutcome takeLootAnnouncement() {
  gLootPending = false;
  return gLoot;
}

bool hasLootAnnouncement() { return gLootPending; }

bool takeDeathAnnouncement(MemorialRecord& out) {
  if (!gDeathPending) return false;
  out = gDeath;
  gDeathPending = false;
  return true;
}

Breed nextAdoptionBreed() {
  uint32_t deaths[kPetRockDeaths] = {};
  uint8_t deathCount = 0;
  MemorialRecord record{};
  for (; deathCount < kPetRockDeaths; ++deathCount) {
    if (!DOG_STORE.readMemorial(MemorialKind::Deceased, deathCount, record)) break;
    deaths[deathCount] = record.endTime;
  }
  const uint32_t newestRetirement = DOG_STORE.readMemorial(MemorialKind::Retired, 0, record) ? record.endTime : 0;
  if (petRockDue(deaths, deathCount, newestRetirement)) return Breed::PetRock;
  return rollBreed(random32());
}

bool isNight() {
  const LocalClock clock = localClock();
  if (!clock.valid) return false;
  return clock.minute >= 20 * 60 || clock.minute < 6 * 60;
}

}  // namespace dog::app
