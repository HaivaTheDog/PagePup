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

// Marks an achievement for this pet and for the all-time shelf.
void award(DogState& s, const Achievement a) {
  const uint32_t bit = achievementBit(a);
  if (s.earned & bit) return;
  s.earned |= bit;
  s.everEarned |= bit;
  s.unseen |= bit;
}

// Achievements that follow from counters: pages, growth and books.
void awardProgress(DogState& s) {
  if (s.totalPages >= 100) award(s, Achievement::Pages100);
  if (s.totalPages >= 500) award(s, Achievement::Pages500);
  if (s.totalPages >= 1000) award(s, Achievement::Pages1000);
  if (stageOf(s) >= Stage::Adult) award(s, Achievement::GrownUp);
  if (stageOf(s) == Stage::Senior) award(s, Achievement::Senior);
  if (s.booksFinished >= 1) award(s, Achievement::FirstBook);
  if (s.booksFinished >= kBooksForShelf) award(s, Achievement::Books5);
}

// Hunger at 0 stops the well-fed run; a full week without it earns the bowl.
void checkWellFed(DogState& s, const uint32_t now) {
  if (s.hungerSeconds == 0) {
    s.wellFedSince = 0;
    return;
  }
  if (s.wellFedSince != 0 && now > s.wellFedSince && now - s.wellFedSince >= kWellFedSeconds) {
    award(s, Achievement::WellFed);
  }
}

// Day streak, pages per day and the time-of-day achievements.
void noteReadingDay(DogState& s, const LocalClock& clock) {
  if (!clock.valid || clock.day == 0) return;
  if (s.lastReadDay == clock.day) {
    if (s.pagesToday < 0xFFFF) ++s.pagesToday;
  } else {
    const bool nextDay = s.lastReadDay != 0 && clock.day == s.lastReadDay + 1;
    s.streakDays = nextDay && s.streakDays < 0xFFFF ? static_cast<uint16_t>(s.streakDays + 1) : 1;
    s.lastReadDay = clock.day;
    s.pagesToday = 1;
  }
  if (s.pagesToday >= kBigDayPages) award(s, Achievement::BigDay);
  if (s.streakDays >= kStreakDays) award(s, Achievement::Streak7);
  if (clock.minute >= kNightOwlFromMinute || clock.minute < kEarlyBirdFromMinute) award(s, Achievement::NightOwl);
  if (clock.minute >= kEarlyBirdFromMinute && clock.minute < kEarlyBirdUntilMinute) {
    award(s, Achievement::EarlyBird);
  }
}

void clearActiveDog(DogState& s) {
  // A pet that leaves with the whole shelf earns the hedgehog.
  if (s.hasDog && s.earned == kAllAchievements) s.hedgehogDue = 1;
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
  s.stageReached = 0;
  memset(s.itemPages, 0, sizeof(s.itemPages));
  // The shelf belongs to the pet; everEarned keeps the shadows.
  s.earned = 0;
  s.unseen = 0;
  s.wellFedSince = 0;
  s.sitterStart = 0;
  s.lastReadDay = 0;
  s.booksFinished = 0;
  s.streakDays = 0;
  s.pagesToday = 0;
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

BookLedger& ledgerFor(DogState& s, const uint32_t bookHash) {
  for (uint8_t i = 0; i < s.ledgerCount; ++i) {
    if (s.ledger[i].bookHash == bookHash) return s.ledger[i];
  }
  uint8_t slot;
  if (s.ledgerCount < kLedgerBooks) {
    slot = s.ledgerCount++;
  } else {
    // Ring replacement: the oldest-inserted book loses its record.
    slot = s.ledgerNext;
    s.ledgerNext = static_cast<uint8_t>((s.ledgerNext + 1) % kLedgerBooks);
  }
  s.ledger[slot] = BookLedger{};
  s.ledger[slot].bookHash = bookHash;
  return s.ledger[slot];
}

bool isRead(const BookLedger& book, const uint32_t position) {
  for (const PageRange& r : book.read) {
    if (r.end != 0 && position >= r.start && position < r.end) return true;
  }
  return false;
}

// Remembers [start, end) as read, joining any stretch it touches.
void markRead(BookLedger& book, uint32_t start, uint32_t end) {
  for (PageRange& r : book.read) {
    if (r.end != 0 && r.start <= end && start <= r.end) {
      if (r.start < start) start = r.start;
      if (r.end > end) end = r.end;
      r = PageRange{};
    }
  }
  for (PageRange& r : book.read) {
    if (r.end == 0) {
      r = PageRange{start, end};
      return;
    }
  }
  // Every slot holds another stretch: the one being read now replaces the
  // shortest. A forgotten stretch can pay once more if it is read again, which
  // never hurts the reader.
  PageRange* shortest = &book.read[0];
  for (PageRange& r : book.read) {
    if (r.end - r.start < shortest->end - shortest->start) shortest = &r;
  }
  *shortest = PageRange{start, end};
}

}  // namespace

