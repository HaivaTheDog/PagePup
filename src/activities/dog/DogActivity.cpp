#include "DogActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>

#include "components/UITheme.h"
#include "dog/DogCompanion.h"
#include "dog/DogNames.h"
#include "dog/DogRender.h"
#include "dog/DogStore.h"
#include "dog/DogTrophies.h"
#include "fontIds.h"

namespace {

using dog::Item;

// Backpack and item screens are hidden for now (see mainRows()).
constexpr bool kShowBackpack = false;

// The Care screen shows the dog bigger than the Home card.
constexpr int kSceneScale = 3;

const char* itemName(const Item item) {
  static const StrId kNames[dog::kItemCount] = {
      StrId::STR_DOG_ITEM_TENNIS_BALL,  StrId::STR_DOG_ITEM_ROPE_TUG,       StrId::STR_DOG_ITEM_PLUSH_SQUIRREL,
      StrId::STR_DOG_ITEM_SQUEAKY_BONE, StrId::STR_DOG_ITEM_PLAID_BANDANA,  StrId::STR_DOG_ITEM_BOW_TIE,
      StrId::STR_DOG_ITEM_LITTLE_CROWN, StrId::STR_DOG_ITEM_KNITTED_BEANIE, StrId::STR_DOG_ITEM_PLUSH_BED,
      StrId::STR_DOG_ITEM_COZY_BLANKET, StrId::STR_DOG_ITEM_FANCY_BOWL,     StrId::STR_DOG_ITEM_DOGHOUSE_BANNER,
  };
  if (!dog::isRealItem(item)) return tr(STR_DOG_EMPTY);
  return I18n::getInstance().get(kNames[dog::itemIndex(item)]);
}

const char* breedName(const dog::Breed breed) {
  switch (breed) {
    case dog::Breed::Husky:
      return tr(STR_DOG_BREED_HUSKY);
    case dog::Breed::Newfoundland:
      return tr(STR_DOG_BREED_NEWFOUNDLAND);
    case dog::Breed::Dalmatian:
      return tr(STR_DOG_BREED_DALMATIAN);
    case dog::Breed::Corgi:
      return tr(STR_DOG_BREED_CORGI);
    case dog::Breed::GoldenRetriever:
      return tr(STR_DOG_BREED_GOLDEN_RETRIEVER);
    case dog::Breed::Chameleon:
      return tr(STR_DOG_BREED_CHAMELEON);
    case dog::Breed::PetRock:
      return tr(STR_DOG_BREED_PET_ROCK);
    case dog::Breed::Hedgehog:
      return tr(STR_DOG_BREED_HEDGEHOG);
    case dog::Breed::Custom:
      return tr(STR_DOG_BREED_CUSTOM);
  }
  return tr(STR_DOG_BREED_HUSKY);
}

const char* stageName(const dog::Breed breed, const dog::Stage stage) {
  switch (stage) {
    case dog::Stage::Puppy:
      if (breed == dog::Breed::Chameleon) return tr(STR_DOG_STAGE_HATCHLING);
      if (breed == dog::Breed::Hedgehog) return tr(STR_DOG_STAGE_HOGLET);
      return tr(STR_DOG_STAGE_PUPPY);
    case dog::Stage::Adult:
      return tr(STR_DOG_STAGE_ADULT);
    case dog::Stage::Senior:
      return tr(STR_DOG_STAGE_SENIOR);
  }
  return "";
}

// "Puppy Husky", "Senior Chameleon", or just "Pet Rock" (rocks don't age visibly).
// A drop-in pet uses its own words: "Kitten", "Senior Cat".
void describe(const dog::Breed breed, const dog::Stage stage, char* buf, const size_t size,
              const dog::CustomPet* custom = nullptr) {
  if (breed == dog::Breed::Custom && custom && custom->species[0]) {
    if (stage == dog::Stage::Puppy && custom->young[0]) {
      snprintf(buf, size, "%s", custom->young);
    } else {
      snprintf(buf, size, "%s %s", stageName(breed, stage), custom->species);
    }
  } else if (dog::isPetRock(breed)) {
    snprintf(buf, size, "%s", breedName(breed));
  } else {
    snprintf(buf, size, "%s %s", stageName(breed, stage), breedName(breed));
  }
}

const char* moodName(const dog::Mood mood) {
  switch (mood) {
    case dog::Mood::Happy:
      return tr(STR_DOG_MOOD_HAPPY);
    case dog::Mood::Okay:
      return tr(STR_DOG_MOOD_OKAY);
    case dog::Mood::Sad:
      return tr(STR_DOG_MOOD_SAD);
    case dog::Mood::Hungry:
      return tr(STR_DOG_MOOD_HUNGRY);
    case dog::Mood::Deceased:
      return "";
  }
  return "";
}

const char* careMessage(const dog::CareResult result) {
  switch (result) {
    case dog::CareResult::Ok:
      return tr(STR_DOG_MSG_OK);
    case dog::CareResult::NoDog:
      return nullptr;
    case dog::CareResult::SitterActive:
      return tr(STR_DOG_SITTER_NOTE);
    case dog::CareResult::NotEnoughBiscuits:
      return tr(STR_DOG_MSG_NO_BISCUITS);
    case dog::CareResult::TooFull:
      return tr(STR_DOG_MSG_TOO_FULL);
    case dog::CareResult::TooHungry:
      return tr(STR_DOG_MSG_TOO_HUNGRY);
    case dog::CareResult::Cooldown:
      return nullptr;  // formatted with the name and time left by the caller
    case dog::CareResult::NoTrustedTime:
      return tr(STR_DOG_MSG_NO_TIME);
  }
  return nullptr;
}

dog::DogState& state() { return DOG_STORE.state(); }

// Shelf item name and how to earn it, by Achievement id.
const char* trophyName(const uint8_t index) {
  static const StrId kNames[dog::kAchievementCount] = {
      StrId::STR_DOG_TROPHY_BOOKEND,     StrId::STR_DOG_TROPHY_BOOKMARK,     StrId::STR_DOG_TROPHY_GOLDEN_BONE,
      StrId::STR_DOG_TROPHY_TROPHY,      StrId::STR_DOG_TROPHY_BOOK_STACK,   StrId::STR_DOG_TROPHY_DOGHOUSE,
      StrId::STR_DOG_TROPHY_TENNIS_BALL, StrId::STR_DOG_TROPHY_READING_LAMP, StrId::STR_DOG_TROPHY_MUG,
      StrId::STR_DOG_TROPHY_PUPPY_PHOTO, StrId::STR_DOG_TROPHY_SENIOR_PORTRAIT, StrId::STR_DOG_TROPHY_FOOD_BOWL,
  };
  return index < dog::kAchievementCount ? I18n::getInstance().get(kNames[index]) : "";
}

const char* trophyGoal(const uint8_t index) {
  static const StrId kGoals[dog::kAchievementCount] = {
      StrId::STR_DOG_GOAL_FIRST_BOOK, StrId::STR_DOG_GOAL_PAGES_100,  StrId::STR_DOG_GOAL_PAGES_500,
      StrId::STR_DOG_GOAL_PAGES_1000, StrId::STR_DOG_GOAL_BOOKS_5,    StrId::STR_DOG_GOAL_STREAK_7,
      StrId::STR_DOG_GOAL_BIG_DAY,    StrId::STR_DOG_GOAL_NIGHT_OWL,  StrId::STR_DOG_GOAL_EARLY_BIRD,
      StrId::STR_DOG_GOAL_GROWN_UP,   StrId::STR_DOG_GOAL_SENIOR,     StrId::STR_DOG_GOAL_WELL_FED,
  };
  return index < dog::kAchievementCount ? I18n::getInstance().get(kGoals[index]) : "";
}

// Lowest unseen achievement, or -1.
int firstUnseen(const dog::DogState& s) {
  const uint32_t unseen = dog::unseenAchievements(s);
  for (uint8_t i = 0; i < dog::kAchievementCount; ++i) {
    if (unseen & (1u << i)) return i;
  }
  return -1;
}

constexpr int kShelfColumns = 4;
constexpr int kShelfRows = (dog::kAchievementCount + kShelfColumns - 1) / kShelfColumns;
constexpr int kTrophyScale = 2;

}  // namespace

