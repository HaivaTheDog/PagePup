#include "DogRender.h"

#include <GfxRenderer.h>

#include "DogCustomPets.h"
#include "DogEngine.h"

namespace dog::render {

namespace {

// Scene layout in native pixels (scene is 96x64).
constexpr int kDogX = 20;
constexpr int kToyX = 86;
constexpr int kToyY = 40;
constexpr int kBadgeX = 2;
constexpr int kBadgeY = 2;

constexpr uint8_t kWearableFirst = static_cast<uint8_t>(Item::PlaidBandana);
constexpr uint8_t kComfortFirst = static_cast<uint8_t>(Item::PlushBed);

const sprites::Sprite* wearableSprite(const Item item, const Stage stage) {
  const uint8_t index = static_cast<uint8_t>(item) - kWearableFirst;
  const uint8_t size = stage == Stage::Puppy ? 0 : 1;
  return sprites::kWearableTable[index * sprites::kWearableSizes + size];
}

}  // namespace

void drawSprite(const GfxRenderer& renderer, const sprites::Sprite& sprite, const int x, const int y, const int scale) {
  const int stride = (sprite.width + 7) / 8;
  for (int row = 0; row < sprite.height; ++row) {
    const uint8_t* maskRow = sprite.mask + row * stride;
    const uint8_t* inkRow = sprite.ink + row * stride;
    for (int col = 0; col < sprite.width; ++col) {
      const uint8_t bit = static_cast<uint8_t>(0x80 >> (col & 7));
      if (!(maskRow[col >> 3] & bit)) continue;
      renderer.fillRect(x + col * scale, y + row * scale, scale, scale, (inkRow[col >> 3] & bit) != 0);
    }
  }
}

void drawSpriteShadow(const GfxRenderer& renderer, const sprites::Sprite& sprite, const int x, const int y,
                      const int scale) {
  const int stride = (sprite.width + 7) / 8;
  for (int row = 0; row < sprite.height; ++row) {
    const uint8_t* maskRow = sprite.mask + row * stride;
    const uint8_t* inkRow = sprite.ink + row * stride;
    for (int col = 0; col < sprite.width; ++col) {
      const uint8_t bit = static_cast<uint8_t>(0x80 >> (col & 7));
      if (!(maskRow[col >> 3] & bit) || !(inkRow[col >> 3] & bit)) continue;
      for (int dy = 0; dy < scale; ++dy) {
        for (int dx = 0; dx < scale; ++dx) {
          const int px = x + col * scale + dx;
          const int py = y + row * scale + dy;
          if (((px + py) & 1) == 0) renderer.drawPixel(px, py, true);
        }
      }
    }
  }
}

const sprites::Sprite* itemSprite(const Item item) {
  if (!isRealItem(item)) return nullptr;
  switch (slotOf(item)) {
    case Slot::Toy:
      return sprites::kToyTable[itemIndex(item)];
    case Slot::Wearable:
      return wearableSprite(item, Stage::Adult);
    case Slot::Comfort:
      return sprites::kComfortTable[static_cast<uint8_t>(item) - kComfortFirst];
  }
  return nullptr;
}

const sprites::Sprite& breedIcon(const Breed breed) {
  const uint8_t index = static_cast<uint8_t>(breed);
  return *sprites::kBreedIconTable[index < sprites::kDogBreeds ? index : 0];
}

const sprites::Sprite* moodBadge(const Mood mood) {
  switch (mood) {
    case Mood::Happy:
      return &sprites::kIconMoodHappy;
    case Mood::Hungry:
      return &sprites::kIconMoodHungry;
    case Mood::Sad:
      return &sprites::kIconMoodSad;
    case Mood::Okay:
    case Mood::Deceased:
      return nullptr;
  }
  return nullptr;
}

void drawScene(const GfxRenderer& renderer, const DogState& state, const int x, const int y, const int scale,
               const Room room, const bool showAway) {
  if (!state.hasDog) return;

  // 0. The room, when asked for.
  if (room != Room::None) drawSprite(renderer, *sprites::kRoomTable[room == Room::Night ? 1 : 0], x, y, scale);
  // The dog is away with the sitter: the empty room, or the sitter badge when there is no room.
  if (state.sitter && showAway) {
    if (room == Room::None) drawSprite(renderer, sprites::kIconSitter, x + kBadgeX * scale, y + kBadgeY * scale, scale);
    return;
  }
  const Stage stage = stageOf(state);
  const uint8_t breed = static_cast<uint8_t>(state.breed) % sprites::kDogBreeds;
  const uint8_t dogIndex = breed * sprites::kDogStages + static_cast<uint8_t>(stage);

  // 1. Comfort layer behind everything.
  const Item comfort = state.equipped[static_cast<uint8_t>(Slot::Comfort)];
  if (isRealItem(comfort)) drawSprite(renderer, *itemSprite(comfort), x, y, scale);

  // 2. Dog. A drop-in pet draws its own card art (a husky until that has loaded),
  // and has no anchor points, so it wears nothing.
  const int dogX = x + kDogX * scale;
  const bool custom = state.breed == Breed::Custom;
  if (!custom || !custom::drawCard(renderer, state, dogX, y, scale)) {
    drawSprite(renderer, *sprites::kDogTable[dogIndex], dogX, y, scale);
  }

  // 3. Wearable, placed by the dog's anchor points.
  const Item wear = state.equipped[static_cast<uint8_t>(Slot::Wearable)];
  if (isRealItem(wear) && !custom) {
    const sprites::Sprite& sprite = *wearableSprite(wear, stage);
    const sprites::DogAnchors& a = sprites::kDogAnchorTable[dogIndex];
    int ax = a.neckX;
    int ay = a.neckY;
    int wx = ax - sprite.width / 2;
    int wy = ay;  // bandana hangs from the neck
    if (wear == Item::BowTie) {
      wy = ay - sprite.height / 2;
    } else if (wear == Item::LittleCrown || wear == Item::KnittedBeanie) {
      ax = a.headX;
      ay = a.headY;
      wx = ax - sprite.width / 2;
      wy = ay - sprite.height + 2;  // sits slightly into the head
    }
    if (wy < 0) wy = 0;  // never draw outside the scene box
    drawSprite(renderer, sprite, dogX + wx * scale, y + wy * scale, scale);
  }

  // 4. Toy on the ground in front of the dog.
  const Item toy = state.equipped[static_cast<uint8_t>(Slot::Toy)];
  if (isRealItem(toy)) drawSprite(renderer, *itemSprite(toy), x + kToyX * scale, y + kToyY * scale, scale);

  // 5. Mood badge. (A pet with the sitter only gets here when showAway is false: no sitter sign.)
  const sprites::Sprite* badge = moodBadge(moodOf(state));
  if (badge) drawSprite(renderer, *badge, x + kBadgeX * scale, y + kBadgeY * scale, scale);
}

}  // namespace dog::render
