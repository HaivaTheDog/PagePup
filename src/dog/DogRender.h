#pragma once

#include "DogSprites.h"
#include "DogState.h"

class GfxRenderer;

// Drawing helpers for the dog companion. All art is native-size 1-bit and is
// scaled by an integer factor (2 on the X3) with one fillRect per pixel.
namespace dog::render {

constexpr int kDefaultScale = 2;

// Draws only the sprite's opaque pixels; transparent pixels keep the screen.
void drawSprite(const GfxRenderer& renderer, const sprites::Sprite& sprite, int x, int y, int scale = kDefaultScale);

// A faded copy for the shelf's "a past pet earned this" spots: the sprite's
// black pixels in a checkerboard, nothing else. 1-bit has no grey, so the
// dither reads as one.
void drawSpriteShadow(const GfxRenderer& renderer, const sprites::Sprite& sprite, int x, int y,
                      int scale = kDefaultScale);

// Optional room behind the scene. The Home card leaves it out so the small
// dog stays readable.
enum class Room : uint8_t { None, Day, Night };

// The full dog scene (room, comfort layer, dog, wearable, toy, mood badge) with
// its top-left at (x, y). While the pet sitter has the dog, only the room and the
// sitter badge are drawn, unless showAway is false (the Home card keeps the pet in
// view and says "At the sitter" in text). Size: sceneWidth(scale) x sceneHeight(scale).
void drawScene(const GfxRenderer& renderer, const DogState& state, int x, int y, int scale = kDefaultScale,
               Room room = Room::None, bool showAway = true);
constexpr int sceneWidth(const int scale = kDefaultScale) { return sprites::kSceneWidth * scale; }
constexpr int sceneHeight(const int scale = kDefaultScale) { return sprites::kSceneHeight * scale; }

// Item art for menus (Backpack, loot popup); nullptr for Item::None.
const sprites::Sprite* itemSprite(Item item);
const sprites::Sprite& breedIcon(Breed breed);
const sprites::Sprite* moodBadge(Mood mood);

}  // namespace dog::render