// ---- Lifecycle ---------------------------------------------------------------

void DogActivity::onEnter() {
  Activity::onEnter();
  dog::app::tickNow();
  status = nullptr;
  dog::MemorialRecord death{};
  if (dog::app::takeDeathAnnouncement(death)) {
    char text[sizeof(notice)];
    snprintf(text, sizeof(text), tr(STR_DOG_DIED_FORMAT), dog::memorialName(death, state()),
             static_cast<unsigned>(death.daysLived));
    showNotice(text);
  } else if (!state().hasDog) {
    startAdoption();
  } else if (kShowBackpack && dog::isRealItem(state().pendingItem)) {
    enterMode(Mode::PendingLoot);
  } else {
    enterMode(Mode::Main);
  }
  if (dog::app::hasLootAnnouncement()) {
    const dog::LootOutcome loot = dog::app::takeLootAnnouncement();
    snprintf(statusBuf, sizeof(statusBuf), tr(STR_DOG_LOOT_FORMAT), itemName(loot.item));
    if (kShowBackpack && mode == Mode::Main) status = statusBuf;
  }
  const int fresh = firstUnseen(state());
  if (fresh >= 0 && mode == Mode::Main) {
    snprintf(statusBuf, sizeof(statusBuf), tr(STR_DOG_SHELF_NEW_FORMAT), trophyName(static_cast<uint8_t>(fresh)));
    status = statusBuf;
    // The last item fills the shelf: hint at the hedgehog without naming it.
    if (state().earned == dog::kAllAchievements) status = tr(STR_DOG_SHELF_COMPLETE);
  }
  scene.allocate();
  updateScene();
  requestUpdate();
}

void DogActivity::onExit() {
  dog::app::flush();
  scene.release();
  sceneKey = 0xFFFF;
  Activity::onExit();
}

// ---- State helpers -----------------------------------------------------------

int DogActivity::mainRows(Row* out) const {
  int n = 0;
  out[n++] = Row::Feed;
  out[n++] = Row::Treat;
  out[n++] = Row::Play;
  out[n++] = Row::Pet;
  out[n++] = Row::Shelf;
  // The backpack is hidden for now: items are still found and kept, but
  // there is no screen for them until wearing them looks right.
  if (kShowBackpack) out[n++] = Row::Backpack;
  out[n++] = Row::Sitter;
  out[n++] = Row::Cemetery;
  out[n++] = Row::Farmhouse;
  if (dog::canRetire(state())) out[n++] = Row::Retire;
  return n;
}

