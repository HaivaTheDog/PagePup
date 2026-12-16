#include <gtest/gtest.h>

#include "DogEngine.h"
#include "DogNames.h"

using namespace dog;

namespace {

constexpr uint32_t kT0 = 1'800'000'000;  // a plausible 2027 epoch
constexpr uint32_t kHour = 3600;
constexpr uint32_t kDay = kSecondsPerDay;

DogState freshDog(const uint32_t now = kT0) {
  DogState s{};
  adopt(s, Breed::Husky, 3, now);
  return s;
}

// Reads `pages` pages forward in one book with comfortable dwell.
uint32_t readPages(DogState& s, PageCreditTracker& t, const uint32_t book, const uint32_t pages, uint32_t startPos = 0,
                   uint32_t startMs = 0) {
  uint32_t credited = 0;
  uint32_t ms = startMs;
  notePageShown(s, t, book, startPos, ms);
  for (uint32_t i = 1; i <= pages; ++i) {
    ms += kPageDwellMs;
    credited += notePageShown(s, t, book, startPos + i, ms) ? 1 : 0;
  }
  return credited;
}

}  // namespace

// ---- Adoption -------------------------------------------------------------

TEST(DogAdopt, StartsAt80AndPuppy) {
  const DogState s = freshDog();
  EXPECT_TRUE(s.hasDog);
  EXPECT_EQ(hungerPoints(s), 80);
  EXPECT_EQ(happinessPoints(s), 80);
  EXPECT_EQ(stageOf(s), Stage::Puppy);
  EXPECT_EQ(moodOf(s), Mood::Happy);
}

TEST(DogAdopt, RerollAlwaysChangesName) {
  for (uint8_t current = 0; current < kNameCount; ++current) {
    for (uint32_t roll = 0; roll < 100; ++roll) {
      const uint8_t next = rerollName(current, roll);
      EXPECT_NE(next, current);
      EXPECT_LT(next, kNameCount);
    }
  }
}

TEST(DogAdopt, BreedRollsCoverEveryDogAndRarelyAChameleon) {
  uint32_t counts[kBreedCount] = {};
  constexpr uint32_t kRolls = 100000;
  for (uint32_t roll = 0; roll < kRolls; ++roll) ++counts[static_cast<uint8_t>(rollBreed(roll))];
  for (uint8_t b = 0; b < kDogBreedCount; ++b) EXPECT_GT(counts[b], kRolls / kDogBreedCount * 9 / 10);
  EXPECT_EQ(counts[static_cast<uint8_t>(Breed::Chameleon)], kRolls / kChameleonOdds);
  EXPECT_EQ(counts[static_cast<uint8_t>(Breed::PetRock)], 0u);  // never rolled, only earned
  EXPECT_NE(dogName(0), nullptr);
}

// ---- Pet rock -------------------------------------------------------------

TEST(DogPetRock, DueOnlyAfterThreeDeathsInARow) {
  const uint32_t deaths[] = {500, 400, 300, 200};
  EXPECT_FALSE(petRockDue(deaths, 2, 0));    // only two deaths
  EXPECT_TRUE(petRockDue(deaths, 3, 0));     // three, nobody ever retired
  EXPECT_TRUE(petRockDue(deaths, 4, 250));   // retirement before the last three
  EXPECT_FALSE(petRockDue(deaths, 4, 350));  // a retirement broke the streak
  EXPECT_FALSE(petRockDue(deaths, 3, 600));  // retiring the rock resets it
}

TEST(DogPetRock, AlwaysFullNeverDiesAndRetiresAnytime) {
  DogState s{};
  adopt(s, Breed::PetRock, 0, kT0);
  EXPECT_EQ(hungerPoints(s), 100);
  EXPECT_TRUE(canRetire(s));
  EXPECT_FALSE(tick(s, kT0 + 365 * kDay).died);
  EXPECT_TRUE(s.hasDog);
  EXPECT_EQ(hungerPoints(s), 100);
  EXPECT_EQ(happinessPoints(s), 100);
  EXPECT_EQ(moodOf(s), Mood::Happy);
  s.biscuits = 50;
  EXPECT_EQ(perform(s, CareAction::Feed, kT0 + 365 * kDay), CareResult::TooFull);
  EXPECT_EQ(s.biscuits, 50);
}

