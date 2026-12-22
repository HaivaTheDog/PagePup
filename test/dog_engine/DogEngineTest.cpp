#include <gtest/gtest.h>

#include "DogEngine.h"
#include "DogNames.h"

using namespace dog;

namespace {

constexpr uint32_t kT0 = 1'800'000'000;  // a plausible 2027 epoch
constexpr uint32_t kHour = 3600;
constexpr uint32_t kDay = kSecondsPerDay;
// A newly adopted pet's 80 points run out after this long without reading.
constexpr uint32_t kEmptyAfter = 80 * kSecondsPerPoint;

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
  for (const Breed breed : {Breed::Corgi, Breed::Husky, Breed::Newfoundland}) {
    for (uint8_t current = 0; current < kNameTableCount; ++current) {
      for (uint32_t roll = 0; roll < 100; ++roll) {
        const uint8_t next = rerollName(breed, current, roll);
        EXPECT_NE(next, current);
        EXPECT_LT(next, kNameTableCount);
      }
    }
  }
}

TEST(DogAdopt, ChameleonIsAlwaysReverie) {
  for (uint32_t roll = 0; roll < 1000; ++roll) {
    EXPECT_EQ(rollName(Breed::Chameleon, roll), kNameReverie);
    EXPECT_EQ(rerollName(Breed::Chameleon, kNameReverie, roll), kNameReverie);
  }
  EXPECT_STREQ(dogName(kNameReverie), "Reverie");
}

TEST(DogAdopt, GrimAndHaivaAreLikelierForTheirBreedOnly) {
  uint32_t grim = 0, haiva = 0, corgiSpecial = 0, newfOther = 0;
  for (uint32_t roll = 0; roll < 10000; ++roll) {
    const uint8_t newf = rollName(Breed::Newfoundland, roll);
    if (newf == kNameGrim) ++grim;
    if (newf == kNameHaiva || newf == kNameReverie || newf == kNameZero) ++newfOther;
    if (rollName(Breed::Husky, roll) == kNameHaiva) ++haiva;
    if (rollName(Breed::Corgi, roll) >= kNameCount) ++corgiSpecial;
  }
  EXPECT_EQ(grim, 10000 / kSpecialNameOdds);  // 10%, against 2.5% for a name
  EXPECT_EQ(haiva, 10000 / kSpecialNameOdds);
  EXPECT_EQ(newfOther, 0u);
  EXPECT_EQ(corgiSpecial, 0u);
  EXPECT_STREQ(dogName(kNameGrim), "Grim");
  EXPECT_STREQ(dogName(kNameHaiva), "Haiva");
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
  EXPECT_EQ(readPages(s, t, 42, kPagesPerBiscuit), kPagesPerBiscuit);
  EXPECT_EQ(s.biscuits, 1);
  EXPECT_EQ(onBookCompleted(s, 42, 0).result, LootResult::Added);
  EXPECT_TRUE(equipFromBackpack(s, 0));
  const MemorialRecord r = retire(s, kT0 + kDay);
  EXPECT_EQ(r.breed, Breed::PetRock);
  EXPECT_EQ(s.biscuits, 1);  // retirement keeps the wallet
}

// ---- Decay & death ---------------------------------------------------------

TEST(DogDecay, HundredFiftyPointsPerDay) {
  static_assert(kSecondsPerPoint == 576, "150 points a day");
  DogState s = freshDog();
  tick(s, kT0 + 4 * kHour);  // 25 points
  EXPECT_EQ(hungerPoints(s), 55);
  EXPECT_EQ(happinessPoints(s), 55);
  tick(s, kT0 + 8 * kHour);
  EXPECT_EQ(hungerPoints(s), 30);
}

TEST(DogDecay, FullToEmptyInSixteenHoursThenDeadADayLater) {
  DogState s = freshDog();
  s.hungerSeconds = kStatMaxSeconds;
  tick(s, kT0 + 16 * kHour - 1);
  EXPECT_GT(s.hungerSeconds, 0u);
  tick(s, kT0 + 16 * kHour);
  EXPECT_EQ(s.hungerSeconds, 0u);
  EXPECT_FALSE(tick(s, kT0 + 40 * kHour - 1).died);
  EXPECT_TRUE(tick(s, kT0 + 40 * kHour).died);
}