int DogActivity::rowCount() const {
  switch (mode) {
    case Mode::Main: {
      Row rows[kMaxRows];
      return mainRows(rows);
    }
    case Mode::Adopt:
      return customCount > 0 ? 5 : 4;  // Adopt, [Another Pet], New Name, Cemetery, Farmhouse
    case Mode::Shelf:
      return dog::kAchievementCount;
    case Mode::Backpack:
      return dog::kSlotCount + dog::kBackpackSize;
    case Mode::ItemAction:
      return 2;  // Equip, Discard
    case Mode::PendingLoot:
      return dog::kBackpackSize + 1;  // swap with a slot, or Skip
    case Mode::Memorial:
      return memorialCount;
    case Mode::Notice:
      return 0;
  }
  return 0;
}

void DogActivity::enterMode(const Mode next) {
  if (next != mode) justCaredFor = false;
  mode = next;
  selected = 0;
  top = 0;
  retireArmed = false;
  if (mode == Mode::Memorial) {
    memorialCount = DOG_STORE.memorialCount(memorialKind);
    memorialPageTop = -1;
    loadMemorialPage();
  }
}

void DogActivity::startAdoption() {
  rolledBreed = dog::app::nextAdoptionBreed();
  adoptBreed = rolledBreed;
  adoptName = dog::rollName(adoptBreed, dog::app::random32());
  adoptChoice = -1;
  // A pet that is earned (the rock, the hedgehog) comes as it is; otherwise any
  // drop-in pets on the SD card can be picked instead.
  const bool earned = dog::isPetRock(rolledBreed) || dog::isHedgehog(rolledBreed);
  customCount = earned ? 0 : dog::custom::listPets(customPets, dog::custom::kMaxPets);
  enterMode(Mode::Adopt);
}

const dog::CustomPet* DogActivity::adoptCustom() const {
  return adoptChoice >= 0 && adoptChoice < customCount ? &customPets[adoptChoice] : nullptr;
}

DogActivity::AdoptRow DogActivity::adoptRow(int index) const {
  // The "Choose Another Pet" row only shows when there is another pet to choose.
  if (customCount == 0 && index >= 1) ++index;
  return index >= 0 && index <= static_cast<int>(AdoptRow::Farmhouse) ? static_cast<AdoptRow>(index)
                                                                       : AdoptRow::Farmhouse;
}

void DogActivity::chooseNextPet() {
  // The rolled pet, then each drop-in pet, then round again.
  adoptChoice = static_cast<int8_t>(adoptChoice + 1 >= customCount ? -1 : adoptChoice + 1);
  adoptBreed = adoptChoice >= 0 ? dog::Breed::Custom : rolledBreed;
  adoptName = dog::rollName(adoptBreed, dog::app::random32());
}

void DogActivity::showNotice(const char* text, const bool retired) {
  snprintf(notice, sizeof(notice), "%s", text);
  noticeRetired = retired;
  enterMode(Mode::Notice);
}

void DogActivity::refreshAfterTick() {
  const dog::TickOutcome out = dog::tick(state(), dog::app::now(), dog::app::utcOffsetSeconds());
  if (!out.died) return;
  DOG_STORE.appendMemorial(out.record);
  dog::app::commit();
  char text[sizeof(notice)];
  snprintf(text, sizeof(text), tr(STR_DOG_DIED_FORMAT), dog::memorialName(out.record, state()),
           static_cast<unsigned>(out.record.daysLived));
  showNotice(text);
}

void DogActivity::loadMemorialPage() {
  const int pageTop = (selected / kMemorialPage) * kMemorialPage;
  if (pageTop == memorialPageTop) return;
  memorialPageTop = pageTop;
  memorialPageCount = 0;
  for (int i = 0; i < kMemorialPage && pageTop + i < memorialCount; ++i) {
    if (!DOG_STORE.readMemorial(memorialKind, static_cast<uint16_t>(pageTop + i), memorialPage[i])) break;
    DOG_STORE.readCustomMemorial(memorialPage[i], memorialCustom[i]);
    ++memorialPageCount;
  }
}

bool DogActivity::sceneTarget(SceneTarget& out) const {
  // The adopt screen previews the candidate puppy; the main screen shows the dog.
  out.night = dog::app::isNight();
  out.room = mode != Mode::Adopt && state().hasDog && state().sitter;
  out.customId = nullptr;
  uint8_t customKey = 0x3F;  // the adopted pet; adopt previews use their list index
  if (mode == Mode::Adopt) {
    out.breed = adoptBreed;
    out.stage = dog::Stage::Puppy;
    out.pose = dog::Pose::Stand;
    if (const dog::CustomPet* pet = adoptCustom()) {
      out.customId = pet->id;
      customKey = static_cast<uint8_t>(adoptChoice);
    }
  } else if (state().hasDog) {
    out.breed = state().breed;
    if (out.breed == dog::Breed::Custom) out.customId = state().custom.id;
    out.stage = dog::stageOf(state());
    out.pose = dog::choosePose(state(), out.night, justCaredFor, dog::app::now());
  } else {
    return false;
  }
  out.key = static_cast<uint16_t>(static_cast<uint8_t>(out.breed) << 8 | static_cast<uint8_t>(out.stage) << 5 |
                                  static_cast<uint8_t>(out.pose) << 1 | (out.night ? 1 : 0));
  if (out.customId) {
    out.key = static_cast<uint16_t>(0x4000 | (customKey & 0x3F) << 8 | static_cast<uint8_t>(out.stage) << 5 |
                                    static_cast<uint8_t>(out.pose) << 1 | (out.night ? 1 : 0));
  }
  if (out.room) out.key = static_cast<uint16_t>(0x8000 | (out.night ? 1 : 0));
  return true;
}

