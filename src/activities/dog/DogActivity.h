#pragma once

#include <cstdint>

#include "activities/Activity.h"
#include "dog/DogEngine.h"
#include "util/ButtonNavigator.h"

// The dog companion screen: care actions, adoption, backpack, loot choices,
// the Cemetery and the Good Dogs hall. One activity with internal modes keeps
// the RAM cost to a single small object; everything it shows lives in
// DogStore's static state or is read from SD one record at a time.
class DogActivity final : public Activity {
 public:
  DogActivity(GfxRenderer& renderer, MappedInputManager& mappedInput) : Activity("Dog", renderer, mappedInput) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Mode : uint8_t { Main, Adopt, Backpack, ItemAction, PendingLoot, Memorial, Notice };

  // Main-mode rows, rebuilt from state each time (Retire only for Seniors).
  enum class Row : uint8_t { Feed, Treat, Play, Pet, Backpack, Sitter, Cemetery, GoodDogs, Retire };
  static constexpr int kMaxRows = 10;

  Mode mode = Mode::Main;
  int selected = 0;
  int top = 0;  // first visible row in long lists
  // Message shown under the stats (result of the last action), or nullptr.
  const char* status = nullptr;
  char notice[160] = {};
  bool noticeRetired = false;  // cottage portrait instead of a headstone
  char statusBuf[96] = {};
  bool retireArmed = false;
  // Adoption candidate.
  dog::Breed adoptBreed = dog::Breed::Husky;
  uint8_t adoptName = 0;
  // Backpack item being acted on.
  uint8_t actionIndex = 0;
  dog::MemorialKind memorialKind = dog::MemorialKind::Deceased;
  uint16_t memorialCount = 0;
  // One page of memorial records, loaded on the main loop (never during render).
  static constexpr int kMemorialPage = 8;
  dog::MemorialRecord memorialPage[kMemorialPage] = {};
  int memorialPageTop = -1;
  int memorialPageCount = 0;
  ButtonNavigator navigator;

  int mainRows(Row* out) const;
  int rowCount() const;
  void enterMode(Mode next);
  void startAdoption();
  void showNotice(const char* text, bool retired = false);
  void refreshAfterTick();
  void loadMemorialPage();

  void activate();
  void activateMain();
  void activateAdopt();
  void activateBackpack();
  void activateItemAction();
  void activatePendingLoot();
  void goBack();

  // Rendering helpers.
  // Text of list row `index` in the current mode.
  void rowLabel(int index, char* buf, size_t size) const;
  void drawRows(int x, int y, int width, int bottom) const;
  int drawDogPanel(int y) const;
  int drawAdoptPanel(int y) const;
  const char* headerTitle() const;
};