// kT0 is 08:00 UTC; with a UTC offset of 0 the night is 20:00 to 06:00.
TEST(DogNight, DrainsAQuarterAsFastWhileAsleep) {
  static_assert(kNightStartHour == 20 && kNightEndHour == 6 && kNightDrainDivisor == 4, "night rules");
  DogState s = freshDog();
  s.hungerSeconds = kStatMaxSeconds;
  s.happinessSeconds = kStatMaxSeconds;
  tick(s, kT0 + 12 * kHour, 0);  // 08:00 to 20:00: all day
  EXPECT_EQ(s.hungerSeconds, kStatMaxSeconds - 12 * kHour);
  tick(s, kT0 + 22 * kHour, 0);  // 20:00 to 06:00: ten hours asleep count as 2.5
  EXPECT_EQ(s.hungerSeconds, kStatMaxSeconds - 12 * kHour - 10 * kHour / 4);
  EXPECT_EQ(s.happinessSeconds, s.hungerSeconds);
}

TEST(DogNight, FollowsTheLocalClock) {
  // Four hours east of UTC, 08:00 UTC is noon: eight hours later is 20:00 local.
  DogState s = freshDog();
  s.hungerSeconds = kStatMaxSeconds;
  tick(s, kT0 + 8 * kHour, 4 * 3600);
  EXPECT_EQ(s.hungerSeconds, kStatMaxSeconds - 8 * kHour);
  tick(s, kT0 + 9 * kHour, 4 * 3600);  // the first hour asleep
  EXPECT_EQ(s.hungerSeconds, kStatMaxSeconds - 8 * kHour - kHour / 4);
}

TEST(DogNight, ManySmallTicksAtNightMatchOneBigTick) {
  DogState a = freshDog();
  DogState b = freshDog();
  a.hungerSeconds = b.hungerSeconds = kStatMaxSeconds;
  const uint32_t dusk = kT0 + 12 * kHour;
  tick(a, dusk, 0);
  tick(b, dusk, 0);
  for (uint32_t t = dusk; t <= dusk + 10 * kHour; t += 7) tick(a, t, 0);
  tick(b, dusk + 10 * kHour, 0);
  EXPECT_NEAR(static_cast<double>(a.hungerSeconds), static_cast<double>(b.hungerSeconds), kNightDrainDivisor);
}

TEST(DogNight, StarvingClockSlowsDownToo) {
  // Empty at 20:00: the next 24 hours hold 10 asleep (2.5 of drain time) and
  // 14 awake, so the pet is 16.5 hours into its 24 and still alive.
  DogState s = freshDog();
  s.hungerSeconds = 0;
  s.lastTickTime = kT0 + 12 * kHour;
  EXPECT_FALSE(tick(s, kT0 + 36 * kHour, 0).died);
  EXPECT_EQ(s.starvingSeconds, 14 * kHour + 10 * kHour / 4);
}