bool DogActivity::sceneStale() const {
  SceneTarget t;
  return sceneTarget(t) && t.key != sceneKey;
}

void DogActivity::updateScene() {
  SceneTarget t;
  if (!sceneTarget(t) || t.key == sceneKey) return;
  sceneKey = t.key;
  if (t.room) {
    scene.loadRoom(t.night);
  } else if (t.customId) {
    scene.loadCustom(t.customId, t.stage, t.pose, t.night);
  } else {
    scene.load(t.breed, t.stage, t.pose, t.night);
  }
}

// ---- Input -------------------------------------------------------------------

void DogActivity::loop() {
  // The pose follows the clock too (night, hourly stand/sit), not just input.
  if (sceneStale()) {
    {
      RenderLock lock(*this);
      updateScene();
    }
    requestUpdate();
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    goBack();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activate();
    return;
  }
  const int count = rowCount();
  if (count <= 0) return;
  navigator.onNextPress([this, count] {
    selected = ButtonNavigator::nextIndex(selected, count);
    retireArmed = false;
    if (mode == Mode::Memorial) loadMemorialPage();
    requestUpdate();
  });
  navigator.onPreviousPress([this, count] {
    selected = ButtonNavigator::previousIndex(selected, count);
    retireArmed = false;
    if (mode == Mode::Memorial) loadMemorialPage();
    requestUpdate();
  });
}

void DogActivity::goBack() {
  switch (mode) {
    case Mode::Main:
    case Mode::Adopt:
      finish();
      return;
    case Mode::Shelf:
    case Mode::Backpack:
    case Mode::PendingLoot:
      enterMode(Mode::Main);
      break;
    case Mode::ItemAction:
      enterMode(Mode::Backpack);
      selected = dog::kSlotCount + actionIndex;
      break;
    case Mode::Memorial:
    case Mode::Notice:
      if (!state().hasDog) {
        startAdoption();
      } else {
        enterMode(Mode::Main);
      }
      break;
  }
  status = nullptr;
  {
    RenderLock lock(*this);
    updateScene();
  }
  requestUpdate();
}

void DogActivity::activate() {
  RenderLock lock(*this);
  switch (mode) {
    case Mode::Main:
      activateMain();
      break;
    case Mode::Adopt:
      activateAdopt();
      break;
    case Mode::Backpack:
      activateBackpack();
      break;
    case Mode::ItemAction:
      activateItemAction();
      break;
    case Mode::PendingLoot:
      activatePendingLoot();
      break;
    case Mode::Shelf:
    case Mode::Memorial:
      break;
    case Mode::Notice:
      lock.unlock();
      goBack();
      return;
  }
  updateScene();  // the action may have changed the pet on screen (adopting, choosing another)
  lock.unlock();
  requestUpdate();
}

void DogActivity::activateMain() {
  Row rows[kMaxRows];
  const int n = mainRows(rows);
  if (selected >= n) return;
  const uint32_t now = dog::app::now();
  refreshAfterTick();
  if (!state().hasDog) return;

  auto care = [&](const dog::CareAction action) {
    const dog::CareResult result = dog::perform(state(), action, now);
    status = careMessage(result);
    if (result == dog::CareResult::Cooldown) {
      const uint32_t since = now - state().lastPetTime;
      const uint32_t left = since < dog::kPetCooldownSeconds ? dog::kPetCooldownSeconds - since : 0;
      snprintf(statusBuf, sizeof(statusBuf), tr(STR_DOG_MSG_COOLDOWN_FORMAT), dog::petName(state()),
               static_cast<unsigned>((left + 59) / 60));
      status = statusBuf;
    }
    if (result == dog::CareResult::Ok) justCaredFor = true;
    dog::app::commit();
  };
  const Row row = rows[selected];
  if (row != Row::Retire) retireArmed = false;
  switch (row) {
    case Row::Feed:
      care(dog::CareAction::Feed);
      break;
    case Row::Treat:
      care(dog::CareAction::Treat);
      break;
    case Row::Play:
      care(dog::CareAction::Play);
      break;
    case Row::Pet:
      care(dog::CareAction::Pet);
      break;
    case Row::Shelf: {
      // Open on the newest item, then count everything as seen.
      const int fresh = firstUnseen(state());
      enterMode(Mode::Shelf);
      if (fresh >= 0) selected = fresh;
      dog::markShelfSeen(state());
      DOG_STORE.markDirty();
      status = nullptr;
      break;
    }
    case Row::Backpack:
      enterMode(Mode::Backpack);
      status = nullptr;
      break;
    case Row::Sitter:
      dog::setSitter(state(), !state().sitter, now, dog::app::utcOffsetSeconds());
      dog::app::commit();
      status = state().sitter ? tr(STR_DOG_SITTER_NOTE) : tr(STR_DOG_SITTER_WELCOME_BACK);
      break;
    case Row::Cemetery:
      memorialKind = dog::MemorialKind::Deceased;
      enterMode(Mode::Memorial);
      break;
    case Row::Farmhouse:
      memorialKind = dog::MemorialKind::Retired;
      enterMode(Mode::Memorial);
      break;
    case Row::Retire: {
      if (!retireArmed) {
        retireArmed = true;
        status = dog::isPetRock(state().breed) ? tr(STR_DOG_CONFIRM_RELEASE) : tr(STR_DOG_CONFIRM_RETIRE);
        break;
      }
      // The pet rock goes out to the garden instead of the farmhouse.
      const bool rock = dog::isPetRock(state().breed);
      const dog::MemorialRecord record = dog::retire(state(), now);
      DOG_STORE.appendMemorial(record);
      dog::app::commit();
      char text[sizeof(notice)];
      snprintf(text, sizeof(text), rock ? tr(STR_DOG_RELEASED_FORMAT) : tr(STR_DOG_RETIRED_FORMAT),
               dog::memorialName(record, state()));
      showNotice(text, true);
      break;
    }
  }
}

