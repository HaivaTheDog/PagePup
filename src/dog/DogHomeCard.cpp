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

constexpr int kScale = 2;    // the room scene at 2x: the pet fills about a third of the card
constexpr int kPadding = 8;  // inside the card border
constexpr int kRadius = 10;  // card corners
constexpr int kIconGap = 6;  // between a row icon and its text or bar
constexpr int kBarHeight = 10;

const char* moodText(const DogState& s) {
  if (s.sitter) return tr(STR_DOG_AT_SITTER);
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

// Mood icon beside the mood word; nullptr for Okay.
const sprites::Sprite* moodIcon(const DogState& s) {
  if (s.sitter) return &sprites::kIconSitter;
  switch (moodOf(s)) {
    case Mood::Happy:
      return &sprites::kIconMoodHappy;
    case Mood::Sad:
      return &sprites::kIconMoodSad;
    case Mood::Hungry:
      return &sprites::kIconMoodHungry;
    case Mood::Okay:
    case Mood::Deceased:
      break;
  }
  return nullptr;
}

// Icon, then a bar filled to `points` of 100, then the value right-aligned.
void drawStatRow(const GfxRenderer& renderer, const sprites::Sprite& icon, const int x, const int y, const int right,
                 const int rowHeight, const unsigned points) {
  const int iconY = y + (rowHeight - icon.height) / 2;
  render::drawSprite(renderer, icon, x, iconY, 1);
  char value[8];
  snprintf(value, sizeof(value), "%u", points);
  const int valueW = renderer.getTextWidth(UI_10_FONT_ID, "100", EpdFontFamily::BOLD);
  renderer.drawText(UI_10_FONT_ID, right - renderer.getTextWidth(UI_10_FONT_ID, value, EpdFontFamily::BOLD), y, value,
                    true, EpdFontFamily::BOLD);
  const int barX = x + icon.width + kIconGap;
  const int barW = right - valueW - 2 * kIconGap - barX;
  if (barW <= 4) return;
  const int barY = y + (rowHeight - kBarHeight) / 2;
  renderer.drawRoundedRect(barX, barY, barW, kBarHeight, 1, kBarHeight / 2, true);
  const int fill = static_cast<int>((barW - 4) * (points > 100 ? 100 : points) / 100);
  if (fill > 0) renderer.fillRect(barX + 2, barY + 2, fill, kBarHeight - 4, true);
}

// A black pill with white bold text, for things that need attention.
void drawAlert(const GfxRenderer& renderer, const int x, const int y, const int maxW, const int rowHeight,
               const char* text) {
  const int textW = renderer.getTextWidth(UI_10_FONT_ID, text, EpdFontFamily::BOLD);
  const int w = textW + 16 < maxW ? textW + 16 : maxW;
  renderer.fillRoundedRect(x, y, w, rowHeight, rowHeight / 2, Color::Black);
  renderer.drawText(UI_10_FONT_ID, x + 8, y + 1, text, false, EpdFontFamily::BOLD);
}

}  // namespace

int cardHeight(const GfxRenderer& renderer) {
  if (!app::enabled()) return 0;
  const int row = renderer.getLineHeight(UI_10_FONT_ID) + 2;
  const int text = renderer.getLineHeight(UI_12_FONT_ID) + 4 * row;
  const int art = render::sceneHeight(kScale);
  return (text > art ? text : art) + 2 * kPadding;
}

void drawCard(const GfxRenderer& renderer, const int x, const int y, const int width) {
  const int height = cardHeight(renderer);
  if (height == 0) return;
  const DogState& s = DOG_STORE.state();
  renderer.drawRoundedRect(x, y, width, height, 2, kRadius, true);

  const int artW = render::sceneWidth(kScale);
  const int artH = render::sceneHeight(kScale);
  const int artX = x + kPadding;
  const int artY = y + (height - artH) / 2;
  const int colX = artX + artW + 12;
  const int colRight = x + width - kPadding - 4;
  const int row = renderer.getLineHeight(UI_10_FONT_ID) + 2;
  int ty = y + kPadding;
  char line[96];

  if (!s.hasDog) {
    render::drawSprite(renderer, sprites::kIconHeadstone, artX + (artW - sprites::kIconHeadstone.width * 2) / 2,
                       artY + (artH - sprites::kIconHeadstone.height * 2) / 2, 2);
    renderer.drawText(UI_12_FONT_ID, colX, ty, tr(STR_DOG_COMPANION), true, EpdFontFamily::BOLD);
    ty += renderer.getLineHeight(UI_12_FONT_ID) + 4;
    renderer.drawText(UI_10_FONT_ID, colX, ty, tr(STR_DOG_ADOPT_PROMPT));
    return;
  }

  // At the sitter the pet is away: show the empty room rather than a blank box.
  const render::Room room =
      s.sitter ? (app::isNight() ? render::Room::Night : render::Room::Day) : render::Room::None;
  render::drawScene(renderer, s, artX, artY, kScale, room);
  renderer.drawRect(artX - 1, artY - 1, artW + 2, artH + 2, true);

  // Name, then mood (or an alert pill in its place).
  renderer.drawText(UI_12_FONT_ID, colX, ty, dogName(s.nameIndex), true, EpdFontFamily::BOLD);
  ty += renderer.getLineHeight(UI_12_FONT_ID) + 2;
  const uint32_t left = secondsUntilDeath(s);
  if (left > 0 && !s.sitter) {
    snprintf(line, sizeof(line), tr(STR_DOG_STARVING_SHORT_FORMAT), static_cast<unsigned>((left + 3599) / 3600));
    drawAlert(renderer, colX, ty, colRight - colX, row - 2, line);
  } else if (unseenAchievements(s) != 0) {
    drawAlert(renderer, colX, ty, colRight - colX, row - 2, tr(STR_DOG_SHELF_NEW_HOME));
  } else {
    int textX = colX;
    if (const sprites::Sprite* icon = moodIcon(s)) {
      render::drawSprite(renderer, *icon, colX, ty + (row - 2 - icon->height) / 2, 1);
      textX += icon->width + kIconGap;
    }
    renderer.drawText(UI_10_FONT_ID, textX, ty, moodText(s));
  }
  ty += row + 4;

  // Hunger and happiness as bars; biscuits as a count.
  drawStatRow(renderer, sprites::kIconHunger, colX, ty, colRight, row, hungerPoints(s));
  ty += row;
  drawStatRow(renderer, sprites::kIconHappiness, colX, ty, colRight, row, happinessPoints(s));
  ty += row;
  render::drawSprite(renderer, sprites::kIconBiscuit, colX, ty + (row - sprites::kIconBiscuit.height) / 2, 1);
  snprintf(line, sizeof(line), "%u", static_cast<unsigned>(s.biscuits));
  const int numX = colX + sprites::kIconBiscuit.width + kIconGap;
  renderer.drawText(UI_10_FONT_ID, numX, ty, line, true, EpdFontFamily::BOLD);
  renderer.drawText(UI_10_FONT_ID, numX + renderer.getTextWidth(UI_10_FONT_ID, line, EpdFontFamily::BOLD) + 4, ty,
                    tr(STR_DOG_HOME_BISCUITS_LOWER));
}

}  // namespace dog::home
