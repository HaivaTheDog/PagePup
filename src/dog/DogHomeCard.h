#pragma once

class GfxRenderer;

// The compact dog card drawn at the bottom of the Home screen.
namespace dog::home {

// Height the card needs, or 0 when the companion is off.
int cardHeight(const GfxRenderer& renderer);
// Draws the card inside the given band (x, y, width are the band's left, top
// and width; height comes from cardHeight()).
void drawCard(const GfxRenderer& renderer, int x, int y, int width);

}  // namespace dog::home
