#include "DogHomeCard.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "DogCompanion.h"
#include "DogNames.h"
#include "DogRender.h"
#include "DogStore.h"
#include "fontIds.h"

namespace dog::home {
namespace {

constexpr int kScale = 1;  // the Home card uses native-size art
constexpr int kPadding = 6;

const char* moodText(const DogState& s) {
  if (s.sitter) return tr(STR_DOG_WITH_SITTER);
  switch (moodOf(s)) {
    case Mood::Happy:
      return tr(STR_DOG_MOOD_HAPPY);
    case Mood::Okay:
      return tr(STR_DOG_MOOD_OKAY);
    case Mood::Sad:
      return tr(STR_DOG_MOOD_SAD);
    case Mood::Hungry:
      return tr(STR_DOG_MOOD_HUNGRY);
    case Mood::Deceased:
      break;
  }
  return "";
}

}  // namespace

int cardHeight(const GfxRenderer& renderer) {
  if (!app::enabled()) return 0;
  const int text = renderer.getLineHeight(UI_12_FONT_ID) + 3 * renderer.getLineHeight(UI_10_FONT_ID) + 6;
  const int art = render::sceneHeight(kScale);
  return (text > art ? text : art) + 2 * kPadding;
}

void drawCard(const GfxRenderer& renderer, const int x, const int y, const int width) {
  const int height = cardHeight(renderer);
  if (height == 0) return;
  const DogState& s = DOG_STORE.state();
  renderer.drawRect(x, y, width, height, true);

  const int textX = x + kPadding * 2 + render::sceneWidth(kScale);
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  int ty = y + kPadding;
  char line[96];

  if (!s.hasDog) {
    render::drawSprite(renderer, sprites::kIconHeadstone, x + kPadding + 32, y + kPadding + 12, kScale);
    renderer.drawText(UI_12_FONT_ID, textX, ty, tr(STR_DOG_COMPANION), true, EpdFontFamily::BOLD);
    ty += renderer.getLineHeight(UI_12_FONT_ID) + 2;
    renderer.drawText(UI_10_FONT_ID, textX, ty, tr(STR_DOG_ADOPT_PROMPT));
    return;
  }

  render::drawScene(renderer, s, x + kPadding, y + kPadding, kScale);

  // Right column: label on the left, value right-aligned, sized to the widest
  // row so three-digit values always fit inside the box.
  const unsigned values[] = {s.biscuits, hungerPoints(s), happinessPoints(s)};
  const char* labels[] = {tr(STR_DOG_HOME_BISCUITS), tr(STR_DOG_HOME_HUNGER), tr(STR_DOG_HOME_HAPPY)};
  constexpr int kGap = 10;
  int labelW = 0;
  for (const char* label : labels) {
    const int w = renderer.getTextWidth(UI_10_FONT_ID, label);
    if (w > labelW) labelW = w;
  }
  const int valueW = renderer.getTextWidth(UI_10_FONT_ID, "000");
  const int colRight = x + width - kPadding * 2;
  const int colX = colRight - valueW - kGap - labelW;
  int sy = y + kPadding;
  for (int i = 0; i < 3; ++i) {
    renderer.drawText(UI_10_FONT_ID, colX, sy, labels[i]);
    snprintf(line, sizeof(line), "%u", values[i]);
    renderer.drawText(UI_10_FONT_ID, colRight - renderer.getTextWidth(UI_10_FONT_ID, line), sy, line, true,
                      EpdFontFamily::BOLD);
    sy += lineHeight + 2;
  }

  // Left column: name and mood beside the art.
  renderer.drawText(UI_12_FONT_ID, textX, ty, dogName(s.nameIndex), true, EpdFontFamily::BOLD);
  ty += renderer.getLineHeight(UI_12_FONT_ID) + 2;
  renderer.drawText(UI_10_FONT_ID, textX, ty, moodText(s));

  // Alerts go on the bottom row, under both columns.
  ty = sy;
  const uint32_t left = secondsUntilDeath(s);
  if (left > 0 && !s.sitter) {
    snprintf(line, sizeof(line), tr(STR_DOG_STARVING_FORMAT), static_cast<unsigned>((left + 3599) / 3600));
    renderer.drawText(UI_10_FONT_ID, textX, ty, line, true, EpdFontFamily::BOLD);
  } else if (unseenAchievements(s) != 0) {
    renderer.drawText(UI_10_FONT_ID, textX, ty, tr(STR_DOG_SHELF_NEW_HOME), true, EpdFontFamily::BOLD);
  }
}

}  // namespace dog::home