TEST(DogPetRock, StillWearsItemsAndEarnsBiscuits) {
  DogState s{};
  adopt(s, Breed::PetRock, 0, kT0);
  PageCreditTracker t;
  EXPECT_EQ(readPages(s, t, 42, 5), 5u);
  EXPECT_EQ(s.biscuits, 5);
  EXPECT_EQ(onBookCompleted(s, 42, 0).result, LootResult::Added);
  EXPECT_TRUE(equipFromBackpack(s, 0));
  const MemorialRecord r = retire(s, kT0 + kDay);
  EXPECT_EQ(r.breed, Breed::PetRock);
  EXPECT_EQ(s.biscuits, 5);  // retirement keeps the wallet
}

// ---- Decay & death ---------------------------------------------------------

TEST(DogDecay, TwentyPointsPerDay) {
  DogState s = freshDog();
  tick(s, kT0 + kDay);
  EXPECT_EQ(hungerPoints(s), 60);
  EXPECT_EQ(happinessPoints(s), 60);
}

TEST(DogDecay, ManySmallTicksMatchOneBigTick) {
  DogState a = freshDog();
  DogState b = freshDog();
  for (uint32_t t = kT0; t <= kT0 + 3 * kDay; t += 7) tick(a, t);
  tick(b, kT0 + 3 * kDay - (3 * kDay) % 7);
  EXPECT_EQ(a.hungerSeconds, b.hungerSeconds);
  EXPECT_EQ(a.happinessSeconds, b.happinessSeconds);
}

TEST(DogDecay, UntrustedClockChangesNothing) {
  DogState s = freshDog();
  const DogState before = s;
  tick(s, 0);
  EXPECT_EQ(s.hungerSeconds, before.hungerSeconds);
  EXPECT_EQ(s.lastTickTime, before.lastTickTime);
}

TEST(DogDecay, ClockGoingBackwardsDoesNotRewind) {
  DogState s = freshDog();
  tick(s, kT0 + kDay);
  const uint32_t hunger = s.hungerSeconds;
  tick(s, kT0 + kHour);
  EXPECT_EQ(s.hungerSeconds, hunger);
  EXPECT_EQ(s.lastTickTime, kT0 + kDay);
}

TEST(DogDeath, WarnsAtZeroHungerThenDiesAfter120Hours) {
  DogState s = freshDog();
  // 80 points last 4 days.
  const uint32_t empty = kT0 + 4 * kDay;
  EXPECT_FALSE(tick(s, empty).died);
  EXPECT_EQ(hungerPoints(s), 0);
  EXPECT_EQ(moodOf(s), Mood::Hungry);
  EXPECT_EQ(secondsUntilDeath(s), kStarveDeathSeconds);

  EXPECT_FALSE(tick(s, empty + kStarveDeathSeconds - 1).died);
  EXPECT_EQ(secondsUntilDeath(s), 1u);

  const TickOutcome out = tick(s, empty + kStarveDeathSeconds);
  ASSERT_TRUE(out.died);
  EXPECT_EQ(out.record.kind, MemorialKind::Deceased);
  EXPECT_EQ(out.record.endTime, empty + kStarveDeathSeconds);
  EXPECT_EQ(out.record.daysLived, 9);
  EXPECT_FALSE(s.hasDog);
}

TEST(DogDeath, DeathTimeIsExactEvenWhenNoticedLate) {
  DogState s = freshDog();
  const TickOutcome out = tick(s, kT0 + 30 * kDay);
  ASSERT_TRUE(out.died);
  EXPECT_EQ(out.record.endTime, kT0 + 4 * kDay + kStarveDeathSeconds);
}

