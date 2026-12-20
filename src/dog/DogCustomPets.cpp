#include "DogCustomPets.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>

#include <cstdio>
#include <cstring>

#include "DogEngine.h"
#include "DogPack.h"
#include "DogSprites.h"

namespace dog::custom {
namespace {

constexpr const char* TAG = "DOGPETS";
constexpr size_t kCardBytes = kCardSize * kCardSize / 8;
constexpr const char* kStageNames[] = {"puppy", "adult", "senior"};

// Home card art: one 512-byte image, static so the Home screen needs no heap.
uint8_t gCard[kCardBytes];
bool gCardValid = false;
char gCardId[sizeof(CustomPet::id)] = {};
uint8_t gCardStage = 0xFF;

// A folder name the firmware can use in a path: short, no dots or slashes.
bool validId(const char* id) {
  const size_t n = strlen(id);
  if (n == 0 || n >= sizeof(CustomPet::id) || id[0] == '.') return false;
  for (size_t i = 0; i < n; ++i) {
    const char c = id[i];
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    if (!ok) return false;
  }
  return true;
}

}  // namespace

bool readPet(const char* id, CustomPet& out) {
  if (!validId(id)) return false;
  char path[64];
  snprintf(path, sizeof(path), "%s/%s/pet.txt", kRoot, id);
  if (!Storage.exists(path)) return false;
  HalFile file;
  if (!Storage.openFileForRead(TAG, path, file)) return false;
  char text[256];
  const int n = file.read(text, sizeof(text));
  file.close();
  if (n < 0) {
    LOG_ERR(TAG, "Could not read %s", path);
    return false;
  }
  parsePetText(text, static_cast<size_t>(n), id, out);
  return true;
}

uint8_t listPets(CustomPet* out, const uint8_t max) {
  if (!Storage.exists(kRoot)) return 0;
  HalFile root = Storage.open(kRoot);
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    return 0;
  }
  // Collect folder names first: on the device only one file may be open
  // besides the folder being listed.
  char ids[kMaxPets][sizeof(CustomPet::id)];
  uint8_t idCount = 0;
  root.rewindDirectory();
  char name[64];
  for (auto entry = root.openNextFile(); entry && idCount < kMaxPets; entry = root.openNextFile()) {
    entry.getName(name, sizeof(name));
    const bool folder = entry.isDirectory();
    entry.close();
    if (!folder || !validId(name)) continue;
    snprintf(ids[idCount++], sizeof(ids[0]), "%s", name);
  }
  root.close();
  // Folder-name order, so the list is the same every time.
  for (uint8_t i = 1; i < idCount; ++i) {
    for (uint8_t j = i; j > 0 && strcmp(ids[j - 1], ids[j]) > 0; --j) {
      char tmp[sizeof(ids[0])];
      memcpy(tmp, ids[j], sizeof(tmp));
      memcpy(ids[j], ids[j - 1], sizeof(tmp));
      memcpy(ids[j - 1], tmp, sizeof(tmp));
    }
  }
  uint8_t count = 0;
  for (uint8_t i = 0; i < idCount && count < max; ++i) {
    if (readPet(ids[i], out[count])) ++count;
  }
  LOG_INF(TAG, "%u custom pets in %s", count, kRoot);
  return count;
}

void prepareCard(const DogState& s) {
  if (!s.hasDog || s.breed != Breed::Custom) return;
  const auto stage = static_cast<uint8_t>(stageOf(s));
  if (stage == gCardStage && strcmp(gCardId, s.custom.id) == 0) return;
  gCardValid = false;
  snprintf(gCardId, sizeof(gCardId), "%s", s.custom.id);
  gCardStage = stage;
  // This stage, then grown-up, puppy, senior.
  const uint8_t tries[4] = {stage, 1, 0, 2};
  for (const uint8_t st : tries) {
    char path[64];
    snprintf(path, sizeof(path), "%s/%s/card_%s.bmp", kRoot, s.custom.id, kStageNames[st]);
    if (pack::readMonoBmp(path, kCardSize, kCardSize, gCard)) {
      gCardValid = true;
      return;
    }
  }
}

bool drawCard(const GfxRenderer& renderer, const DogState& s, const int x, const int y, const int scale) {
  if (!gCardValid || s.breed != Breed::Custom || strcmp(gCardId, s.custom.id) != 0 ||
      gCardStage != static_cast<uint8_t>(stageOf(s))) {
    return false;
  }
  constexpr int kRowBytes = kCardSize / 8;
  for (int row = 0; row < kCardSize; ++row) {
    for (int b = 0; b < kRowBytes; ++b) {
      const uint8_t bits = gCard[row * kRowBytes + b];
      if (bits == 0) continue;
      for (int bit = 0; bit < 8; ++bit) {
        if (bits & (0x80 >> bit)) renderer.fillRect(x + (b * 8 + bit) * scale, y + row * scale, scale, scale, true);
      }
    }
  }
  return true;
}

}  // namespace dog::custom
