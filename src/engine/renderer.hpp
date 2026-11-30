#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "core/types.hpp"
#include "game/game.hpp"

namespace nb {

class Renderer {
public:
    Renderer();

    void render(const Game& game);
    const std::vector<uint32_t>& framebuffer() const { return fb_; }
    int width() const { return SCREEN_W; }
    int height() const { return SCREEN_H; }

private:
    std::vector<uint32_t> fb_;
    std::array<float, SCREEN_W> zBuffer_{};

    // Frame-local combined dynamic lights (explosions + muzzle + projectiles)
    std::vector<DynamicLight> frameLights_;

    void clear(uint32_t color);
    void putPixel(int x, int y, uint32_t color);
    void fillRect(int x, int y, int w, int h, uint32_t color);
    void fillRectAlpha(int x, int y, int w, int h, uint32_t color, float alpha);
    void drawRectOutline(int x, int y, int w, int h, uint32_t color);
    void drawText(int x, int y, const std::string& text, uint32_t color, int scale = 1);
    void drawTextCentered(int cx, int y, const std::string& text, uint32_t color, int scale = 1);

    void gatherLights(const Game& game);
    void computeLighting(const Vec2& worldPos, float dist, bool darkSide, float& outR, float& outG, float& outB) const;

    void renderWorld(const Game& game, float camX, float camY, float camAngle, float camPitch, float bobY, int viewH);
    void renderFloorAndCeiling(const Game& game, float camX, float camY, const Vec2& dir, const Vec2& plane,
                               int horizonY, float projH, int viewH);
    void renderWalls(const Game& game, float camX, float camY, const Vec2& dir, const Vec2& plane,
                     int horizonY, float projH, int viewH);
    void renderSprites(const Game& game, float camX, float camY, const Vec2& dir, const Vec2& plane,
                       int horizonY, float projH, int viewH);
    void renderWeapon(const Game& game);
    void renderCrosshairAndPrompts(const Game& game);
    void renderMinimap(const Game& game);
    void renderHud(const Game& game);
    void renderScreenFlashes(const Game& game);

    void renderTitleMenu(const Game& game);
    void renderPauseOverlay(const Game& game);
    void renderEndOverlay(const Game& game);
};

}  // namespace nb