TEST(DogDeath, LosesAllItemsAndBiscuitsButKeepsLedgers) {
  DogState s = freshDog();
  s.biscuits = 90;
  s.backpack[0] = Item::BowTie;
  s.equipped[0] = Item::TennisBall;
  s.pendingItem = Item::PlushBed;
  onBookCompleted(s, 42, 0);
  ASSERT_TRUE(tick(s, kT0 + 30 * kDay).died);
  EXPECT_EQ(s.biscuits, 0);
  EXPECT_EQ(s.backpack[0], Item::None);
  EXPECT_EQ(s.equipped[0], Item::None);
  EXPECT_EQ(s.pendingItem, Item::None);
  EXPECT_EQ(s.paidCount, 1);
}

TEST(DogDeath, FeedingResetsStarvationClock) {
  DogState s = freshDog();
  s.biscuits = 100;
  const uint32_t empty = kT0 + 4 * kDay;
  tick(s, empty + 100 * kHour);
  ASSERT_EQ(perform(s, CareAction::Feed, empty + 100 * kHour), CareResult::Ok);
  EXPECT_EQ(s.starvingSeconds, 0u);
  EXPECT_EQ(hungerPoints(s), 25);
  // 25 points = 1.25 days, then a fresh 120 h.
  EXPECT_FALSE(tick(s, empty + 100 * kHour + 30 * kHour + kStarveDeathSeconds - 1).died);
}

// ---- Pet sitter ------------------------------------------------------------

TEST(DogSitter, FreezesEverythingIncludingStarvation) {
  DogState s = freshDog();
  const uint32_t empty = kT0 + 4 * kDay;
  tick(s, empty + 100 * kHour);
  const uint32_t starving = s.starvingSeconds;
  const uint32_t happiness = s.happinessSeconds;

  setSitter(s, true, empty + 100 * kHour);
  EXPECT_FALSE(tick(s, empty + 100 * kHour + 365 * kDay).died);
  EXPECT_TRUE(s.hasDog);
  EXPECT_EQ(s.starvingSeconds, starving);
  EXPECT_EQ(s.happinessSeconds, happiness);

  // No top-up on return, and decay resumes from where it froze.
  const uint32_t back = empty + 100 * kHour + 365 * kDay;
  setSitter(s, false, back);
  EXPECT_EQ(s.starvingSeconds, starving);
  EXPECT_FALSE(tick(s, back + kStarveDeathSeconds - starving - 1).died);
  EXPECT_TRUE(tick(s, back + kStarveDeathSeconds - starving).died);
}

TEST(DogSitter, BlocksCareEarningAndLoot) {
  DogState s = freshDog();
  s.biscuits = 50;
  setSitter(s, true, kT0);
  EXPECT_EQ(perform(s, CareAction::Feed, kT0), CareResult::SitterActive);
  PageCreditTracker t;
  EXPECT_EQ(readPages(s, t, 7, 10), 0u);
  EXPECT_EQ(s.totalPages, 0u);
  EXPECT_EQ(onBookCompleted(s, 7, 0).result, LootResult::None);
  EXPECT_EQ(s.paidCount, 0);
}

TEST(DogSitter, EndingWithUntrustedClockResyncsInsteadOfDecaying) {
  DogState s = freshDog();
  setSitter(s, true, kT0);
  tick(s, kT0 + 10 * kDay);
  setSitter(s, false, 0);
  const uint32_t hunger = s.hungerSeconds;
  tick(s, kT0 + 20 * kDay);  // first trusted reading after the sitter
  EXPECT_EQ(s.hungerSeconds, hunger);
  tick(s, kT0 + 21 * kDay);
  EXPECT_EQ(hungerPoints(s), 60);
}

// ---- Care ------------------------------------------------------------------

TEST(DogCare, CostsAndEffects) {
  DogState s = freshDog();
  tick(s, kT0 + 2 * kDay);  // 40 / 40
  s.biscuits = 100;
  ASSERT_EQ(perform(s, CareAction::Feed, kT0 + 2 * kDay), CareResult::Ok);
  EXPECT_EQ(hungerPoints(s), 65);
  ASSERT_EQ(perform(s, CareAction::Treat, kT0 + 2 * kDay), CareResult::Ok);
  EXPECT_EQ(hungerPoints(s), 75);
  EXPECT_EQ(happinessPoints(s), 65);
  ASSERT_EQ(perform(s, CareAction::Play, kT0 + 2 * kDay), CareResult::Ok);
  EXPECT_EQ(hungerPoints(s), 70);
  EXPECT_EQ(happinessPoints(s), 95);
  EXPECT_EQ(s.biscuits, 100 - 8 - 12 - 10);
}

