#pragma once

#include <cstdint>

#include "DogState.h"

// Pure game rules for the dog companion. No I/O, no clock, no RNG: callers pass
// the trusted wall-clock time (epoch seconds, 0 = untrusted), a millisecond
// counter for page dwell, and random rolls. That keeps every rule host-testable.
//
// Call tick() before reading stats or performing an action so decay is current.
namespace dog {

// ---- Lifecycle -----------------------------------------------------------

// Starts a new dog. Inventory and ledgers are kept (death already wiped the
// inventory; retirement intentionally keeps it).
// For Breed::Custom pass the pet's details; any other breed clears them.
void adopt(DogState& s, Breed breed, uint8_t nameIndex, uint32_t now, const CustomPet* custom = nullptr);
// The pet's name: a custom pet's fixed name, else the name list entry.
const char* petName(const DogState& s);
// A memorial's name. A custom pet's fixed name is only known while `s.custom`
// still describes it (until the next adoption); otherwise the list entry.
const char* memorialName(const MemorialRecord& r, const DogState& s);
// A dog breed, or a chameleon one time in kChameleonOdds.
Breed rollBreed(uint32_t roll);
// True when the newest kPetRockDeaths cemetery entries are all newer than the
// newest retirement: the next adoption is a pet rock. `deathTimes` is newest
// first; `newestRetirement` is 0 when nobody has retired.
bool petRockDue(const uint32_t* deathTimes, uint8_t deathCount, uint32_t newestRetirement);
// A name for a new pet of this breed: the chameleon is always Reverie, and a
// Newfoundland (Grim) or Husky (Haiva) gets its special name one time in
// kSpecialNameOdds. Everyone else picks from the ordinary names.
uint8_t rollName(Breed breed, uint32_t roll);
// A different name than `current`, by the same rules. The chameleon keeps
// Reverie, so its name never changes.
uint8_t rerollName(Breed breed, uint8_t current, uint32_t roll);

struct TickOutcome {
  bool died = false;
  MemorialRecord record{};  // valid when died
};

// Applies decay up to `now`. With now == 0 (untrusted clock) nothing changes.
// A pet rock never gets hungry or sad and never dies.
// While the pet sitter is on, time passes without any effect. Between
// kNightStartHour and kNightEndHour local time (`utcOffset` seconds east of UTC)
// the pet sleeps and everything drains kNightDrainDivisor times slower. On death
// the active dog, biscuits and all items are wiped and the record is returned for
// the cemetery.
// kNoLocalTime: the caller does not know local time, so there is no night.
constexpr int32_t kNoLocalTime = INT32_MIN;
TickOutcome tick(DogState& s, uint32_t now, int32_t utcOffset = kNoLocalTime);

bool canRetire(const DogState& s);
// Precondition: canRetire(s). Keeps biscuits and items.
MemorialRecord retire(DogState& s, uint32_t now);

// ---- Read-only views -----------------------------------------------------

uint8_t hungerPoints(const DogState& s);
uint8_t happinessPoints(const DogState& s);
// From pages read, but never below the furthest stage this pet reached.
Stage stageOf(const DogState& s);
// Local night seconds in [0, local) (local = epoch seconds + UTC offset).
uint32_t nightSecondsBefore(int64_t local);
Mood moodOf(const DogState& s);
// Seconds left before death while starving; 0 when not starving.
uint32_t secondsUntilDeath(const DogState& s);
Item favoriteItem(const DogState& s);
bool petReady(const DogState& s, uint32_t now);
// Which pose the scene shows. In order: asleep while the sitter is on, happy
// right after a care action, sad when hungry or sad, asleep at night,
// otherwise standing or sitting (alternating by the hour so it changes).
Pose choosePose(const DogState& s, bool night, bool justCaredFor, uint32_t now);

// ---- Care ------------------------------------------------------------------

enum class CareAction : uint8_t { Feed, Treat, Play, Pet };
enum class CareResult : uint8_t {
  Ok,
  NoDog,
  SitterActive,
  NotEnoughBiscuits,
  TooFull,        // the stat this action raises is already high
  TooHungry,      // Play would push a nearly-empty dog toward starving
  Cooldown,       // Pet used too recently
  NoTrustedTime,  // Pet needs a trusted clock for its cooldown
};

uint16_t costOf(CareAction action);
CareResult perform(DogState& s, CareAction action, uint32_t now);

void setSitter(DogState& s, bool on, uint32_t now, int32_t utcOffset = kNoLocalTime);

// ---- Reading ---------------------------------------------------------------

// RAM-only reader session state (not persisted).
struct PageCreditTracker {
  bool active = false;
  uint32_t bookHash = 0;
  uint32_t position = 0;
  uint32_t shownAtMs = 0;
  void reset() { active = false; }
};

// Local calendar position for the day- and hour-based achievements. Invalid
// (untrusted clock) skips them; nothing else depends on it.
struct LocalClock {
  bool valid = false;
  uint32_t day = 0;     // days since the epoch in local time
  uint16_t minute = 0;  // minute of the local day, 0..1439
};

// True when `to` is the page right after `from` (or the start of the next
// chapter): a plain page turn rather than a jump. Exposed for tests.
bool isNextPage(uint32_t from, uint32_t to);

// Call after each page is displayed. `position` must increase monotonically
// through the book (e.g. spineIndex << 16 | pageInSection for EPUB). When the
// reader moves forward off a page that was shown for at least kPageDwellMs
// and has never paid before (wherever it is in the book: pages skipped by a
// jump ahead still pay when read), that page counts toward a biscuit (one per
// kPagesPerBiscuit pages, wallet capped)
// and counts toward growth and achievements. Returns true when a page was
// credited.
bool notePageShown(DogState& s, PageCreditTracker& t, uint32_t bookHash, uint32_t position, uint32_t nowMs,
                   const LocalClock& clock = LocalClock{});

// ---- Loot & backpack -----------------------------------------------------

enum class LootResult : uint8_t { None, AlreadyPaid, Added, BackpackFull };
struct LootOutcome {
  LootResult result = LootResult::None;
  Item item = Item::None;
};

// Call when a book is marked finished. Counts toward the book achievements and
// pays one random item per book, ever.
// With a full backpack the item becomes pendingItem (replacing any older one).
LootOutcome onBookCompleted(DogState& s, uint32_t bookHash, uint32_t roll);
Item rollItem(uint32_t roll);

// Pending loot: discard backpack[index] (refund) and keep the new item, or skip it.
bool keepPendingByDiscarding(DogState& s, uint8_t backpackIndex);
void skipPending(DogState& s);

// Discard a backpack item for a refund (wallet capped).
bool discardItem(DogState& s, uint8_t backpackIndex);
// Equip backpack[index]; whatever was in that slot takes its backpack place.
bool equipFromBackpack(DogState& s, uint8_t backpackIndex);
// Needs a free backpack place.
bool unequip(DogState& s, Slot slot);
uint8_t backpackFreeCount(const DogState& s);

// ---- Achievements --------------------------------------------------------

// Whether this pet earned `a` (shown on the shelf), or any pet ever did (a shadow).
bool hasEarned(const DogState& s, Achievement a);
bool everEarned(const DogState& s, Achievement a);
// Achievements earned since the shelf was last opened; clear with markShelfSeen().
uint32_t unseenAchievements(const DogState& s);
void markShelfSeen(DogState& s);
uint8_t earnedCount(const DogState& s);

}  // namespace dog