void DogActivity::activateAdopt() {
  switch (adoptRow(selected)) {
    case AdoptRow::Adopt:
      dog::adopt(state(), adoptBreed, adoptName, dog::app::now(), adoptCustom());
      dog::app::commit();
      enterMode(Mode::Main);
      // The chameleon passes as a dog until it comes home.
      status = adoptBreed == dog::Breed::Chameleon ? tr(STR_DOG_CHAMELEON_REVEAL) : tr(STR_DOG_MSG_WELCOME);
      if (adoptBreed == dog::Breed::Hedgehog) {
        snprintf(statusBuf, sizeof(statusBuf), tr(STR_DOG_HEDGEHOG_WELCOME_FORMAT), dog::dogName(adoptName));
        status = statusBuf;
      }
      break;
    case AdoptRow::Pet:
      chooseNextPet();
      break;
    case AdoptRow::Name:
      adoptName = dog::rerollName(adoptBreed, adoptName, dog::app::random32());
      break;
    case AdoptRow::Cemetery:
      memorialKind = dog::MemorialKind::Deceased;
      enterMode(Mode::Memorial);
      break;
    case AdoptRow::Farmhouse:
      memorialKind = dog::MemorialKind::Retired;
      enterMode(Mode::Memorial);
      break;
    default:
      break;
  }
}

void DogActivity::activateBackpack() {
  if (selected < dog::kSlotCount) {
    if (dog::unequip(state(), static_cast<dog::Slot>(selected))) {
      dog::app::commit();
      status = nullptr;
    } else if (dog::isRealItem(state().equipped[selected])) {
      status = tr(STR_DOG_MSG_BACKPACK_FULL_UNEQUIP);
    }
    return;
  }
  const uint8_t index = static_cast<uint8_t>(selected - dog::kSlotCount);
  if (!dog::isRealItem(state().backpack[index])) return;
  actionIndex = index;
  enterMode(Mode::ItemAction);
}

void DogActivity::activateItemAction() {
  if (selected == 0) {
    dog::equipFromBackpack(state(), actionIndex);
  } else {
    dog::discardItem(state(), actionIndex);
  }
  dog::app::commit();
  enterMode(Mode::Backpack);
}

void DogActivity::activatePendingLoot() {
  if (selected >= dog::kBackpackSize) {
    dog::skipPending(state());
  } else {
    dog::keepPendingByDiscarding(state(), static_cast<uint8_t>(selected));
  }
  dog::app::commit();
  enterMode(Mode::Main);
}

// ---- Rendering ---------------------------------------------------------------

const char* DogActivity::headerTitle() const {
  switch (mode) {
    case Mode::Shelf:
      return tr(STR_DOG_SHELF);
    case Mode::Backpack:
    case Mode::ItemAction:
      return tr(STR_DOG_BACKPACK);
    case Mode::PendingLoot:
      return tr(STR_DOG_NEW_ITEM);
    case Mode::Memorial:
      return memorialKind == dog::MemorialKind::Retired ? tr(STR_DOG_FARMHOUSE) : tr(STR_DOG_CEMETERY);
    case Mode::Adopt:
      return tr(STR_DOG_ADOPT_TITLE);
    case Mode::Main:
    case Mode::Notice:
      break;
  }
  return state().hasDog ? dog::petName(state()) : tr(STR_DOG_COMPANION);
}