TEST(DogCare, BlockedStates) {
  DogState s = freshDog();
  s.biscuits = 7;
  EXPECT_EQ(perform(s, CareAction::Feed, kT0), CareResult::NotEnoughBiscuits);
  s.biscuits = 100;
  s.hungerSeconds = kStatMaxSeconds;
  EXPECT_EQ(perform(s, CareAction::Feed, kT0), CareResult::TooFull);
  s.happinessSeconds = kStatMaxSeconds;
  EXPECT_EQ(perform(s, CareAction::Play, kT0), CareResult::TooFull);
  EXPECT_EQ(perform(s, CareAction::Treat, kT0), CareResult::TooFull);
  s.happinessSeconds = 0;
  s.hungerSeconds = 5 * kSecondsPerPoint;
  EXPECT_EQ(perform(s, CareAction::Play, kT0), CareResult::TooHungry);
  EXPECT_EQ(s.biscuits, 100);
}

TEST(DogCare, StatsCapAt100) {
  DogState s = freshDog();
  s.biscuits = 100;
  s.hungerSeconds = 90 * kSecondsPerPoint;
  ASSERT_EQ(perform(s, CareAction::Feed, kT0), CareResult::Ok);
  EXPECT_EQ(hungerPoints(s), 100);
  EXPECT_EQ(s.hungerSeconds, kStatMaxSeconds);
}

TEST(DogCare, PetIsFreeWithFourHourCooldown) {
  DogState s = freshDog();
  s.happinessSeconds = 10 * kSecondsPerPoint;
  EXPECT_EQ(perform(s, CareAction::Pet, 0), CareResult::NoTrustedTime);
  ASSERT_EQ(perform(s, CareAction::Pet, kT0), CareResult::Ok);
  EXPECT_EQ(happinessPoints(s), 15);
  EXPECT_EQ(perform(s, CareAction::Pet, kT0 + 4 * kHour - 1), CareResult::Cooldown);
  EXPECT_EQ(perform(s, CareAction::Pet, kT0 + 4 * kHour), CareResult::Ok);
  EXPECT_EQ(s.biscuits, 0);
}

// ---- Reading -----------------------------------------------------------------

TEST(DogReading, OneBiscuitPerPageWithDwell) {
  DogState s = freshDog();
  PageCreditTracker t;
  EXPECT_EQ(readPages(s, t, 1, 20), 20u);
  EXPECT_EQ(s.biscuits, 20);
  EXPECT_EQ(s.totalPages, 20u);
}

TEST(DogReading, FastFlippingEarnsNothing) {
  DogState s = freshDog();
  PageCreditTracker t;
  uint32_t ms = 0;
  for (uint32_t p = 0; p < 50; ++p) {
    notePageShown(s, t, 1, p, ms);
    ms += kPageDwellMs - 1;
  }
  EXPECT_EQ(s.biscuits, 0);
}

TEST(DogReading, RereadingAndBackwardTurnsEarnNothing) {
  DogState s = freshDog();
  PageCreditTracker t;
  readPages(s, t, 1, 10);
  t.reset();
  EXPECT_EQ(readPages(s, t, 1, 10, 0, 100000), 0u);
  // Back one page then forward again.
  notePageShown(s, t, 1, 9, 200000);
  EXPECT_FALSE(notePageShown(s, t, 1, 10, 210000));
  // A new page past the furthest earns again.
  EXPECT_TRUE(notePageShown(s, t, 1, 11, 220000));
}

