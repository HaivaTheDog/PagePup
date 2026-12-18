#include "DogNames.h"

namespace dog {
namespace {

// static const pointer table: lives in flash (.rodata), not DRAM.
static const char* const kNames[kNameTableCount] = {
    "Maple", "Juniper", "Bear",   "Koda",  "Luna",    "Nova",    "Pepper", "Scout",  "Willow", "Ollie",
    "Hazel", "Moose",   "Clover", "Fern",  "Bramble", "Ginger",  "Pip",    "Rosie",  "Tucker", "Wren",
    "Basil", "Echo",    "Indigo", "Juno",  "Kit",     "Loki",    "Miso",   "Nutmeg", "Olive",  "Quill",
    "Rook",  "Sage",    "Teddy",  "Umber", "Violet",  "Waffles", "Yuki",   "Ziggy",  "Atlas",  "Blue",
    // Special names (see DogNames.h).
    "Reverie", "Zero", "Grim", "Haiva",
};

}  // namespace

const char* dogName(const uint8_t index) { return kNames[index % kNameTableCount]; }

}  // namespace dog
