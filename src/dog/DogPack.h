#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "DogTypes.h"

class GfxRenderer;

// Scene art from the SD card. scripts/dog_art/compose_scenes.py writes one
// finished 1-bit scene (room + pet pose) per file:
//   /dog/<pet>_<stage>_<pose>_<day|night>.bmp   (kWidth x kHeight)
// The scene is loaded on the main loop into one reusable buffer and drawn from
// RAM during render, so render never touches the SD card.
namespace dog::pack {

constexpr int kWidth = 480;
constexpr int kHeight = 288;

class SceneBuffer {
 public:
  // Allocates the pixel buffer (kWidth * kHeight / 8 bytes). Call in onEnter().
  bool allocate();
  // Frees it. Call in onExit().
  void release();

  // Loads the best available file for this pet: the pose asked for, then the
  // standing pose. Returns false (and leaves nothing loaded) when the pack is
  // missing, so the caller can fall back to the built-in sprites. Re-loading
  // the same file is a no-op.
  bool load(Breed breed, Stage stage, Pose pose, bool night);
  // The same for a drop-in pet in /dog/pets/<id>/, with wider fallbacks (any
  // stage, the day scene at night) so a pet can be a single image.
  bool loadCustom(const char* id, Stage stage, Pose pose, bool night);
  // Loads the empty room (/dog/room_<day|night>.bmp), shown while the pet
  // sitter has the pet.
  bool loadRoom(bool night);
  bool loaded() const { return loaded_; }
  // Draws the loaded scene with its top-left at (x, y).
  void draw(const GfxRenderer& renderer, int x, int y) const;

 private:
  bool loadFile(const char* path);
  bool loadPath(const char* path);

  std::unique_ptr<uint8_t[]> pixels_;  // 1 bit per pixel, MSB first, 1 = black
  bool loaded_ = false;
  char path_[64] = {};
};

// Reads an uncompressed 1-bit BMP of exactly width x height (width a multiple
// of 8) into dst: width / 8 bytes per row, MSB first, 1 = ink. Either palette
// order works. Returns false, leaving dst partly written, on any mismatch.
bool readMonoBmp(const char* path, int width, int height, uint8_t* dst);

}  // namespace dog::pack
