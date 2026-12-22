#pragma once

#include <PagePupTuning.h>

#include <cstdint>

// Read-to-feed dog companion: shared enums and tuning constants.
// The game numbers come from pagepup-tuning.yaml (via the generated
// PagePupTuning.h); see docs/dog-companion.md for the rules they encode.
namespace dog {

// Ids are persisted: append new breeds, never renumber.
enum class Breed : uint8_t {
  Husky = 0,
  Newfoundland = 1,
  Dalmatian = 2,
  Corgi = 3,
  GoldenRetriever = 4,
  Chameleon = 5,  // rare adoption roll
  PetRock = 6,    // given after kPetRockDeaths deaths in a row
  Hedgehog = 7,   // given after a pet earns every achievement
  Custom = 8,     // a drop-in pet from /dog/pets/<id>/ on the SD card (DogState::custom says which)
};
constexpr uint8_t kBreedCount = 9;
// Breeds an ordinary adoption picks from (the dogs).
constexpr uint8_t kDogBreedCount = 5;
// An adoption roll is a chameleon one time in this many.
constexpr uint32_t kChameleonOdds = tuning::kChameleonOdds;
// Deaths in a row, with no retirement between them, that earn a pet rock.
constexpr uint8_t kPetRockDeaths = tuning::kPetRockDeaths;

constexpr bool isPetRock(const Breed breed) { return breed == Breed::PetRock; }
constexpr bool isHedgehog(const Breed breed) { return breed == Breed::Hedgehog; }

enum class Stage : uint8_t { Puppy = 0, Adult = 1, Senior = 2 };

enum class Mood : uint8_t { Happy, Okay, Sad, Hungry, Deceased };

// Scene art per pet; ids match the SD pack file names (see DogPack).
enum class Pose : uint8_t { Stand, Sit, Happy, Sad, Sleep };
constexpr uint8_t kPoseCount = 5;

enum class Slot : uint8_t { Toy = 0, Wearable = 1, Comfort = 2 };
constexpr uint8_t kSlotCount = 3;

// Ids are persisted: append new items, never renumber.
enum class Item : uint8_t {
  None = 0,
  // Toy
  TennisBall,
  RopeTug,
  PlushSquirrel,
  SqueakyBone,
  // Wearable
  PlaidBandana,
  BowTie,
  LittleCrown,
  KnittedBeanie,
  // Comfort
  PlushBed,
  CozyBlanket,
  FancyBowl,
  DoghouseBanner,
};
constexpr uint8_t kItemCount = 12;
constexpr uint8_t kItemsPerSlot = 4;

constexpr bool isRealItem(const Item item) {
  return static_cast<uint8_t>(item) >= 1 && static_cast<uint8_t>(item) <= kItemCount;
}
// Only meaningful for real items (see isRealItem).
constexpr Slot slotOf(const Item item) { return static_cast<Slot>((static_cast<uint8_t>(item) - 1) / kItemsPerSlot); }
constexpr uint8_t itemIndex(const Item item) { return static_cast<uint8_t>(item) - 1; }

// --- Time & stats ---------------------------------------------------------
// Stats decay kPointsPerDay points per awake day (150: full to empty in 16
// hours). They are stored as "seconds of stat remaining" so decay is exact
// integer math with no drift. Saves record the rate; DogStore rescales.
constexpr uint32_t kSecondsPerDay = 86400;
constexpr uint32_t kPointsPerDay = tuning::kPointsPerDay;
constexpr uint32_t kSecondsPerPoint = kSecondsPerDay / kPointsPerDay;
constexpr uint8_t kStatMaxPoints = 100;
constexpr uint32_t kStatMaxSeconds = kStatMaxPoints * kSecondsPerPoint;
constexpr uint8_t kAdoptStartPoints = tuning::kAdoptStartPoints;
// Death after 24 hours continuously at 0 hunger (40 hours from full), counted
// in drain time: night hours count for less (see kNightDrainDivisor).
constexpr uint32_t kStarveDeathSeconds = tuning::kStarveDeathSeconds;
// The pet sleeps from kNightStartHour to kNightEndHour local time. Asleep,
// hunger, happiness and the starving clock run kNightDrainDivisor times slower.
constexpr uint32_t kNightStartHour = tuning::kNightStartHour;
constexpr uint32_t kNightEndHour = tuning::kNightEndHour;
constexpr uint32_t kNightDrainDivisor = tuning::kNightDrainDivisor;

// --- Mood thresholds (points) ---------------------------------------------
constexpr uint8_t kHappyMoodMin = 60;

// --- Growth (lifetime pages with this dog) --------------------------------
// A pet never grows backwards: DogState::stageReached keeps its furthest stage
// when these change.
constexpr uint32_t kAdultPages = tuning::kAdultPages;
constexpr uint32_t kSeniorPages = tuning::kSeniorPages;

// --- Economy ---------------------------------------------------------------
constexpr uint16_t kWalletCap = tuning::kWalletCap;
constexpr uint32_t kPageDwellMs = tuning::kPageDwellMs;
// One biscuit for every this many new pages read with the current pet.
constexpr uint32_t kPagesPerBiscuit = tuning::kPagesPerBiscuit;
// Bonus biscuits the first time each book is finished with the current pet.
constexpr uint16_t kBiscuitsPerBook = tuning::kBiscuitsPerBook;

constexpr uint16_t kFeedCost = tuning::kFeedCost;
constexpr uint8_t kFeedHunger = tuning::kFeedHunger;
constexpr uint8_t kFeedBlockedAbove = 90;

constexpr uint16_t kTreatCost = tuning::kTreatCost;
constexpr uint8_t kTreatHunger = tuning::kTreatHunger;
constexpr uint8_t kTreatHappiness = tuning::kTreatHappiness;

constexpr uint16_t kPlayCost = tuning::kPlayCost;
constexpr uint8_t kPlayHappiness = tuning::kPlayHappiness;
constexpr uint8_t kPlayHungerCost = tuning::kPlayHungerCost;
constexpr uint8_t kPlayBlockedAbove = 90;

constexpr uint8_t kPetHappiness = tuning::kPetHappiness;
constexpr uint32_t kPetCooldownSeconds = tuning::kPetCooldownSeconds;

// --- Inventory & ledgers ---------------------------------------------------
constexpr uint8_t kBackpackSize = 6;
constexpr uint16_t kDiscardRefund = 10;
constexpr uint8_t kPaidBooksCap = 128;  // books that already paid loot (ring)
constexpr uint8_t kProgressCap = 32;    // save versions 1 to 8: books with a furthest-page record
constexpr uint8_t kLedgerBooks = 32;    // books whose read pages are remembered (ring)
constexpr uint8_t kLedgerRanges = 3;    // separate stretches of read pages per book

// --- Achievements (the shelf) -----------------------------------------------
// Ids are bit positions in DogState::earned / everEarned: append, never renumber.
enum class Achievement : uint8_t {
  FirstBook = 0,  // finish a book together
  Pages100,       // 100 pages together
  Pages500,
  Pages1000,
  Books5,     // finish 5 books together
  Streak7,    // read on 7 days in a row
  BigDay,     // read kBigDayPages pages in one day
  NightOwl,   // read between 22:00 and 04:00
  EarlyBird,  // read between 04:00 and 07:00
  GrownUp,    // grow up to an adult
  Senior,     // grow up to a senior
  WellFed,    // never hit 0 hunger for kWellFedSeconds
};
constexpr uint8_t kAchievementCount = 12;
constexpr uint32_t kAllAchievements = (1u << kAchievementCount) - 1;
constexpr uint32_t achievementBit(const Achievement a) { return 1u << static_cast<uint8_t>(a); }

constexpr uint16_t kBigDayPages = 50;
constexpr uint16_t kStreakDays = 7;
constexpr uint16_t kBooksForShelf = 5;
constexpr uint32_t kWellFedSeconds = 7u * kSecondsPerDay;
constexpr uint16_t kNightOwlFromMinute = 22 * 60;  // until kEarlyBirdFromMinute
constexpr uint16_t kEarlyBirdFromMinute = 4 * 60;
constexpr uint16_t kEarlyBirdUntilMinute = 7 * 60;

}  // namespace dog
