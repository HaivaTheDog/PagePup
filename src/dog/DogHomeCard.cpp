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
  renderer.drawText(UI_12_FONT_ID, textX, ty, dogName(s.nameIndex), true, EpdFontFamily::BOLD);
  ty += renderer.getLineHeight(UI_12_FONT_ID) + 2;
  renderer.drawText(UI_10_FONT_ID, textX, ty, moodText(s));
  ty += lineHeight + 2;
  snprintf(line, sizeof(line), tr(STR_DOG_HOME_STATS_FORMAT), static_cast<unsigned>(s.biscuits),
           static_cast<unsigned>(hungerPoints(s)), static_cast<unsigned>(happinessPoints(s)));
  renderer.drawText(UI_10_FONT_ID, textX, ty, line);
  ty += lineHeight + 2;
  const uint32_t left = secondsUntilDeath(s);
  if (left > 0 && !s.sitter) {
    snprintf(line, sizeof(line), tr(STR_DOG_STARVING_FORMAT), static_cast<unsigned>((left + 3599) / 3600));
    renderer.drawText(UI_10_FONT_ID, textX, ty, line, true, EpdFontFamily::BOLD);
  } else if (app::hasLootAnnouncement() || isRealItem(s.pendingItem)) {
    renderer.drawText(UI_10_FONT_ID, textX, ty, tr(STR_DOG_NEW_ITEM_WAITING), true, EpdFontFamily::BOLD);
  }
}

}  // namespace dog::home
