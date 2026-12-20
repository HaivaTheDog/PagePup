#include "DogPack.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <cstring>

#include "DogCustomPets.h"

namespace dog::pack {
namespace {

constexpr const char* TAG = "DOGPACK";
constexpr size_t kRowBytes = kWidth / 8;  // 60: already a multiple of 4, so BMP rows carry no padding
constexpr size_t kBufferBytes = kRowBytes * kHeight;
static_assert(kWidth % 32 == 0, "rows must need no BMP padding");

static const char* const kPetNames[kBreedCount] = {
    "husky", "newfoundland", "dalmatian", "corgi", "golden_retriever", "chameleon", "pet_rock", "hedgehog", "custom",
};
static const char* const kStageNames[] = {"puppy", "adult", "senior"};
static const char* const kPoseNames[kPoseCount] = {"stand", "sit", "happy", "sad", "sleep"};

uint32_t le32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
         (static_cast<uint32_t>(p[3]) << 24);
}
uint16_t le16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }

}  // namespace

bool SceneBuffer::allocate() {
  if (pixels_) return true;
  pixels_ = makeUniqueNoThrow<uint8_t[]>(kBufferBytes);
  if (!pixels_) {
    LOG_ERR(TAG, "No memory for the %u-byte scene buffer", static_cast<unsigned>(kBufferBytes));
    return false;
  }
  return true;
}

void SceneBuffer::release() {
  pixels_.reset();
  loaded_ = false;
  path_[0] = '\0';
}

bool SceneBuffer::load(const Breed breed, const Stage stage, const Pose pose, const bool night) {
  if (!pixels_) return false;
  const auto breedIdx = static_cast<uint8_t>(breed);
  const auto stageIdx = static_cast<uint8_t>(stage);
  if (breedIdx >= kBreedCount || breed == Breed::Custom || stageIdx >= 3) return false;

  const Pose tries[2] = {pose, Pose::Stand};
  for (const Pose p : tries) {
    char path[sizeof(path_)];
    snprintf(path, sizeof(path), "/dog/%s_%s_%s_%s.bmp", kPetNames[breedIdx], kStageNames[stageIdx],
             kPoseNames[static_cast<uint8_t>(p)], night ? "night" : "day");
    if (loadPath(path)) return true;
  }
  loaded_ = false;
  path_[0] = '\0';
  return false;
}

bool SceneBuffer::loadCustom(const char* id, const Stage stage, const Pose pose, const bool night) {
  if (!pixels_ || !id || !id[0]) return false;
  const auto stageIdx = static_cast<uint8_t>(stage);
  if (stageIdx >= 3) return false;
  // The closest art that exists: this stage, then grown-up, puppy, senior; the
  // pose, then standing, then any pose; night, then day. One image is enough
  // for a whole pet.
  const uint8_t stages[4] = {stageIdx, 1, 0, 2};
  const Pose poses[6] = {pose, Pose::Stand, Pose::Sit, Pose::Happy, Pose::Sad, Pose::Sleep};
  const bool times[2] = {night, false};
  for (const uint8_t st : stages) {
    for (const Pose p : poses) {
      for (const bool n : times) {
        char path[sizeof(path_)];
        snprintf(path, sizeof(path), "%s/%s/%s_%s_%s.bmp", custom::kRoot, id, kStageNames[st],
                 kPoseNames[static_cast<uint8_t>(p)], n ? "night" : "day");
        if (loadPath(path)) return true;
      }
    }
  }
  loaded_ = false;
  path_[0] = '\0';
  return false;
}

bool SceneBuffer::loadRoom(const bool night) {
  if (!pixels_) return false;
  if (loadPath(night ? "/dog/room_night.bmp" : "/dog/room_day.bmp")) return true;
  loaded_ = false;
  path_[0] = '\0';
  return false;
}

