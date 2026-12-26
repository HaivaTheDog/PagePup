#include <HalStorage.h>
#include <gtest/gtest.h>

#include <cstring>

#include "DogCustomPets.h"
#include "DogEngine.h"
#include "DogStore.h"
#include "activities/reader/ProgressRecord.h"

using namespace dog;

namespace {

constexpr uint32_t kT0 = 1'800'000'000;

class DogStoreTest : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    DOG_STORE.resetForTest();
  }
};

}  // namespace

TEST_F(DogStoreTest, MissingFileLoadsFreshState) {
  EXPECT_FALSE(DOG_STORE.load());
  EXPECT_FALSE(DOG_STORE.state().hasDog);
}

TEST_F(DogStoreTest, RoundTripsState) {
  DogState& s = DOG_STORE.state();
  adopt(s, Breed::Newfoundland, 7, kT0);
  s.biscuits = 42;
  s.backpack[3] = Item::CozyBlanket;
  s.equipped[1] = Item::BowTie;
  onBookCompleted(s, 1234, 0);
  ASSERT_TRUE(DOG_STORE.save());

  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  const DogState& loaded = DOG_STORE.state();
  EXPECT_TRUE(loaded.hasDog);
  EXPECT_EQ(loaded.breed, Breed::Newfoundland);
  EXPECT_EQ(loaded.nameIndex, 7);
  EXPECT_EQ(loaded.biscuits, 42);
  EXPECT_EQ(loaded.backpack[3], Item::CozyBlanket);
  EXPECT_EQ(loaded.equipped[1], Item::BowTie);
  EXPECT_EQ(loaded.paidCount, 1);
}

TEST_F(DogStoreTest, AlternatesSlotsAndLoadsNewest) {
  DogState& s = DOG_STORE.state();
  adopt(s, Breed::Husky, 1, kT0);
  for (uint16_t i = 1; i <= 5; ++i) {
    s.biscuits = i;
    ASSERT_TRUE(DOG_STORE.save());
  }
  EXPECT_TRUE(Storage.exists(DogStore::STATE_PATH));
  EXPECT_TRUE(Storage.exists(DogStore::STATE_BACKUP_PATH));
  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  EXPECT_EQ(DOG_STORE.state().biscuits, 5);
}

TEST_F(DogStoreTest, TornWriteFallsBackToPreviousSave) {
  DogState& s = DOG_STORE.state();
  adopt(s, Breed::Husky, 1, kT0);
  s.biscuits = 10;
  ASSERT_TRUE(DOG_STORE.save());  // primary
  s.biscuits = 20;
  ASSERT_TRUE(DOG_STORE.save());  // backup (newest)
  // Corrupt the newest slot as a torn write would.
  Storage.data(DogStore::STATE_BACKUP_PATH).bytes[20] ^= 0xFF;
  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  EXPECT_EQ(DOG_STORE.state().biscuits, 10);
  // The next save overwrites the corrupt slot, keeping the good one.
  DOG_STORE.state().biscuits = 30;
  ASSERT_TRUE(DOG_STORE.save());
  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  EXPECT_EQ(DOG_STORE.state().biscuits, 30);
}

TEST_F(DogStoreTest, SanitizesOutOfRangeValues) {
  DogState& s = DOG_STORE.state();
  adopt(s, Breed::Husky, 1, kT0);
  s.biscuits = 9999;
  s.backpack[0] = static_cast<Item>(200);
  s.equipped[0] = Item::BowTie;  // wearable in the toy slot
  ASSERT_TRUE(DOG_STORE.save());
  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  EXPECT_EQ(DOG_STORE.state().biscuits, kWalletCap);
  EXPECT_EQ(DOG_STORE.state().backpack[0], Item::None);
  EXPECT_EQ(DOG_STORE.state().equipped[0], Item::None);
}

TEST_F(DogStoreTest, DirtyFlagControlsSaving) {
  EXPECT_TRUE(DOG_STORE.saveIfDirty());
  EXPECT_FALSE(Storage.exists(DogStore::STATE_PATH));
  DOG_STORE.markDirty();
  EXPECT_TRUE(DOG_STORE.saveIfDirty());
  EXPECT_TRUE(Storage.exists(DogStore::STATE_PATH));
  EXPECT_FALSE(DOG_STORE.dirty());
}

TEST_F(DogStoreTest, MemorialsAppendAndReadNewestFirst) {
  for (uint8_t i = 0; i < 3; ++i) {
    MemorialRecord r{};
    r.kind = MemorialKind::Deceased;
    r.nameIndex = i;
    r.totalPages = 100u * i;
    ASSERT_TRUE(DOG_STORE.appendMemorial(r));
  }
  MemorialRecord retired{};
  retired.kind = MemorialKind::Retired;
  retired.nameIndex = 9;
  ASSERT_TRUE(DOG_STORE.appendMemorial(retired));

  EXPECT_EQ(DOG_STORE.memorialCount(MemorialKind::Deceased), 3);
  EXPECT_EQ(DOG_STORE.memorialCount(MemorialKind::Retired), 1);
  MemorialRecord out{};
  ASSERT_TRUE(DOG_STORE.readMemorial(MemorialKind::Deceased, 0, out));
  EXPECT_EQ(out.nameIndex, 2);
  ASSERT_TRUE(DOG_STORE.readMemorial(MemorialKind::Deceased, 2, out));
  EXPECT_EQ(out.nameIndex, 0);
  EXPECT_FALSE(DOG_STORE.readMemorial(MemorialKind::Deceased, 3, out));
  ASSERT_TRUE(DOG_STORE.readMemorial(MemorialKind::Retired, 0, out));
  EXPECT_EQ(out.nameIndex, 9);
}