TEST(DogReading, SwitchingBooksDoesNotCreditAcrossBooks) {
  DogState s = freshDog();
  PageCreditTracker t;
  notePageShown(s, t, 1, 5, 0);
  EXPECT_FALSE(notePageShown(s, t, 2, 6, 10000));
  EXPECT_TRUE(notePageShown(s, t, 2, 7, 20000));
}

TEST(DogReading, WalletCapsAt150ButGrowthContinues) {
  DogState s = freshDog();
  PageCreditTracker t;
  readPages(s, t, 1, 300);
  EXPECT_EQ(s.biscuits, kWalletCap);
  EXPECT_EQ(s.totalPages, 300u);
  EXPECT_EQ(stageOf(s), Stage::Adult);
}

TEST(DogReading, NoDogNoCredit) {
  DogState s{};
  PageCreditTracker t;
  EXPECT_EQ(readPages(s, t, 1, 5), 0u);
  EXPECT_EQ(s.progressCount, 0);
}

TEST(DogReading, EquippedItemsTrackFavorite) {
  DogState s = freshDog();
  PageCreditTracker t;
  s.equipped[0] = Item::RopeTug;
  readPages(s, t, 1, 5);
  s.equipped[0] = Item::TennisBall;
  readPages(s, t, 2, 9);
  EXPECT_EQ(favoriteItem(s), Item::TennisBall);
}

// ---- Growth & retirement ---------------------------------------------------

TEST(DogGrowth, StageThresholds) {
  DogState s = freshDog();
  s.totalPages = 199;
  EXPECT_EQ(stageOf(s), Stage::Puppy);
  s.totalPages = 200;
  EXPECT_EQ(stageOf(s), Stage::Adult);
  s.totalPages = 999;
  EXPECT_EQ(stageOf(s), Stage::Adult);
  EXPECT_FALSE(canRetire(s));
  s.totalPages = 1000;
  EXPECT_EQ(stageOf(s), Stage::Senior);
  EXPECT_TRUE(canRetire(s));
}

TEST(DogGrowth, RetirementKeepsItemsAndBiscuits) {
  DogState s = freshDog();
  s.totalPages = 1200;
  s.biscuits = 77;
  s.backpack[2] = Item::LittleCrown;
  s.equipped[1] = Item::BowTie;
  const MemorialRecord r = retire(s, kT0 + 40 * kDay);
  EXPECT_EQ(r.kind, MemorialKind::Retired);
  EXPECT_EQ(r.finalStage, Stage::Senior);
  EXPECT_EQ(r.daysLived, 40);
  EXPECT_EQ(r.totalPages, 1200u);
  EXPECT_FALSE(s.hasDog);
  EXPECT_EQ(s.biscuits, 77);
  EXPECT_EQ(s.backpack[2], Item::LittleCrown);

  adopt(s, Breed::Newfoundland, 0, kT0 + 40 * kDay);
  EXPECT_EQ(s.totalPages, 0u);
  EXPECT_EQ(s.equipped[1], Item::BowTie);
  EXPECT_EQ(favoriteItem(s), Item::None);
}

// ---- Loot & backpack -------------------------------------------------------

TEST(DogLoot, OncePerBook) {
  DogState s = freshDog();
  EXPECT_EQ(onBookCompleted(s, 99, 0).result, LootResult::Added);
  EXPECT_EQ(onBookCompleted(s, 99, 1).result, LootResult::AlreadyPaid);
  EXPECT_EQ(6 - backpackFreeCount(s), 1);
}

TEST(DogLoot, RollCoversAllTwelveItemsAndSlots) {
  for (uint32_t r = 0; r < kItemCount; ++r) {
    const Item item = rollItem(r);
    EXPECT_TRUE(isRealItem(item));
  }
  EXPECT_EQ(slotOf(Item::SqueakyBone), Slot::Toy);
  EXPECT_EQ(slotOf(Item::PlaidBandana), Slot::Wearable);
  EXPECT_EQ(slotOf(Item::DoghouseBanner), Slot::Comfort);
}

