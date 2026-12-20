// pet.txt parsing for drop-in pets, kept apart from the SD code so host tests can use it.
#include <cstdio>
#include <cstring>

#include "DogCustomPets.h"

namespace dog::custom {
namespace {

bool isSpace(const char c) { return c == ' ' || c == '\t' || c == '\r'; }

// Copies [begin, end) trimmed into a NUL-terminated field, cut to fit.
void copyField(const char* begin, const char* end, char* out, const size_t size) {
  while (begin < end && isSpace(*begin)) ++begin;
  while (end > begin && isSpace(end[-1])) --end;
  size_t n = static_cast<size_t>(end - begin);
  if (n >= size) n = size - 1;
  memcpy(out, begin, n);
  out[n] = '\0';
}

bool keyIs(const char* begin, const char* end, const char* key) {
  while (begin < end && isSpace(*begin)) ++begin;
  while (end > begin && isSpace(end[-1])) --end;
  const size_t n = static_cast<size_t>(end - begin);
  if (n != strlen(key)) return false;
  for (size_t i = 0; i < n; ++i) {
    char c = begin[i];
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    if (c != key[i]) return false;
  }
  return true;
}

}  // namespace

void parsePetText(const char* text, const size_t length, const char* id, CustomPet& out) {
  out = CustomPet{};
  snprintf(out.id, sizeof(out.id), "%s", id);
  const char* p = text;
  const char* const end = text + length;
  while (p < end) {
    const char* lineEnd = p;
    while (lineEnd < end && *lineEnd != '\n') ++lineEnd;
    const char* eq = p;
    while (eq < lineEnd && *eq != '=') ++eq;
    const bool comment = [&] {
      const char* q = p;
      while (q < lineEnd && isSpace(*q)) ++q;
      return q < lineEnd && *q == '#';
    }();
    if (!comment && eq < lineEnd) {
      if (keyIs(p, eq, "species")) copyField(eq + 1, lineEnd, out.species, sizeof(out.species));
      if (keyIs(p, eq, "young")) copyField(eq + 1, lineEnd, out.young, sizeof(out.young));
      if (keyIs(p, eq, "name")) copyField(eq + 1, lineEnd, out.name, sizeof(out.name));
    }
    p = lineEnd + 1;
  }
  if (!out.species[0]) snprintf(out.species, sizeof(out.species), "%s", id);
}

}  // namespace dog::custom
