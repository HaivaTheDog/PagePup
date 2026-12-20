#pragma once

#include <cstdint>

#include "activities/Activity.h"
#include "dog/DogCustomPets.h"
#include "dog/DogEngine.h"
#include "dog/DogPack.h"
#include "util/ButtonNavigator.h"

// The dog companion screen: care actions, adoption, the achievement shelf,
// backpack and loot choices (hidden for now), the Cemetery and the Farmhouse.
// One activity with internal modes keeps the RAM cost to a single small
// object; everything it shows lives in DogStore's static state or is read
// from SD one record at a time.
class DogActivity final : public Activity {
 public:
  DogActivity(GfxRenderer& renderer, MappedInputManager& mappedInput) : Activity("Dog", renderer, mappedInput) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Mode : uint8_t { Main, Adopt, Shelf, Backpack, ItemAction, PendingLoot, Memorial, Notice };

  // Main-mode rows, rebuilt from state each time (Retire only for Seniors).
  enum class Row : uint8_t { Feed, Treat, Play, Pet, Shelf, Backpack, Sitter, Cemetery, Farmhouse, Retire };
  static constexpr int kMaxRows = 10;

  Mode mode = Mode::Main;
  int selected = 0;
  int top = 0;  // first visible row in long lists
  // Message shown under the stats (result of the last action), or nullptr.
  const char* status = nullptr;
  char notice[160] = {};
  bool noticeRetired = false;  // farmhouse portrait instead of a headstone
  char statusBuf[96] = {};
  bool retireArmed = false;
  // Adoption candidate.
  dog::Breed adoptBreed = dog::Breed::Husky;
  uint8_t adoptName = 0;
  // What the shelter offered before any other pet was chosen.
  dog::Breed rolledBreed = dog::Breed::Husky;
  // Drop-in pets from the SD card (read when the adopt screen opens), and which
  // one is chosen: -1 = the rolled pet.
  dog::CustomPet customPets[dog::custom::kMaxPets] = {};
  uint8_t customCount = 0;
  int8_t adoptChoice = -1;
  // Backpack item being acted on.
  uint8_t actionIndex = 0;
  dog::MemorialKind memorialKind = dog::MemorialKind::Deceased;
  uint16_t memorialCount = 0;
  // One page of memorial records, loaded on the main loop (never during render).
  static constexpr int kMemorialPage = 8;
  dog::MemorialRecord memorialPage[kMemorialPage] = {};
  dog::CustomPet memorialCustom[kMemorialPage] = {};  // a custom pet's words, else empty
  int memorialPageTop = -1;
  int memorialPageCount = 0;
  ButtonNavigator navigator;
  // Scene art from the SD pack, loaded on the main loop and drawn from RAM.
  dog::pack::SceneBuffer scene;
  // What the loaded scene shows; reloads happen only when this changes.
  uint16_t sceneKey = 0xFFFF;
  // Set by a successful care action so the dog shows its happy pose.
  bool justCaredFor = false;

  int mainRows(Row* out) const;
  int rowCount() const;
  void enterMode(Mode next);
  void startAdoption();
  enum class AdoptRow : uint8_t { Adopt, Pet, Name, Cemetery, Farmhouse };
  AdoptRow adoptRow(int index) const;
  const dog::CustomPet* adoptCustom() const;
  void chooseNextPet();
  void showNotice(const char* text, bool retired = false);
  void refreshAfterTick();
  void loadMemorialPage();
  struct SceneTarget {
    dog::Breed breed;
    const char* customId;  // a drop-in pet's folder, else nullptr
    dog::Stage stage;
    dog::Pose pose;
    bool room;  // the empty room (pet sitter) instead of a pet
    bool night;
    uint16_t key;
  };
  // The scene the screen should show now; false when there is none.
  bool sceneTarget(SceneTarget& out) const;
  bool sceneStale() const;
  // Loads the wanted scene if it changed. Callers hold the render lock (or run
  // before the first render), since render draws from the same buffer.
  void updateScene();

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
  // The scene (SD pack art, else built-in sprites); returns the y below it.
  int drawSceneArt(const dog::DogState& s, int y) const;
  int drawDogPanel(int y) const;
  int drawAdoptPanel(int y) const;
  // The bookshelf: one spot per achievement, then the selected one's details.
  void drawShelf(int x, int y, int width) const;
  const char* headerTitle() const;
};