TEST(DogLoot, FullBackpackMakesPendingChoice) {
  DogState s = freshDog();
  for (uint32_t b = 0; b < kBackpackSize; ++b) onBookCompleted(s, b, 0);
  EXPECT_EQ(backpackFreeCount(s), 0);
  const LootOutcome out = onBookCompleted(s, 100, 5);
  EXPECT_EQ(out.result, LootResult::BackpackFull);
  EXPECT_EQ(s.pendingItem, out.item);

  ASSERT_TRUE(keepPendingByDiscarding(s, 2));
  EXPECT_EQ(s.backpack[2], out.item);
  EXPECT_EQ(s.pendingItem, Item::None);
  EXPECT_EQ(s.biscuits, kDiscardRefund);

  onBookCompleted(s, 101, 0);
  skipPending(s);
  EXPECT_EQ(s.pendingItem, Item::None);
  EXPECT_EQ(s.biscuits, kDiscardRefund);
}

TEST(DogLoot, EquipSwapsWithSameSlot) {
  DogState s = freshDog();
  s.backpack[0] = Item::BowTie;
  s.backpack[1] = Item::LittleCrown;
  ASSERT_TRUE(equipFromBackpack(s, 0));
  EXPECT_EQ(s.equipped[static_cast<uint8_t>(Slot::Wearable)], Item::BowTie);
  EXPECT_EQ(s.backpack[0], Item::None);
  ASSERT_TRUE(equipFromBackpack(s, 1));
  EXPECT_EQ(s.equipped[static_cast<uint8_t>(Slot::Wearable)], Item::LittleCrown);
  EXPECT_EQ(s.backpack[1], Item::BowTie);
  EXPECT_FALSE(equipFromBackpack(s, 0));  // empty place
}

TEST(DogLoot, UnequipNeedsRoom) {
  DogState s = freshDog();
  s.equipped[0] = Item::TennisBall;
  for (Item& item : s.backpack) item = Item::RopeTug;
  EXPECT_FALSE(unequip(s, Slot::Toy));
  s.backpack[4] = Item::None;
  ASSERT_TRUE(unequip(s, Slot::Toy));
  EXPECT_EQ(s.backpack[4], Item::TennisBall);
  EXPECT_EQ(s.equipped[0], Item::None);
}

TEST(DogLoot, DiscardRefundRespectsWalletCap) {
  DogState s = freshDog();
  s.biscuits = kWalletCap - 3;
  s.backpack[0] = Item::FancyBowl;
  ASSERT_TRUE(discardItem(s, 0));
  EXPECT_EQ(s.biscuits, kWalletCap);
  EXPECT_FALSE(discardItem(s, 0));
}

TEST(DogLoot, PaidLedgerRingKeepsWorking) {
  DogState s = freshDog();
  for (uint32_t b = 0; b < kPaidBooksCap + 10; ++b) {
    onBookCompleted(s, 1000 + b, 0);
    skipPending(s);
  }
  EXPECT_EQ(s.paidCount, kPaidBooksCap);
  EXPECT_EQ(onBookCompleted(s, 1000 + kPaidBooksCap + 9, 0).result, LootResult::AlreadyPaid);
}

// ---- Poses ----------------------------------------------------------------

TEST(DogPose, PicksByCareMoodNightAndSitter) {
  DogState s = freshDog();
  EXPECT_EQ(choosePose(s, false, true, kT0), Pose::Happy);
  EXPECT_EQ(choosePose(s, true, false, kT0), Pose::Sleep);
  const Pose day = choosePose(s, false, false, kT0);
  EXPECT_TRUE(day == Pose::Stand || day == Pose::Sit);
  EXPECT_NE(choosePose(s, false, false, kT0), choosePose(s, false, false, kT0 + kHour));
  s.hungerSeconds = 0;
  EXPECT_EQ(choosePose(s, false, false, kT0), Pose::Sad);
  EXPECT_EQ(choosePose(s, true, false, kT0), Pose::Sad);  // too hungry to sleep
  EXPECT_EQ(choosePose(s, false, true, kT0), Pose::Happy);
  setSitter(s, true, kT0);
  EXPECT_EQ(choosePose(s, false, true, kT0), Pose::Sleep);
}
