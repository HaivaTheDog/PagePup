#pragma once

#include <cstddef>
#include <cstdint>

#include "DogState.h"

class GfxRenderer;

// Drop-in pets: anyone can add a pet without a firmware change by copying a
// folder to the SD card (docs/make-a-pet.md; the website's Pet Maker builds one):
//
//   /dog/pets/<id>/pet.txt                              species=Cat, young=Kitten, name=Mochi
//   /dog/pets/<id>/<stage>_<pose>_<day|night>.bmp       480x288 1-bit scenes, like /dog/
//   /dog/pets/<id>/card_<stage>.bmp                     64x64 1-bit Home card art
//
// Every art file is optional except one scene: missing poses, stages and the
// night scene fall back to ones that exist (see pack::SceneBuffer::loadCustom).
namespace dog::custom {

constexpr const char* kRoot = "/dog/pets";
// Pets the adopt screen offers; more folders than this are ignored.
constexpr uint8_t kMaxPets = 16;
constexpr int kCardSize = 64;

// Reads pet.txt in /dog/pets/<id>/. A folder without pet.txt is not a pet.
bool readPet(const char* id, CustomPet& out);
// Fills `out` with the installed pets in folder-name order. Main loop only.
uint8_t listPets(CustomPet* out, uint8_t max);

// Parses pet.txt text (key=value lines; # starts a comment). Missing keys stay
// empty, except species, which falls back to the folder id. Exposed for tests.
void parsePetText(const char* text, size_t length, const char* id, CustomPet& out);

// Home card art for the current custom pet, loaded on the main loop (from
// app::tickNow) into a 512-byte static buffer so render never reads the SD card.
void prepareCard(const DogState& s);
// Draws the card art's ink at (x, y), scaled. Returns false when there is none
// for this pet and stage, so the caller can draw something else.
bool drawCard(const GfxRenderer& renderer, const DogState& s, int x, int y, int scale);

}  // namespace dog::custom
