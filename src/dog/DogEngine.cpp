#include "DogEngine.h"

#include <cstring>

#include "DogNames.h"

namespace dog {
namespace {

constexpr uint32_t pointsToSeconds(const uint8_t points) { return points * kSecondsPerPoint; }

// Rounds up so a stat reads 0 only once it is truly empty.
uint8_t secondsToPoints(const uint32_t seconds) {
  const uint32_t points = (seconds + kSecondsPerPoint - 1) / kSecondsPerPoint;
  return static_cast<uint8_t>(points > kStatMaxPoints ? kStatMaxPoints : points);
}

void addStat(uint32_t& stat, const uint8_t points) {
  stat += pointsToSeconds(points);
  if (stat > kStatMaxSeconds) stat = kStatMaxSeconds;
}

void subStat(uint32_t& stat, const uint8_t points) {
  const uint32_t delta = pointsToSeconds(points);
  stat = stat > delta ? stat - delta : 0;
}

void addBiscuits(DogState& s, const uint16_t amount) {
  const uint32_t total = static_cast<uint32_t>(s.biscuits) + amount;
  s.biscuits = static_cast<uint16_t>(total > kWalletCap ? kWalletCap : total);
}

uint16_t daysBetween(const uint32_t start, const uint32_t end) {
  if (start == 0 || end <= start) return 0;
  const uint32_t days = (end - start) / kSecondsPerDay;
  return static_cast<uint16_t>(days > 0xFFFF ? 0xFFFF : days);
}

MemorialRecord makeRecord(const DogState& s, const MemorialKind kind, const uint32_t endTime) {
  MemorialRecord r{};
  r.kind = kind;
  r.breed = s.breed;
  r.nameIndex = s.nameIndex;
  r.finalStage = stageOf(s);
  r.favoriteItem = favoriteItem(s);
  r.daysLived = daysBetween(s.birthTime, endTime);
  r.totalPages = s.totalPages;
  r.endTime = endTime;
  return r;
}

void clearActiveDog(DogState& s) {
  s.hasDog = false;
  s.sitter = false;
  s.needsResync = false;
  s.birthTime = 0;
  s.lastTickTime = 0;
  s.lastPetTime = 0;
  s.hungerSeconds = 0;
  s.happinessSeconds = 0;
  s.starvingSeconds = 0;
  s.totalPages = 0;
  memset(s.itemPages, 0, sizeof(s.itemPages));
}

void clearInventory(DogState& s) {
  s.biscuits = 0;
  for (Item& item : s.equipped) item = Item::None;
  for (Item& item : s.backpack) item = Item::None;
  s.pendingItem = Item::None;
}

int findFreeBackpackSlot(const DogState& s) {
  for (uint8_t i = 0; i < kBackpackSize; ++i) {
    if (s.backpack[i] == Item::None) return i;
  }
  return -1;
}

BookProgress& progressFor(DogState& s, const uint32_t bookHash) {
  for (uint8_t i = 0; i < s.progressCount; ++i) {
    if (s.progress[i].bookHash == bookHash) return s.progress[i];
  }
  uint8_t slot;
  if (s.progressCount < kProgressCap) {
    slot = s.progressCount++;
  } else {
    // Ring replacement: the oldest-inserted book loses its record.
    slot = s.progressNext;
    s.progressNext = static_cast<uint8_t>((s.progressNext + 1) % kProgressCap);
  }
  s.progress[slot] = BookProgress{bookHash, 0};
  return s.progress[slot];
}

bool isPaid(const DogState& s, const uint32_t bookHash) {
  for (uint8_t i = 0; i < s.paidCount; ++i) {
    if (s.paidBooks[i] == bookHash) return true;
  }
  return false;
}

void markPaid(DogState& s, const uint32_t bookHash) {
  if (s.paidCount < kPaidBooksCap) {
    s.paidBooks[s.paidCount++] = bookHash;
    return;
  }
  s.paidBooks[s.paidNext] = bookHash;
  s.paidNext = static_cast<uint8_t>((s.paidNext + 1) % kPaidBooksCap);
}

bool creditPage(DogState& s, const uint32_t bookHash, const uint32_t position) {
  if (!s.hasDog || s.sitter) return false;
  BookProgress& entry = progressFor(s, bookHash);
  if (position < entry.nextUncredited) return false;
  entry.nextUncredited = position + 1;
  ++s.totalPages;
  for (const Item item : s.equipped) {
    if (isRealItem(item)) ++s.itemPages[itemIndex(item)];
  }
  addBiscuits(s, 1);
  return true;
}

}  // namespace

// ---- Lifecycle -----------------------------------------------------------

void adopt(DogState& s, const Breed breed, const uint8_t nameIndex, const uint32_t now) {
  clearActiveDog(s);
  s.hasDog = true;
  s.breed = breed;
  s.nameIndex = static_cast<uint8_t>(nameIndex % kNameCount);
  const uint8_t start = isPetRock(breed) ? kStatMaxPoints : kAdoptStartPoints;
  s.hungerSeconds = pointsToSeconds(start);
  s.happinessSeconds = pointsToSeconds(start);
  s.birthTime = now;
  s.lastTickTime = now;
  s.needsResync = (now == 0);
}

Breed rollBreed(const uint32_t roll) {
  if (roll % kChameleonOdds == 0) return Breed::Chameleon;
  return static_cast<Breed>((roll / kChameleonOdds) % kDogBreedCount);
}

bool petRockDue(const uint32_t* deathTimes, const uint8_t deathCount, const uint32_t newestRetirement) {
  if (deathCount < kPetRockDeaths) return false;
  for (uint8_t i = 0; i < kPetRockDeaths; ++i) {
    if (deathTimes[i] <= newestRetirement) return false;
  }
  return true;
}

uint8_t rollName(const uint32_t roll) { return static_cast<uint8_t>(roll % kNameCount); }

uint8_t rerollName(const uint8_t current, const uint32_t roll) {
  return static_cast<uint8_t>((current + 1 + roll % (kNameCount - 1)) % kNameCount);
}

TickOutcome tick(DogState& s, const uint32_t now) {
  TickOutcome out{};
  if (!s.hasDog || now == 0) return out;

  if (s.needsResync) {
    s.needsResync = false;
    s.lastTickTime = now;
    if (s.birthTime == 0) s.birthTime = now;
    return out;
  }
  if (isPetRock(s.breed)) {
    // Rocks are low-maintenance: always full, always content.
    s.lastTickTime = now;
    s.hungerSeconds = kStatMaxSeconds;
    s.happinessSeconds = kStatMaxSeconds;
    s.starvingSeconds = 0;
    return out;
  }
  if (s.sitter) {
    // Frozen: let the clock pass without effect.
    s.lastTickTime = now;
    return out;
  }
  // Never rewind; a clock that did not advance changes nothing.
  if (now <= s.lastTickTime) return out;

  const uint32_t elapsed = now - s.lastTickTime;
  s.lastTickTime = now;

  s.happinessSeconds = s.happinessSeconds > elapsed ? s.happinessSeconds - elapsed : 0;

  if (s.hungerSeconds >= elapsed) {
    s.hungerSeconds -= elapsed;
    return out;
  }
  const uint32_t starvedFor = elapsed - s.hungerSeconds;
  s.hungerSeconds = 0;
  const uint64_t starving = static_cast<uint64_t>(s.starvingSeconds) + starvedFor;
  s.starvingSeconds = static_cast<uint32_t>(starving > 0xFFFFFFFFull ? 0xFFFFFFFFull : starving);

  if (s.starvingSeconds >= kStarveDeathSeconds) {
    const uint32_t overshoot = s.starvingSeconds - kStarveDeathSeconds;
    const uint32_t deathTime = now - (overshoot < now ? overshoot : 0);
    out.died = true;
    out.record = makeRecord(s, MemorialKind::Deceased, deathTime);
    clearActiveDog(s);
    clearInventory(s);
  }
  return out;
}

bool canRetire(const DogState& s) { return s.hasDog && (isPetRock(s.breed) || stageOf(s) == Stage::Senior); }

MemorialRecord retire(DogState& s, const uint32_t now) {
  const MemorialRecord record = makeRecord(s, MemorialKind::Retired, now);
  clearActiveDog(s);
  return record;
}

// ---- Read-only views -----------------------------------------------------

uint8_t hungerPoints(const DogState& s) { return secondsToPoints(s.hungerSeconds); }

uint8_t happinessPoints(const DogState& s) { return secondsToPoints(s.happinessSeconds); }

Stage stageOf(const DogState& s) {
  if (s.totalPages >= kSeniorPages) return Stage::Senior;
  if (s.totalPages >= kAdultPages) return Stage::Adult;
  return Stage::Puppy;
}

Mood moodOf(const DogState& s) {
  if (!s.hasDog) return Mood::Deceased;
  const uint8_t hunger = hungerPoints(s);
  const uint8_t happiness = happinessPoints(s);
  if (hunger == 0) return Mood::Hungry;
  if (happiness == 0) return Mood::Sad;
  if (hunger >= kHappyMoodMin && happiness >= kHappyMoodMin) return Mood::Happy;
  return Mood::Okay;
}

uint32_t secondsUntilDeath(const DogState& s) {
  if (!s.hasDog || s.hungerSeconds > 0) return 0;
  return s.starvingSeconds >= kStarveDeathSeconds ? 0 : kStarveDeathSeconds - s.starvingSeconds;
}

Item favoriteItem(const DogState& s) {
  Item best = Item::None;
  uint32_t bestPages = 0;
  for (uint8_t i = 0; i < kItemCount; ++i) {
    if (s.itemPages[i] > bestPages) {
      bestPages = s.itemPages[i];
      best = static_cast<Item>(i + 1);
    }
  }
  return best;
}

bool petReady(const DogState& s, const uint32_t now) {
  if (now == 0) return false;
  if (s.lastPetTime == 0 || now < s.lastPetTime) return true;
  return now - s.lastPetTime >= kPetCooldownSeconds;
}

Pose choosePose(const DogState& s, const bool night, const bool justCaredFor, const uint32_t now) {
  if (s.sitter) return Pose::Sleep;
  if (justCaredFor) return Pose::Happy;
  const Mood mood = moodOf(s);
  if (mood == Mood::Hungry || mood == Mood::Sad) return Pose::Sad;
  if (night) return Pose::Sleep;
  if (mood == Mood::Okay) return Pose::Sit;
  return (now / 3600) % 2 == 0 ? Pose::Stand : Pose::Sit;
}

// ---- Care ------------------------------------------------------------------

uint16_t costOf(const CareAction action) {
  switch (action) {
    case CareAction::Feed:
      return kFeedCost;
    case CareAction::Treat:
      return kTreatCost;
    case CareAction::Play:
      return kPlayCost;
    case CareAction::Pet:
      return 0;
  }
  return 0;
}

CareResult perform(DogState& s, const CareAction action, const uint32_t now) {
  if (!s.hasDog) return CareResult::NoDog;
  if (s.sitter) return CareResult::SitterActive;

  const uint8_t hunger = hungerPoints(s);
  const uint8_t happiness = happinessPoints(s);

  switch (action) {
    case CareAction::Feed:
      if (hunger > kFeedBlockedAbove) return CareResult::TooFull;
      break;
    case CareAction::Treat:
      if (hunger > kFeedBlockedAbove && happiness > kPlayBlockedAbove) return CareResult::TooFull;
      break;
    case CareAction::Play:
      if (happiness > kPlayBlockedAbove) return CareResult::TooFull;
      if (hunger <= kPlayHungerCost) return CareResult::TooHungry;
      break;
    case CareAction::Pet:
      if (now == 0) return CareResult::NoTrustedTime;
      if (!petReady(s, now)) return CareResult::Cooldown;
      break;
  }

  const uint16_t cost = costOf(action);
  if (s.biscuits < cost) return CareResult::NotEnoughBiscuits;
  s.biscuits = static_cast<uint16_t>(s.biscuits - cost);

  switch (action) {
    case CareAction::Feed:
      addStat(s.hungerSeconds, kFeedHunger);
      s.starvingSeconds = 0;
      break;
    case CareAction::Treat:
      addStat(s.hungerSeconds, kTreatHunger);
      addStat(s.happinessSeconds, kTreatHappiness);
      s.starvingSeconds = 0;
      break;
    case CareAction::Play:
      addStat(s.happinessSeconds, kPlayHappiness);
      subStat(s.hungerSeconds, kPlayHungerCost);
      break;
    case CareAction::Pet:
      addStat(s.happinessSeconds, kPetHappiness);
      s.lastPetTime = now;
      break;
  }
  return CareResult::Ok;
}

void setSitter(DogState& s, const bool on, const uint32_t now) {
  if (!s.hasDog || s.sitter == on) return;
  if (on) {
    // Settle decay up to the moment the sitter takes over.
    tick(s, now);
    if (!s.hasDog) return;
    s.sitter = true;
    return;
  }
  s.sitter = false;
  // Sitter time must not count as elapsed decay.
  if (now == 0) {
    s.needsResync = true;
  } else {
    s.lastTickTime = now;
  }
}

// ---- Reading ---------------------------------------------------------------

bool notePageShown(DogState& s, PageCreditTracker& t, const uint32_t bookHash, const uint32_t position,
                   const uint32_t nowMs) {
  bool credited = false;
  if (t.active && t.bookHash == bookHash && position > t.position && nowMs - t.shownAtMs >= kPageDwellMs) {
    credited = creditPage(s, bookHash, t.position);
  }
  t.active = true;
  t.bookHash = bookHash;
  t.position = position;
  t.shownAtMs = nowMs;
  return credited;
}

// ---- Loot & backpack -----------------------------------------------------

Item rollItem(const uint32_t roll) { return static_cast<Item>(1 + roll % kItemCount); }

LootOutcome onBookCompleted(DogState& s, const uint32_t bookHash, const uint32_t roll) {
  LootOutcome out{};
  if (!s.hasDog || s.sitter) return out;
  if (isPaid(s, bookHash)) {
    out.result = LootResult::AlreadyPaid;
    return out;
  }
  markPaid(s, bookHash);
  out.item = rollItem(roll);
  const int free = findFreeBackpackSlot(s);
  if (free >= 0) {
    s.backpack[free] = out.item;
    out.result = LootResult::Added;
  } else {
    s.pendingItem = out.item;
    out.result = LootResult::BackpackFull;
  }
  return out;
}

bool keepPendingByDiscarding(DogState& s, const uint8_t backpackIndex) {
  if (!isRealItem(s.pendingItem) || backpackIndex >= kBackpackSize) return false;
  if (isRealItem(s.backpack[backpackIndex])) addBiscuits(s, kDiscardRefund);
  s.backpack[backpackIndex] = s.pendingItem;
  s.pendingItem = Item::None;
  return true;
}

void skipPending(DogState& s) { s.pendingItem = Item::None; }

bool discardItem(DogState& s, const uint8_t backpackIndex) {
  if (backpackIndex >= kBackpackSize || !isRealItem(s.backpack[backpackIndex])) return false;
  s.backpack[backpackIndex] = Item::None;
  addBiscuits(s, kDiscardRefund);
  return true;
}

bool equipFromBackpack(DogState& s, const uint8_t backpackIndex) {
  if (backpackIndex >= kBackpackSize) return false;
  const Item item = s.backpack[backpackIndex];
  if (!isRealItem(item)) return false;
  Item& slot = s.equipped[static_cast<uint8_t>(slotOf(item))];
  s.backpack[backpackIndex] = slot;
  slot = item;
  return true;
}

bool unequip(DogState& s, const Slot slot) {
  Item& equipped = s.equipped[static_cast<uint8_t>(slot)];
  if (!isRealItem(equipped)) return false;
  const int free = findFreeBackpackSlot(s);
  if (free < 0) return false;
  s.backpack[free] = equipped;
  equipped = Item::None;
  return true;
}

uint8_t backpackFreeCount(const DogState& s) {
  uint8_t count = 0;
  for (const Item item : s.backpack) {
    if (item == Item::None) ++count;
  }
  return count;
}

}  // namespace dog