TEST(DogDecay, ManySmallTicksMatchOneBigTick) {
  DogState a = freshDog();
  DogState b = freshDog();
  for (uint32_t t = kT0; t <= kT0 + kDay; t += 7) tick(a, t);
  tick(b, kT0 + kDay - kDay % 7);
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

TEST(DogDeath, WarnsAtZeroHungerThenDiesAfter24Hours) {
  DogState s = freshDog();
  // 80 points last 19.2 hours.
  const uint32_t empty = kT0 + kEmptyAfter;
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
  EXPECT_EQ(out.record.daysLived, 1);
  EXPECT_FALSE(s.hasDog);
}

TEST(DogDeath, DeathTimeIsExactEvenWhenNoticedLate) {
  DogState s = freshDog();
  const TickOutcome out = tick(s, kT0 + 30 * kDay);
  ASSERT_TRUE(out.died);
  EXPECT_EQ(out.record.endTime, kT0 + kEmptyAfter + kStarveDeathSeconds);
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
  const uint32_t empty = kT0 + kEmptyAfter;
  tick(s, empty + 20 * kHour);
  ASSERT_EQ(perform(s, CareAction::Feed, empty + 20 * kHour), CareResult::Ok);
  EXPECT_EQ(s.starvingSeconds, 0u);
  EXPECT_EQ(hungerPoints(s), 25);
  // 25 points = 4 hours, then a fresh 24 h.
  EXPECT_FALSE(tick(s, empty + 20 * kHour + 4 * kHour + kStarveDeathSeconds - 1).died);
}

// ---- Pet sitter ------------------------------------------------------------

TEST(DogSitter, FreezesEverythingIncludingStarvation) {
  DogState s = freshDog();
  const uint32_t empty = kT0 + kEmptyAfter;
  tick(s, empty + 20 * kHour);
  const uint32_t starving = s.starvingSeconds;
  const uint32_t happiness = s.happinessSeconds;

  setSitter(s, true, empty + 20 * kHour);
  EXPECT_FALSE(tick(s, empty + 20 * kHour + 365 * kDay).died);
  EXPECT_TRUE(s.hasDog);
  EXPECT_EQ(s.starvingSeconds, starving);
  EXPECT_EQ(s.happinessSeconds, happiness);

  // No top-up on return, and decay resumes from where it froze.
  const uint32_t back = empty + 20 * kHour + 365 * kDay;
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
  tick(s, kT0 + 20 * kDay + 4 * kHour);
  EXPECT_EQ(hungerPoints(s), 55);
}

// ---- Care ------------------------------------------------------------------

TEST(DogCare, CostsAndEffects) {
  DogState s = freshDog();
  const uint32_t t = kT0 + 40 * kSecondsPerPoint;
  tick(s, t);  // 40 / 40
  s.biscuits = 100;
  ASSERT_EQ(perform(s, CareAction::Feed, t), CareResult::Ok);
  EXPECT_EQ(hungerPoints(s), 65);
  ASSERT_EQ(perform(s, CareAction::Treat, t), CareResult::Ok);
  EXPECT_EQ(hungerPoints(s), 75);
  EXPECT_EQ(happinessPoints(s), 65);
  ASSERT_EQ(perform(s, CareAction::Play, t), CareResult::Ok);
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

TEST(DogCare, PetIsFreeWithTwoHourCooldown) {
  DogState s = freshDog();
  s.happinessSeconds = 10 * kSecondsPerPoint;
  EXPECT_EQ(perform(s, CareAction::Pet, 0), CareResult::NoTrustedTime);
  ASSERT_EQ(perform(s, CareAction::Pet, kT0), CareResult::Ok);
  EXPECT_EQ(happinessPoints(s), 15);
  EXPECT_EQ(perform(s, CareAction::Pet, kT0 + 2 * kHour - 1), CareResult::Cooldown);
  EXPECT_EQ(perform(s, CareAction::Pet, kT0 + 2 * kHour), CareResult::Ok);
  EXPECT_EQ(s.biscuits, 0);
}

// ---- Reading -----------------------------------------------------------------

TEST(DogReading, OneBiscuitPerPageWithDwell) {
  static_assert(kPagesPerBiscuit == 1, "one biscuit every new page");
  DogState s = freshDog();
  PageCreditTracker t;
  EXPECT_EQ(readPages(s, t, 1, 3), 3u);
  EXPECT_EQ(s.biscuits, 3);
  EXPECT_EQ(readPages(s, t, 1, 18, 3), 18u);
  EXPECT_EQ(s.biscuits, 21);
  EXPECT_EQ(s.totalPages, 21u);
}

TEST(DogReading, RedrawingThePageKeepsItsTimer) {
  // The reader redraws the page it shows (menus, status bar, refreshes). A redraw
  // just before the turn must not restart the page's timer.
  DogState s = freshDog();
  PageCreditTracker t;
  notePageShown(s, t, 1, 0, 0);
  notePageShown(s, t, 1, 0, kPageDwellMs - 100);  // redrawn a moment before turning
  EXPECT_TRUE(notePageShown(s, t, 1, 1, kPageDwellMs + 1));
  EXPECT_EQ(s.biscuits, 1);
  // Redraws never pay by themselves.
  EXPECT_FALSE(notePageShown(s, t, 1, 1, 10 * kPageDwellMs));
  EXPECT_EQ(s.biscuits, 1);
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
  // A page never read before earns again.
  EXPECT_TRUE(notePageShown(s, t, 1, 11, 220000));
}

TEST(DogReading, JumpingAheadDoesNotLockThePagesInBetween) {
  // Read to page 20, peek at the ending (pages 500 to 503), go back and read on.
  DogState s = freshDog();
  PageCreditTracker t;
  EXPECT_EQ(readPages(s, t, 1, 20), 20u);  // pages 0..19 pay
  // Jumping off page 20 pays for it (it was read; readPages doesn't count that
  // first move), then 500..502 pay.
  EXPECT_EQ(readPages(s, t, 1, 3, 500, 100000), 3u);
  EXPECT_EQ(readPages(s, t, 1, 29, 21, 200000), 29u);  // back to 21: 21..49 still pay
  // The peeked pages paid once: reading them again pays nothing (page 50, left
  // by the jump, pays uncounted), then new pages pay.
  EXPECT_EQ(readPages(s, t, 1, 3, 500, 300000), 0u);
  EXPECT_EQ(readPages(s, t, 1, 5, 503, 400000), 5u);
  EXPECT_EQ(s.totalPages, 59u);
}

TEST(DogReading, ReadingUpToAPeekJoinsTheStretches) {
  DogState s = freshDog();
  PageCreditTracker t;
  readPages(s, t, 1, 10);              // 0..9
  readPages(s, t, 1, 5, 20, 100000);   // 20..24 (a jump ahead)
  readPages(s, t, 1, 10, 10, 200000);  // 10..19, then on into 20
  ASSERT_EQ(s.ledgerCount, 1);
  int stretches = 0;
  for (const PageRange& r : s.ledger[0].read) stretches += r.end != 0;
  EXPECT_EQ(stretches, 1);
  EXPECT_EQ(s.totalPages, 25u);
}

TEST(DogReading, ChaptersReadInOrderStayOneStretch) {
  DogState s = freshDog();
  PageCreditTracker t;
  uint32_t ms = 0;
  // Three EPUB chapters of 4 pages each (keys spine << 16 | page).
  for (uint32_t spine = 0; spine < 3; ++spine) {
    for (uint32_t page = 0; page < 4; ++page) {
      notePageShown(s, t, 1, spine << 16 | page, ms);
      ms += kPageDwellMs;
    }
  }
  notePageShown(s, t, 1, 3u << 16, ms);
  EXPECT_EQ(s.totalPages, 12u);
  int stretches = 0;
  for (const PageRange& r : s.ledger[0].read) stretches += r.end != 0;
  EXPECT_EQ(stretches, 1);
}

TEST(DogReading, ManyJumpsStillPayEveryNewPageOnce) {
  DogState s = freshDog();
  PageCreditTracker t;
  uint32_t ms = 0;
  uint32_t paid = 0;
  // Five separate stretches: more than a book remembers. Each jump also pays
  // for the page jumped from (not counted by readPages).
  for (uint32_t start : {0u, 1000u, 2000u, 3000u, 4000u}) {
    paid += readPages(s, t, 1, 10, start, ms);
    ms += 100000;
  }
  EXPECT_EQ(paid, 5u * 10u);
  EXPECT_EQ(s.totalPages, 5u * 10u + 4u);
  // The stretch being read is always remembered: 4000.. never pays twice
  // (going back to it from 4010 is a backward jump, which pays nothing).
  EXPECT_EQ(readPages(s, t, 1, 10, 4000, ms), 0u);
}

TEST(DogReading, NextPageMeansATurnNotAJump) {
  EXPECT_TRUE(isNextPage(5, 6));
  EXPECT_FALSE(isNextPage(5, 7));
  EXPECT_TRUE(isNextPage(2u << 16 | 9, 3u << 16));      // next chapter
  EXPECT_TRUE(isNextPage(2u << 16 | 9, 4u << 16));      // past an empty chapter
  EXPECT_FALSE(isNextPage(2u << 16 | 9, 3u << 16 | 1));  // into a chapter
  EXPECT_FALSE(isNextPage(2u << 16 | 9, 9u << 16));      // far ahead
}

TEST(DogReading, SwitchingBooksDoesNotCreditAcrossBooks) {
  DogState s = freshDog();
  PageCreditTracker t;
  notePageShown(s, t, 1, 5, 0);
  EXPECT_FALSE(notePageShown(s, t, 2, 6, 10000));
  EXPECT_TRUE(notePageShown(s, t, 2, 7, 20000));
}

TEST(DogReading, WalletCapsAt250ButGrowthContinues) {
  DogState s = freshDog();
  PageCreditTracker t;
  readPages(s, t, 1, 1300);
  EXPECT_EQ(s.biscuits, kWalletCap);
  EXPECT_EQ(s.totalPages, 1300u);
  EXPECT_EQ(stageOf(s), Stage::Senior);
}

TEST(DogReading, NoDogNoCredit) {
  DogState s{};
  PageCreditTracker t;
  EXPECT_EQ(readPages(s, t, 1, 5), 0u);
  EXPECT_EQ(s.ledgerCount, 0);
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
  static_assert(kAdultPages == 400 && kSeniorPages == 1200, "puppy until 400 pages, adult until 1200");
  DogState s = freshDog();
  s.totalPages = kAdultPages - 1;
  EXPECT_EQ(stageOf(s), Stage::Puppy);
  s.totalPages = kAdultPages;
  EXPECT_EQ(stageOf(s), Stage::Adult);
  s.totalPages = kSeniorPages - 1;
  EXPECT_EQ(stageOf(s), Stage::Adult);
  EXPECT_FALSE(canRetire(s));
  s.totalPages = kSeniorPages;
  EXPECT_EQ(stageOf(s), Stage::Senior);
  EXPECT_TRUE(canRetire(s));
}

TEST(DogGrowth, NeverGrowsBackwards) {
  // A pet that grew up under lower thresholds keeps its stage.
  DogState s = freshDog();
  s.totalPages = 250;
  s.stageReached = static_cast<uint8_t>(Stage::Adult);
  EXPECT_EQ(stageOf(s), Stage::Adult);
  PageCreditTracker t;
  readPages(s, t, 1, 1);
  EXPECT_EQ(stageOf(s), Stage::Adult);
  EXPECT_EQ(s.stageReached, static_cast<uint8_t>(Stage::Adult));
  // Reading records growth as it happens; a new pet starts over.
  DogState p = freshDog();
  readPages(p, t, 2, kAdultPages);
  EXPECT_EQ(p.stageReached, static_cast<uint8_t>(Stage::Adult));
  adopt(p, Breed::Corgi, 1, kT0);
  EXPECT_EQ(stageOf(p), Stage::Puppy);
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

// ---- No reading drain ------------------------------------------------------

TEST(DogReading, ReadingDoesNotDrainStats) {
  DogState s = freshDog();
  PageCreditTracker t;
  notePageShown(s, t, 1, 0, 0);
  for (uint32_t i = 1; i <= 60; ++i) notePageShown(s, t, 1, i, i * 60000);
  EXPECT_EQ(s.hungerSeconds, 80 * kSecondsPerPoint);
  EXPECT_EQ(s.happinessSeconds, 80 * kSecondsPerPoint);
}

// ---- Achievements ------------------------------------------------------------

namespace {

LocalClock at(const uint32_t day, const uint16_t hour, const uint16_t minute = 0) {
  LocalClock c;
  c.valid = true;
  c.day = day;
  c.minute = static_cast<uint16_t>(hour * 60 + minute);
  return c;
}

// Reads `pages` new pages of `book` at a given local time, 3 s each.
void readAt(DogState& s, PageCreditTracker& t, const uint32_t book, const uint32_t pages, const LocalClock& clock,
            uint32_t& pos, uint32_t& ms) {
  notePageShown(s, t, book, pos, ms, clock);
  for (uint32_t i = 0; i < pages; ++i) {
    ms += kPageDwellMs;
    notePageShown(s, t, book, ++pos, ms, clock);
  }
}

}  // namespace

TEST(DogAchievements, PagesAndGrowth) {
  DogState s = freshDog();
  PageCreditTracker t;
  readPages(s, t, 1, 99);
  EXPECT_FALSE(hasEarned(s, Achievement::Pages100));
  readPages(s, t, 2, 1);
  EXPECT_TRUE(hasEarned(s, Achievement::Pages100));
  readPages(s, t, 3, kAdultPages - 100);
  EXPECT_TRUE(hasEarned(s, Achievement::GrownUp));
  EXPECT_FALSE(hasEarned(s, Achievement::Pages500));
  readPages(s, t, 4, kSeniorPages - kAdultPages);
  EXPECT_TRUE(hasEarned(s, Achievement::Pages500));
  EXPECT_TRUE(hasEarned(s, Achievement::Pages1000));
  EXPECT_TRUE(hasEarned(s, Achievement::Senior));
  EXPECT_EQ(earnedCount(s), 5);
}

TEST(DogAchievements, BooksFinishedOncePerBook) {
  DogState s = freshDog();
  onBookCompleted(s, 10, 0);
  EXPECT_TRUE(hasEarned(s, Achievement::FirstBook));
  onBookCompleted(s, 10, 0);
  for (uint32_t b = 11; b < 14; ++b) onBookCompleted(s, b, 0);
  EXPECT_EQ(s.booksFinished, 4);
  EXPECT_FALSE(hasEarned(s, Achievement::Books5));
  onBookCompleted(s, 14, 0);
  EXPECT_TRUE(hasEarned(s, Achievement::Books5));
}

TEST(DogAchievements, BigDayAndStreak) {
  DogState s = freshDog();
  PageCreditTracker t;
  uint32_t pos = 0, ms = 0;
  readAt(s, t, 1, 49, at(100, 12), pos, ms);
  EXPECT_FALSE(hasEarned(s, Achievement::BigDay));
  readAt(s, t, 1, 1, at(100, 13), pos, ms);
  EXPECT_TRUE(hasEarned(s, Achievement::BigDay));

  // A missed day restarts the streak.
  for (uint32_t day = 101; day <= 105; ++day) readAt(s, t, 1, 1, at(day, 12), pos, ms);
  EXPECT_EQ(s.streakDays, 6);
  readAt(s, t, 1, 1, at(107, 12), pos, ms);
  EXPECT_EQ(s.streakDays, 1);
  for (uint32_t day = 108; day <= 113; ++day) readAt(s, t, 1, 1, at(day, 12), pos, ms);
  EXPECT_TRUE(hasEarned(s, Achievement::Streak7));
}

TEST(DogAchievements, NightOwlAndEarlyBird) {
  DogState s = freshDog();
  PageCreditTracker t;
  uint32_t pos = 0, ms = 0;
  readAt(s, t, 1, 1, at(100, 21, 59), pos, ms);
  readAt(s, t, 1, 1, at(100, 7, 0), pos, ms);
  EXPECT_FALSE(hasEarned(s, Achievement::NightOwl));
  EXPECT_FALSE(hasEarned(s, Achievement::EarlyBird));
  readAt(s, t, 1, 1, at(100, 3, 59), pos, ms);
  EXPECT_TRUE(hasEarned(s, Achievement::NightOwl));
  readAt(s, t, 1, 1, at(100, 6, 59), pos, ms);
  EXPECT_TRUE(hasEarned(s, Achievement::EarlyBird));
}

TEST(DogAchievements, UntrustedClockSkipsTimeAchievements) {
  DogState s = freshDog();
  PageCreditTracker t;
  readPages(s, t, 1, 60);  // no LocalClock
  EXPECT_FALSE(hasEarned(s, Achievement::BigDay));
  EXPECT_EQ(s.lastReadDay, 0u);
}

TEST(DogAchievements, WellFedWeek) {
  DogState s = freshDog();
  s.biscuits = kWalletCap;
  // Feed every 4 hours for a week: hunger never reaches 0.
  for (uint32_t meal = 1; meal <= 42; ++meal) {
    const uint32_t now = kT0 + meal * 4 * kHour;
    tick(s, now);
    ASSERT_GT(hungerPoints(s), 0);
    perform(s, CareAction::Feed, now);
    s.biscuits = kWalletCap;
  }
  EXPECT_TRUE(hasEarned(s, Achievement::WellFed));
}

TEST(DogAchievements, HittingZeroRestartsTheWellFedWeek) {
  DogState s = freshDog();
  s.biscuits = kWalletCap;
  tick(s, kT0 + kDay);  // ran out
  EXPECT_EQ(s.wellFedSince, 0u);
  perform(s, CareAction::Feed, kT0 + kDay);
  EXPECT_EQ(s.wellFedSince, kT0 + kDay);
}

TEST(DogAchievements, SitterTimeDoesNotCountTowardWellFed) {
  DogState s = freshDog();
  setSitter(s, true, kT0 + kHour);
  tick(s, kT0 + 10 * kDay);
  setSitter(s, false, kT0 + 10 * kDay);
  tick(s, kT0 + 10 * kDay + 1);
  EXPECT_FALSE(hasEarned(s, Achievement::WellFed));
  EXPECT_EQ(s.wellFedSince, kT0 + 10 * kDay - kHour);
}

TEST(DogAchievements, LostOnDeathAndRetirementButShadowsStay) {
  DogState s = freshDog();
  onBookCompleted(s, 1, 0);
  ASSERT_TRUE(hasEarned(s, Achievement::FirstBook));
  EXPECT_NE(unseenAchievements(s), 0u);
  markShelfSeen(s);
  EXPECT_EQ(unseenAchievements(s), 0u);

  ASSERT_TRUE(tick(s, kT0 + 30 * kDay).died);
  EXPECT_FALSE(hasEarned(s, Achievement::FirstBook));
  EXPECT_TRUE(everEarned(s, Achievement::FirstBook));
  EXPECT_EQ(s.booksFinished, 0);

  adopt(s, Breed::Corgi, 0, kT0 + 30 * kDay);
  s.totalPages = 1000;
  retire(s, kT0 + 31 * kDay);
  EXPECT_EQ(earnedCount(s), 0);
  EXPECT_TRUE(everEarned(s, Achievement::FirstBook));
}

// ---- Hedgehog ----------------------------------------------------------------

TEST(DogHedgehog, LeavingWithTheWholeShelfMakesTheNextPetAHedgehog) {
  DogState s = freshDog();
  s.earned = kAllAchievements & ~achievementBit(Achievement::WellFed);
  s.totalPages = kSeniorPages;
  retire(s, kT0 + kDay);
  EXPECT_EQ(s.hedgehogDue, 0);  // one short of the full shelf

  adopt(s, Breed::Corgi, 0, kT0 + kDay);
  s.earned = kAllAchievements;
  s.totalPages = kSeniorPages;
  retire(s, kT0 + 2 * kDay);
  EXPECT_EQ(s.hedgehogDue, 1);

  adopt(s, Breed::Hedgehog, rollName(Breed::Hedgehog, 12345), kT0 + 2 * kDay);
  EXPECT_EQ(s.hedgehogDue, 0);
  EXPECT_EQ(s.nameIndex, kNameZero);
  EXPECT_STREQ(dogName(s.nameIndex), "Zero");
  EXPECT_EQ(rerollName(Breed::Hedgehog, kNameZero, 7), kNameZero);
}

TEST(DogHedgehog, DyingWithTheWholeShelfCountsToo) {
  DogState s = freshDog();
  s.earned = kAllAchievements;
  ASSERT_TRUE(tick(s, kT0 + 30 * kDay).died);
  EXPECT_EQ(s.hedgehogDue, 1);
}

TEST(DogHedgehog, NeverRolledAtRandom) {
  for (uint32_t roll = 0; roll < 100000; ++roll) EXPECT_NE(rollBreed(roll), Breed::Hedgehog);
}