void DogActivity::rowLabel(const int index, char* buf, const size_t size) const {
  const dog::DogState& s = state();
  buf[0] = '\0';
  switch (mode) {
    case Mode::Main: {
      Row rows[kMaxRows];
      const int n = mainRows(rows);
      if (index >= n) return;
      switch (rows[index]) {
        case Row::Feed:
          snprintf(buf, size, tr(STR_DOG_FEED_FORMAT), static_cast<unsigned>(dog::kFeedCost));
          return;
        case Row::Treat:
          snprintf(buf, size, tr(STR_DOG_TREAT_FORMAT), static_cast<unsigned>(dog::kTreatCost));
          return;
        case Row::Play:
          snprintf(buf, size, tr(STR_DOG_PLAY_FORMAT), static_cast<unsigned>(dog::kPlayCost));
          return;
        case Row::Pet:
          snprintf(buf, size, "%s", tr(STR_DOG_PET));
          return;
        case Row::Shelf:
          snprintf(buf, size, dog::unseenAchievements(s) ? tr(STR_DOG_SHELF_ROW_NEW_FORMAT) : tr(STR_DOG_SHELF_ROW_FORMAT),
                   static_cast<unsigned>(dog::earnedCount(s)), static_cast<unsigned>(dog::kAchievementCount));
          return;
        case Row::Backpack:
          snprintf(buf, size, "%s", tr(STR_DOG_BACKPACK));
          return;
        case Row::Sitter:
          snprintf(buf, size, "%s", s.sitter ? tr(STR_DOG_SITTER_ON) : tr(STR_DOG_SITTER_OFF));
          return;
        case Row::Cemetery:
          snprintf(buf, size, "%s", tr(STR_DOG_CEMETERY));
          return;
        case Row::Farmhouse:
          snprintf(buf, size, "%s", tr(STR_DOG_FARMHOUSE));
          return;
        case Row::Retire:
          snprintf(buf, size, "%s", dog::isPetRock(state().breed) ? tr(STR_DOG_RELEASE) : tr(STR_DOG_RETIRE));
          return;
      }
      return;
    }
    case Mode::Adopt: {
      static const StrId kAdoptRows[] = {StrId::STR_DOG_ADOPT, StrId::STR_DOG_CHOOSE_PET, StrId::STR_DOG_REROLL_NAME,
                                         StrId::STR_DOG_CEMETERY, StrId::STR_DOG_FARMHOUSE};
      if (index < rowCount()) {
        snprintf(buf, size, "%s", I18n::getInstance().get(kAdoptRows[static_cast<int>(adoptRow(index))]));
      }
      return;
    }
    case Mode::Shelf:
      return;
    case Mode::Backpack:
      if (index < dog::kSlotCount) {
        static const StrId kSlots[] = {StrId::STR_DOG_SLOT_TOY, StrId::STR_DOG_SLOT_WEARABLE,
                                       StrId::STR_DOG_SLOT_COMFORT};
        snprintf(buf, size, "%s: %s", I18n::getInstance().get(kSlots[index]), itemName(s.equipped[index]));
      } else {
        snprintf(buf, size, "%d. %s", index - dog::kSlotCount + 1, itemName(s.backpack[index - dog::kSlotCount]));
      }
      return;
    case Mode::ItemAction:
      if (index == 0) {
        snprintf(buf, size, "%s %s", tr(STR_DOG_EQUIP), itemName(s.backpack[actionIndex]));
      } else {
        snprintf(buf, size, tr(STR_DOG_DISCARD_FORMAT), static_cast<unsigned>(dog::kDiscardRefund));
      }
      return;
    case Mode::PendingLoot:
      if (index < dog::kBackpackSize) {
        snprintf(buf, size, tr(STR_DOG_SWAP_FORMAT), itemName(s.backpack[index]));
      } else {
        snprintf(buf, size, "%s", tr(STR_DOG_SKIP));
      }
      return;
    case Mode::Memorial: {
      const int slot = index - memorialPageTop;
      if (memorialPageTop < 0 || slot < 0 || slot >= memorialPageCount) return;
      const dog::MemorialRecord& r = memorialPage[slot];
      const dog::CustomPet& pet = memorialCustom[slot];
      char kind[48];
      describe(r.breed, r.finalStage, kind, sizeof(kind), &pet);
      snprintf(buf, size, tr(STR_DOG_MEMORIAL_FORMAT), pet.name[0] ? pet.name : dog::dogName(r.nameIndex), kind,
               static_cast<unsigned>(r.daysLived), static_cast<unsigned long>(r.totalPages));
      return;
    }
    case Mode::Notice:
      return;
  }
}

void DogActivity::drawRows(const int x, int y, const int width, const int bottom) const {
  const int count = rowCount();
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const int rowHeight = lineHeight + 12;
  const bool memorial = mode == Mode::Memorial;
  const int iconSpace = memorial ? 2 * dog::render::breedIcon(dog::Breed::Husky).width + 8 : 0;  // icon at 2x
  const int visible = std::max(1, (bottom - y) / rowHeight);
  const int first = std::clamp(selected - visible + 1, 0, std::max(0, count - visible));
  char label[160];
  for (int i = first; i < count && i < first + visible; ++i) {
    const bool isSelected = i == selected;
    if (isSelected) renderer.fillRect(x, y, width, rowHeight, true);
    if (memorial) {
      const int slot = i - memorialPageTop;
      if (memorialPageTop >= 0 && slot >= 0 && slot < memorialPageCount) {
        const auto& icon = dog::render::breedIcon(memorialPage[slot].breed);
        if (!isSelected) dog::render::drawSprite(renderer, icon, x + 6, y + (rowHeight - icon.height * 2) / 2, 2);
      }
    }
    rowLabel(i, label, sizeof(label));
    renderer.drawText(UI_10_FONT_ID, x + 10 + iconSpace, y + (rowHeight - lineHeight) / 2, label, !isSelected);
    y += rowHeight;
  }
}