bool isNextPage(const uint32_t from, const uint32_t to) {
  if (to == from + 1) return true;
  // EPUB keys are spine << 16 | page: the first page of one of the next chapters
  // (an empty chapter in between can be skipped).
  const uint32_t fromSpine = from >> 16;
  const uint32_t toSpine = to >> 16;
  return toSpine > fromSpine && toSpine <= fromSpine + 2 && (to & 0xFFFF) == 0;
}

namespace {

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

// Pays for page `from`, which the reader just left for `to`, unless it has paid before.
bool creditPage(DogState& s, const uint32_t bookHash, const uint32_t from, const uint32_t to,
                const LocalClock& clock) {
  if (!s.hasDog || s.sitter) return false;
  BookLedger& book = ledgerFor(s, bookHash);
  const bool paidBefore = isRead(book, from);
  // A plain page turn also covers the gap to the next chapter, so reading on
  // keeps one stretch; after a jump only the page itself is known to be read.
  markRead(book, from, isNextPage(from, to) ? to : from + 1);
  if (paidBefore) return false;
  ++s.totalPages;
  s.stageReached = static_cast<uint8_t>(stageOf(s));
  for (const Item item : s.equipped) {
    if (isRealItem(item)) ++s.itemPages[itemIndex(item)];
  }
  if (s.totalPages % kPagesPerBiscuit == 0) addBiscuits(s, 1);
  awardProgress(s);
  noteReadingDay(s, clock);
  return true;
}

}  // namespace

// ---- Lifecycle -----------------------------------------------------------

void adopt(DogState& s, const Breed breed, const uint8_t nameIndex, const uint32_t now, const CustomPet* custom) {
  clearActiveDog(s);
  s.hasDog = true;
  s.breed = breed;
  s.custom = CustomPet{};
  if (breed == Breed::Custom) {
    if (custom && custom->id[0]) {
      s.custom = *custom;
      s.custom.id[sizeof(s.custom.id) - 1] = '\0';
      s.custom.species[sizeof(s.custom.species) - 1] = '\0';
      s.custom.young[sizeof(s.custom.young) - 1] = '\0';
      s.custom.name[sizeof(s.custom.name) - 1] = '\0';
    } else {
      s.breed = Breed::Husky;  // nothing to show for it
    }
  }
  s.nameIndex = static_cast<uint8_t>(nameIndex % kNameTableCount);
  if (isHedgehog(breed)) s.hedgehogDue = 0;
  const uint8_t start = isPetRock(breed) ? kStatMaxPoints : kAdoptStartPoints;
  s.hungerSeconds = pointsToSeconds(start);
  s.happinessSeconds = pointsToSeconds(start);
  s.birthTime = now;
  s.lastTickTime = now;
  s.wellFedSince = now;
  s.needsResync = (now == 0);
}

const char* petName(const DogState& s) {
  if (s.breed == Breed::Custom && s.custom.name[0]) return s.custom.name;
  return dogName(s.nameIndex);
}

const char* memorialName(const MemorialRecord& r, const DogState& s) {
  if (r.breed == Breed::Custom && s.breed == Breed::Custom && !s.hasDog && s.custom.name[0]) return s.custom.name;
  return dogName(r.nameIndex);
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

namespace {

// The breed's own special name, or kNameTableCount when it has none.
uint8_t specialName(const Breed breed) {
  switch (breed) {
    case Breed::Chameleon:
      return kNameReverie;
    case Breed::Hedgehog:
      return kNameZero;
    case Breed::Newfoundland:
      return kNameGrim;
    case Breed::Husky:
      return kNameHaiva;
    default:
      return kNameTableCount;
  }
}

// Breeds that only ever have their special name.
bool fixedName(const Breed breed) { return breed == Breed::Chameleon || breed == Breed::Hedgehog; }

}  // namespace

uint8_t rollName(const Breed breed, const uint32_t roll) {
  const uint8_t special = specialName(breed);
  if (fixedName(breed)) return special;
  if (special != kNameTableCount && roll % kSpecialNameOdds == 0) return special;
  return static_cast<uint8_t>((roll / kSpecialNameOdds) % kNameCount);
}

uint8_t rerollName(const Breed breed, const uint8_t current, const uint32_t roll) {
  const uint8_t special = specialName(breed);
  if (fixedName(breed)) return special;
  if (current >= kNameCount) {
    // Leaving a special name: any ordinary name is a change.
    return static_cast<uint8_t>(roll % kNameCount);
  }
  if (special != kNameTableCount && roll % kSpecialNameOdds == 0) return special;
  const uint32_t step = (roll / kSpecialNameOdds) % (kNameCount - 1);
  return static_cast<uint8_t>((current + 1 + step) % kNameCount);
}

TickOutcome tick(DogState& s, const uint32_t now, const int32_t utcOffset) {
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
    checkWellFed(s, now);
    return out;
  }
  if (s.sitter) {
    // Frozen: let the clock pass without effect.
    s.lastTickTime = now;
    return out;
  }
  // Never rewind; a clock that did not advance changes nothing.
  if (now <= s.lastTickTime) return out;

  // Night counts for less: drain time = day seconds + night seconds / divisor.
  const bool knowsNight = utcOffset != kNoLocalTime;
  const int64_t localStart = static_cast<int64_t>(s.lastTickTime) + (knowsNight ? utcOffset : 0);
  const int64_t localEnd = static_cast<int64_t>(now) + (knowsNight ? utcOffset : 0);
  const uint32_t night = knowsNight ? nightSecondsBefore(localEnd) - nightSecondsBefore(localStart) : 0;
  const uint32_t wall = now - s.lastTickTime;
  const uint32_t carry = night % kNightDrainDivisor;
  const uint32_t elapsed = (wall - night) + night / kNightDrainDivisor;
  // Frequent ticks at night would round the slow drain away; when the tick ends
  // asleep, leave the unspent night seconds for the next tick.
  const bool endsAsleep =
      carry != 0 && nightSecondsBefore(localEnd) - nightSecondsBefore(localEnd - carry) == carry;
  s.lastTickTime = endsAsleep ? now - carry : now;
  if (elapsed == 0) return out;

  s.happinessSeconds = s.happinessSeconds > elapsed ? s.happinessSeconds - elapsed : 0;

  if (s.hungerSeconds >= elapsed) {
    s.hungerSeconds -= elapsed;
    checkWellFed(s, now);
    return out;
  }
  s.wellFedSince = 0;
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
  Stage byPages = Stage::Puppy;
  if (s.totalPages >= kSeniorPages) {
    byPages = Stage::Senior;
  } else if (s.totalPages >= kAdultPages) {
    byPages = Stage::Adult;
  }
  const uint8_t reached = s.stageReached > 2 ? 2 : s.stageReached;
  return static_cast<uint8_t>(byPages) >= reached ? byPages : static_cast<Stage>(reached);
}