TEST_F(DogStoreTest, TornMemorialAppendIsIgnoredAndRealigned) {
  MemorialRecord r{};
  r.kind = MemorialKind::Deceased;
  r.nameIndex = 4;
  ASSERT_TRUE(DOG_STORE.appendMemorial(r));
  auto& bytes = Storage.data(DogStore::CEMETERY_PATH).bytes;
  bytes.resize(bytes.size() + 5, 0xAB);  // partial record
  EXPECT_EQ(DOG_STORE.memorialCount(MemorialKind::Deceased), 1);
  r.nameIndex = 5;
  ASSERT_TRUE(DOG_STORE.appendMemorial(r));
  MemorialRecord out{};
  ASSERT_TRUE(DOG_STORE.readMemorial(MemorialKind::Deceased, 0, out));
  EXPECT_EQ(out.nameIndex, 5);
}

// Rewrites the newest save the way an older build wrote it: versions 2 to 6
// stop before secondsPerPoint, version 7 before the custom pet, version 8 before the ledger.
static void downgradeSave(const uint16_t version) {
  auto& bytes = Storage.data(DogStore::STATE_PATH).bytes;
  const size_t payload = progress_record::readU16(bytes.data() + 6);
  const size_t oldState = version < 7   ? offsetof(DogState, secondsPerPoint)
                          : version == 7 ? offsetof(DogState, custom)
                                         : offsetof(DogState, ledger);
  const size_t oldPayload = 8 + oldState;
  // Drop the newer tail fields, keep the 8-byte trailer.
  bytes.erase(bytes.begin() + oldPayload, bytes.begin() + payload);
  progress_record::writeU16(bytes.data() + 4, version);
  progress_record::writeU16(bytes.data() + 6, static_cast<uint16_t>(oldPayload));
  progress_record::writeU32(bytes.data() + oldPayload + 4, progress_record::crc32(bytes.data(), oldPayload + 4));
}

TEST_F(DogStoreTest, Version5SaveKeepsTheStageGrownUnderOldThresholds) {
  DogState& s = DOG_STORE.state();
  adopt(s, Breed::Husky, 1, kT0);
  s.totalPages = 250;  // an adult under the old 200-page puppy stage
  s.stageReached = 0;  // was a zero byte
  s.hungerSeconds = 40 * (kSecondsPerDay / 150);
  ASSERT_TRUE(DOG_STORE.save());
  downgradeSave(5);
  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  EXPECT_EQ(DOG_STORE.state().stageReached, static_cast<uint8_t>(Stage::Adult));
  EXPECT_EQ(stageOf(DOG_STORE.state()), Stage::Adult);
  EXPECT_EQ(hungerPoints(DOG_STORE.state()), 40);
  EXPECT_EQ(DOG_STORE.state().secondsPerPoint, kSecondsPerPoint);
}

TEST_F(DogStoreTest, SaveFromABuildWithAnotherDecayRateKeepsItsPoints) {
  DogState& s = DOG_STORE.state();
  adopt(s, Breed::Husky, 1, kT0);
  ASSERT_TRUE(DOG_STORE.save());
  // Pretend a build decaying at 300 points a day wrote 60 hunger points.
  auto& bytes = Storage.data(DogStore::STATE_PATH).bytes;
  DogState saved{};
  memcpy(&saved, bytes.data() + 8, sizeof(saved));
  saved.secondsPerPoint = kSecondsPerDay / 300;
  saved.hungerSeconds = 60 * saved.secondsPerPoint;
  memcpy(bytes.data() + 8, &saved, sizeof(saved));
  const size_t payload = progress_record::readU16(bytes.data() + 6);
  progress_record::writeU32(bytes.data() + payload + 4, progress_record::crc32(bytes.data(), payload + 4));
  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  EXPECT_EQ(hungerPoints(DOG_STORE.state()), 60);
}

TEST_F(DogStoreTest, Version7SaveLoadsWithoutACustomPet) {
  DogState& s = DOG_STORE.state();
  adopt(s, Breed::Corgi, 3, kT0);
  s.totalPages = 77;
  ASSERT_TRUE(DOG_STORE.save());
  downgradeSave(7);
  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  EXPECT_EQ(DOG_STORE.state().breed, Breed::Corgi);
  EXPECT_EQ(DOG_STORE.state().totalPages, 77u);
  EXPECT_EQ(DOG_STORE.state().custom.id[0], '\0');
}