int DogActivity::drawSceneArt(const dog::DogState& s, const int y) const {
  const int width = renderer.getScreenWidth();
  if (scene.loaded()) {
    scene.draw(renderer, (width - dog::pack::kWidth) / 2, y);
    return y + dog::pack::kHeight;
  }
  // No SD art pack: the built-in sprites. The small room is too busy behind a pet, so it only
  // shows while the pet is away with the sitter.
  const int sceneW = dog::render::sceneWidth(kSceneScale);
  const int sceneH = dog::render::sceneHeight(kSceneScale);
  const dog::render::Room room = !s.sitter          ? dog::render::Room::None
                                 : dog::app::isNight() ? dog::render::Room::Night
                                                       : dog::render::Room::Day;
  dog::render::drawScene(renderer, s, (width - sceneW) / 2, y, kSceneScale, room);
  return y + sceneH;
}

int DogActivity::drawDogPanel(int y) const {
  const dog::DogState& s = state();
  y = drawSceneArt(s, y) + 8;

  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  char line[160];
  char kind[48];
  describe(s.breed, dog::stageOf(s), kind, sizeof(kind), &s.custom);
  snprintf(line, sizeof(line), "%s  -  %s", kind, s.sitter ? tr(STR_DOG_WITH_SITTER) : moodName(dog::moodOf(s)));
  renderer.drawCenteredText(UI_10_FONT_ID, y, line);
  y += lineHeight + 4;
  // A full wallet says so: otherwise the count just stops going up while reading.
  snprintf(line, sizeof(line), s.biscuits >= dog::kWalletCap ? tr(STR_DOG_STATS_FULL_FORMAT) : tr(STR_DOG_STATS_FORMAT),
           static_cast<unsigned>(dog::hungerPoints(s)),
           static_cast<unsigned>(dog::happinessPoints(s)), static_cast<unsigned>(s.biscuits));
  renderer.drawCenteredText(UI_10_FONT_ID, y, line);
  y += lineHeight + 4;

  const uint32_t left = dog::secondsUntilDeath(s);
  if (status) {
    renderer.drawCenteredText(UI_10_FONT_ID, y, status, true, EpdFontFamily::BOLD);
  } else if (left > 0 && !s.sitter) {
    snprintf(line, sizeof(line), tr(STR_DOG_STARVING_FORMAT), static_cast<unsigned>((left + 3599) / 3600));
    renderer.drawCenteredText(UI_10_FONT_ID, y, line, true, EpdFontFamily::BOLD);
  } else {
    snprintf(line, sizeof(line), tr(STR_DOG_PAGES_FORMAT), static_cast<unsigned long>(s.totalPages));
    renderer.drawCenteredText(UI_10_FONT_ID, y, line);
  }
  return y + lineHeight + 12;
}

int DogActivity::drawAdoptPanel(int y) const {
  // Show the candidate puppy on its own, without inventory. Static: a whole
  // DogState (about 1.9 KB) is too big for the render task's stack.
  static dog::DogState preview;
  preview = dog::DogState{};
  dog::adopt(preview, adoptBreed, adoptName, 1, adoptCustom());
  y = drawSceneArt(preview, y) + 8;
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  renderer.drawCenteredText(UI_12_FONT_ID, y, dog::petName(preview), true, EpdFontFamily::BOLD);
  y += renderer.getLineHeight(UI_12_FONT_ID) + 4;
  char line[96];
  if (adoptBreed == dog::Breed::Chameleon) {
    snprintf(line, sizeof(line), "%s", tr(STR_DOG_ADOPT_CHAMELEON_KIND));
  } else {
    describe(adoptBreed, dog::Stage::Puppy, line, sizeof(line), adoptCustom());
  }
  renderer.drawCenteredText(UI_10_FONT_ID, y, line);
  y += lineHeight + 4;
  const char* prompt = tr(STR_DOG_ADOPT_PROMPT);
  if (adoptBreed == dog::Breed::PetRock) prompt = tr(STR_DOG_ADOPT_ROCK);
  if (adoptBreed == dog::Breed::Hedgehog) prompt = tr(STR_DOG_ADOPT_HEDGEHOG);
  if (adoptBreed == dog::Breed::Chameleon) prompt = tr(STR_DOG_ADOPT_CHAMELEON);
  renderer.drawCenteredText(UI_10_FONT_ID, y, prompt);
  return y + lineHeight + 12;
}