bool SceneBuffer::loadPath(const char* path) {
  if (loaded_ && strcmp(path, path_) == 0) return true;
  if (!loadFile(path)) return false;
  strncpy(path_, path, sizeof(path_) - 1);
  path_[sizeof(path_) - 1] = '\0';
  loaded_ = true;
  return true;
}

bool SceneBuffer::loadFile(const char* path) { return readMonoBmp(path, kWidth, kHeight, pixels_.get()); }

bool readMonoBmp(const char* path, const int width, const int height, uint8_t* dst) {
  if (!Storage.exists(path)) return false;
  HalFile file;
  if (!Storage.openFileForRead(TAG, path, file)) return false;

  // File header (14) + BITMAPINFOHEADER (40) + a 2-entry palette (8).
  uint8_t header[62];
  if (file.read(header, sizeof(header)) != static_cast<int>(sizeof(header)) || header[0] != 'B' || header[1] != 'M') {
    LOG_ERR(TAG, "%s is not a BMP", path);
    file.close();
    return false;
  }
  const uint32_t dataOffset = le32(header + 10);
  const uint32_t headerSize = le32(header + 14);
  const auto fileWidth = static_cast<int32_t>(le32(header + 18));
  const auto fileHeight = static_cast<int32_t>(le32(header + 22));
  const uint16_t bpp = le16(header + 28);
  const uint32_t compression = le32(header + 30);
  const bool topDown = fileHeight < 0;
  if (headerSize < 40 || fileWidth != width || (topDown ? -fileHeight : fileHeight) != height || bpp != 1 ||
      compression != 0) {
    LOG_ERR(TAG, "%s must be an uncompressed 1-bit %dx%d BMP", path, width, height);
    file.close();
    return false;
  }
  // The palette follows the info header. Bits that select a dark entry become ink.
  uint8_t palette[8];
  if (!file.seek(14 + headerSize) || file.read(palette, sizeof(palette)) != static_cast<int>(sizeof(palette))) {
    LOG_ERR(TAG, "%s has no palette", path);
    file.close();
    return false;
  }
  const auto luma = [](const uint8_t* bgr) { return bgr[0] + 2 * bgr[1] + bgr[2]; };
  const bool invert = luma(palette) < luma(palette + 4);  // index 0 is the dark one

  const size_t rowBytes = static_cast<size_t>(width) / 8;
  const size_t stride = (rowBytes + 3) & ~static_cast<size_t>(3);  // BMP rows are padded to 4 bytes
  if (!file.seek(dataOffset)) {
    LOG_ERR(TAG, "%s: bad pixel offset", path);
    file.close();
    return false;
  }
  uint8_t pad[3];
  const size_t padBytes = stride - rowBytes;
  for (int row = 0; row < height; ++row) {
    const int y = topDown ? row : height - 1 - row;
    uint8_t* out = dst + y * rowBytes;
    if (file.read(out, rowBytes) != static_cast<int>(rowBytes) ||
        (padBytes && file.read(pad, padBytes) != static_cast<int>(padBytes))) {
      LOG_ERR(TAG, "Short read of %s", path);
      file.close();
      return false;
    }
    if (invert) {
      for (size_t i = 0; i < rowBytes; ++i) out[i] = static_cast<uint8_t>(~out[i]);
    }
  }
  file.close();
  LOG_INF(TAG, "Loaded %s", path);
  return true;
}

void SceneBuffer::draw(const GfxRenderer& renderer, const int x, const int y) const {
  if (!loaded_ || !pixels_) return;
  renderer.fillRect(x, y, kWidth, kHeight, false);
  const uint8_t* src = pixels_.get();
  for (int row = 0; row < kHeight; ++row) {
    for (size_t b = 0; b < kRowBytes; ++b) {
      const uint8_t bits = *src++;
      if (bits == 0) continue;
      for (int bit = 0; bit < 8; ++bit) {
        if (bits & (0x80 >> bit)) renderer.drawPixel(x + static_cast<int>(b) * 8 + bit, y + row, true);
      }
    }
  }
}

}  // namespace dog::pack