TEST_F(DogStoreTest, CustomPetSurvivesASave) {
  CustomPet cat{};
  strcpy(cat.id, "cat");
  strcpy(cat.species, "Cat");
  strcpy(cat.young, "Kitten");
  strcpy(cat.name, "Mochi");
  adopt(DOG_STORE.state(), Breed::Custom, 0, kT0, &cat);
  ASSERT_TRUE(DOG_STORE.save());
  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  const DogState& s = DOG_STORE.state();
  EXPECT_EQ(s.breed, Breed::Custom);
  EXPECT_STREQ(s.custom.id, "cat");
  EXPECT_STREQ(petName(s), "Mochi");
}

TEST_F(DogStoreTest, CustomPetWithoutAFolderNameBecomesAHusky) {
  DogState& s = DOG_STORE.state();
  adopt(s, Breed::Husky, 0, kT0);
  s.breed = Breed::Custom;  // a damaged save: custom with no folder
  ASSERT_TRUE(DOG_STORE.save());
  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  EXPECT_EQ(DOG_STORE.state().breed, Breed::Husky);
}

TEST_F(DogStoreTest, CustomMemorialKeepsThePetsWords) {
  CustomPet cat{};
  strcpy(cat.id, "cat");
  strcpy(cat.species, "Cat");
  strcpy(cat.name, "Mochi");
  DogState& s = DOG_STORE.state();
  adopt(s, Breed::Custom, 0, kT0, &cat);
  const MemorialRecord gone = retire(s, kT0 + 10 * kSecondsPerDay);
  ASSERT_TRUE(DOG_STORE.appendMemorial(gone));
  EXPECT_STREQ(memorialName(gone, s), "Mochi");
  // A dog after it: the cat's memorial still knows its name.
  adopt(s, Breed::Husky, 2, kT0 + 11 * kSecondsPerDay);
  MemorialRecord read{};
  ASSERT_TRUE(DOG_STORE.readMemorial(MemorialKind::Retired, 0, read));
  EXPECT_EQ(read.breed, Breed::Custom);
  CustomPet words{};
  ASSERT_TRUE(DOG_STORE.readCustomMemorial(read, words));
  EXPECT_STREQ(words.species, "Cat");
  EXPECT_STREQ(words.name, "Mochi");
}

TEST(DogPetText, ReadsTheKeysTrimmedAndCut) {
  const char text[] = "# My cat\r\nSpecies = Cat\r\nyoung=Kitten\nname=A name that is far too long\nbogus=1\n";
  CustomPet pet{};
  custom::parsePetText(text, sizeof(text) - 1, "cat", pet);
  EXPECT_STREQ(pet.id, "cat");
  EXPECT_STREQ(pet.species, "Cat");
  EXPECT_STREQ(pet.young, "Kitten");
  EXPECT_STREQ(pet.name, "A name that is ");  // 15 characters fit
}

TEST(DogPetText, SpeciesFallsBackToTheFolder) {
  const char text[] = "young=Owlet";
  CustomPet pet{};
  custom::parsePetText(text, sizeof(text) - 1, "owl", pet);
  EXPECT_STREQ(pet.species, "owl");
  EXPECT_STREQ(pet.young, "Owlet");
  EXPECT_EQ(pet.name[0], '\0');
}

TEST_F(DogStoreTest, ReadingSurvivesASave) {
  DogState& s = DOG_STORE.state();
  adopt(s, Breed::Husky, 0, kT0);
  PageCreditTracker t;
  notePageShown(s, t, 9, 0, 0);
  EXPECT_TRUE(notePageShown(s, t, 9, 1, kPageDwellMs));
  ASSERT_TRUE(DOG_STORE.save());
  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  EXPECT_EQ(DOG_STORE.state().totalPages, 1u);
  EXPECT_EQ(DOG_STORE.state().biscuits, 1);
  PageCreditTracker again;
  notePageShown(DOG_STORE.state(), again, 9, 0, 0);
  EXPECT_TRUE(notePageShown(DOG_STORE.state(), again, 9, 1, kPageDwellMs));  // re-reading pays
}

TEST_F(DogStoreTest, Version8SaveLoadsAndPays) {
  DogState& s = DOG_STORE.state();
  adopt(s, Breed::Husky, 0, kT0);
  s.legacyProgress[0] = BookProgress{9, 500};  // locked by an old jump ahead
  s.legacyProgressCount = 1;
  s.biscuits = 12;
  ASSERT_TRUE(DOG_STORE.save());
  downgradeSave(8);
  DOG_STORE.resetForTest();
  ASSERT_TRUE(DOG_STORE.load());
  EXPECT_EQ(DOG_STORE.state().biscuits, 12);
  EXPECT_EQ(DOG_STORE.state().ledgerCount, 0);
  EXPECT_EQ(DOG_STORE.state().legacyProgressCount, 0);
  PageCreditTracker t;
  notePageShown(DOG_STORE.state(), t, 9, 20, 0);
  EXPECT_TRUE(notePageShown(DOG_STORE.state(), t, 9, 21, kPageDwellMs));  // page 20 pays now
}