uint32_t nightSecondsBefore(const int64_t local) {
  // Night seconds in local time [0, local): each day has the early hours before
  // kNightEndHour and the late hours from kNightStartHour.
  if (local <= 0) return 0;
  constexpr int64_t kEnd = kNightEndHour * 3600;
  constexpr int64_t kStart = kNightStartHour * 3600;
  constexpr int64_t kPerDay = kEnd + (kSecondsPerDay - kStart);
  const int64_t days = local / kSecondsPerDay;
  const int64_t inDay = local % kSecondsPerDay;
  const int64_t partial = (inDay < kEnd ? inDay : kEnd) + (inDay > kStart ? inDay - kStart : 0);
  return static_cast<uint32_t>(days * kPerDay + partial);  // wraps only after ~200 years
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
      if (s.wellFedSince == 0) s.wellFedSince = now;
      break;
    case CareAction::Treat:
      addStat(s.hungerSeconds, kTreatHunger);
      addStat(s.happinessSeconds, kTreatHappiness);
      s.starvingSeconds = 0;
      if (s.wellFedSince == 0) s.wellFedSince = now;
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

void setSitter(DogState& s, const bool on, const uint32_t now, const int32_t utcOffset) {
  if (!s.hasDog || s.sitter == on) return;
  if (on) {
    // Settle decay up to the moment the sitter takes over.
    tick(s, now, utcOffset);
    if (!s.hasDog) return;
    s.sitter = true;
    s.sitterStart = now;
    return;
  }
  s.sitter = false;
  // Sitter time must not count as elapsed decay, nor toward the well-fed week.
  if (now == 0) {
    s.needsResync = true;
    s.wellFedSince = 0;
  } else {
    s.lastTickTime = now;
    if (s.wellFedSince != 0) {
      s.wellFedSince = (s.sitterStart != 0 && now > s.sitterStart) ? s.wellFedSince + (now - s.sitterStart) : now;
    }
  }
  s.sitterStart = 0;
}

// ---- Reading ---------------------------------------------------------------

bool notePageShown(DogState& s, PageCreditTracker& t, const uint32_t bookHash, const uint32_t position,
                   const uint32_t nowMs, const LocalClock& clock) {
  // A redraw of the page already showing (menus closing, status bar updates,
  // refreshes) keeps its timer: restarting it would cost the page its biscuit.
  if (t.active && t.bookHash == bookHash && position == t.position) return false;
  bool credited = false;
  if (t.active && t.bookHash == bookHash) {
    const uint32_t dwellMs = nowMs - t.shownAtMs;
    if (position > t.position && dwellMs >= kPageDwellMs) credited = creditPage(s, bookHash, t.position, position, clock);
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
  addBiscuits(s, kBiscuitsPerBook);
  if (s.booksFinished < 0xFFFF) ++s.booksFinished;
  awardProgress(s);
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

// ---- Achievements --------------------------------------------------------

bool hasEarned(const DogState& s, const Achievement a) { return (s.earned & achievementBit(a)) != 0; }

bool everEarned(const DogState& s, const Achievement a) { return (s.everEarned & achievementBit(a)) != 0; }

uint32_t unseenAchievements(const DogState& s) { return s.unseen & s.earned; }

void markShelfSeen(DogState& s) { s.unseen = 0; }

uint8_t earnedCount(const DogState& s) {
  uint8_t count = 0;
  for (uint8_t i = 0; i < kAchievementCount; ++i) {
    if (s.earned & (1u << i)) ++count;
  }
  return count;
}

}  // namespace dog