void DogActivity::drawShelf(const int x, int y, const int width) const {
  const dog::DogState& s = state();
  const int cellW = width / kShelfColumns;
  const int art = dog::trophies::kSize * kTrophyScale;
  const int cellH = art + 16;
  constexpr int kPlank = 6;
  constexpr int kSide = 6;
  const int shelfW = cellW * kShelfColumns;
  const int shelfX = x + (width - shelfW) / 2;
  const int shelfH = kShelfRows * (cellH + kPlank) + kPlank;

  // The case: top, sides, and a plank under every row.
  renderer.fillRect(shelfX - kSide, y, shelfW + 2 * kSide, kPlank, true);
  renderer.fillRect(shelfX - kSide, y, kSide, shelfH, true);
  renderer.fillRect(shelfX + shelfW, y, kSide, shelfH, true);
  for (int row = 0; row < kShelfRows; ++row) {
    const int rowY = y + kPlank + row * (cellH + kPlank);
    renderer.fillRect(shelfX - kSide, rowY + cellH, shelfW + 2 * kSide, kPlank, true);
    for (int col = 0; col < kShelfColumns; ++col) {
      const int i = row * kShelfColumns + col;
      if (i >= dog::kAchievementCount) break;
      const auto a = static_cast<dog::Achievement>(i);
      const int cellX = shelfX + col * cellW;
      const int artX = cellX + (cellW - art) / 2;
      const int artY = rowY + cellH - art - 2;  // standing on the plank
      const dog::sprites::Sprite& sprite = *dog::trophies::kTable[i];
      if (dog::hasEarned(s, a)) {
        dog::render::drawSprite(renderer, sprite, artX, artY, kTrophyScale);
      } else if (dog::everEarned(s, a)) {
        dog::render::drawSpriteShadow(renderer, sprite, artX, artY, kTrophyScale);
      } else {
        // Never earned by anyone: just a question mark in the spot.
        renderer.drawText(UI_12_FONT_ID, cellX + (cellW - renderer.getTextWidth(UI_12_FONT_ID, "?")) / 2,
                          rowY + (cellH - renderer.getLineHeight(UI_12_FONT_ID)) / 2, "?");
      }
      if (i == selected) {
        renderer.drawRect(cellX + 3, rowY + 2, cellW - 6, cellH - 4, true);
        renderer.drawRect(cellX + 4, rowY + 3, cellW - 8, cellH - 6, true);
      }
    }
  }
  y += shelfH + 16;

  // Details of the selected spot.
  const auto index = static_cast<uint8_t>(selected);
  const auto a = static_cast<dog::Achievement>(index);
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const bool earned = dog::hasEarned(s, a);
  const bool shadow = !earned && dog::everEarned(s, a);
  renderer.drawCenteredText(UI_12_FONT_ID, y, earned || shadow ? trophyName(index) : "?", true,
                            EpdFontFamily::BOLD);
  y += renderer.getLineHeight(UI_12_FONT_ID) + 4;
  renderer.drawCenteredText(UI_10_FONT_ID, y, trophyGoal(index));
  y += lineHeight + 4;
  char line[96];
  if (earned && s.hasDog) {
    snprintf(line, sizeof(line), tr(STR_DOG_SHELF_EARNED_FORMAT), dog::petName(s));
  } else if (shadow) {
    snprintf(line, sizeof(line), "%s", tr(STR_DOG_SHELF_SHADOW));
  } else {
    snprintf(line, sizeof(line), "%s", tr(STR_DOG_SHELF_LOCKED));
  }
  renderer.drawCenteredText(UI_10_FONT_ID, y, line);
}

void DogActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect header = UITheme::getHeaderRect(renderer, metrics.headerHeight);
  GUI.drawHeader(renderer, header, headerTitle());

  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int x = safe.x + metrics.contentSidePadding;
  const int width = safe.width - 2 * metrics.contentSidePadding;
  const int bottom = safe.y + safe.height - metrics.verticalSpacing;
  int y = header.y + header.height + metrics.verticalSpacing;
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);

  switch (mode) {
    case Mode::Main:
      y = drawDogPanel(y);
      break;
    case Mode::Adopt:
      y = drawAdoptPanel(y);
      break;
    case Mode::Shelf:
      drawShelf(x, y, width);
      break;
    case Mode::Backpack:
      if (status) {
        renderer.drawText(UI_10_FONT_ID, x, y, status, true, EpdFontFamily::BOLD);
        y += lineHeight + 8;
      }
      break;
    case Mode::PendingLoot: {
      char line[128];
      snprintf(line, sizeof(line), tr(STR_DOG_LOOT_FORMAT), itemName(state().pendingItem));
      renderer.drawText(UI_10_FONT_ID, x, y, line, true, EpdFontFamily::BOLD);
      y += lineHeight + 4;
      renderer.drawText(UI_10_FONT_ID, x, y, tr(STR_DOG_BACKPACK_FULL));
      y += lineHeight + 8;
      break;
    }
    case Mode::Memorial:
      if (memorialCount == 0) renderer.drawText(UI_10_FONT_ID, x, y, tr(STR_DOG_NONE_YET));
      break;
    case Mode::ItemAction:
      break;
    case Mode::Notice: {
      // The headstone or farmhouse portrait, then the message.
      const auto& art = noticeRetired ? dog::sprites::kIconPortrait : dog::sprites::kIconHeadstone;
      dog::render::drawSprite(renderer, art, (renderer.getScreenWidth() - art.width * 3) / 2, y, 3);
      y += art.height * 3 + 16;
      const auto lines = renderer.wrappedText(UI_10_FONT_ID, notice, width, 6);
      for (const auto& l : lines) {
        renderer.drawCenteredText(UI_10_FONT_ID, y, l.c_str());
        y += lineHeight;
      }
      break;
    }
  }
  if (mode != Mode::Notice && mode != Mode::Shelf) drawRows(x, y, width, bottom);

  const char* confirm = mode == Mode::Notice ? tr(STR_DOG_CONTINUE) : tr(STR_SELECT);
  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), confirm, tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
