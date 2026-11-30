#include "engine/renderer.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace nb {

namespace {

constexpr float kFovTan = 0.88f;
constexpr float kProjH = (SCREEN_W * 0.5f) / kFovTan;  // ~272.73 px for 1:1 square pixels on 16:9

// Compact 5x7 uppercase bitmap font (each row uses 5 LSBs, bit 4 is leftmost pixel)
struct Glyph {
    char ch;
    uint8_t rows[7];
};

const Glyph kFont[] = {
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'D', {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
    {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'J', {0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}},
    {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x0E, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
    {'+', {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}},
    {':', {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00}},
    {'/', {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
    {'[', {0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E}},
    {']', {0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E}},
    {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
    {'%', {0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13}},
    {'>', {0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10}},
    {'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}},
    {'(', {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}},
    {')', {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}},
    {'&', {0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D}},
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
};

const uint8_t* findGlyph(char c) {
    char up = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (const auto& g : kFont) {
        if (g.ch == up) return g.rows;
    }
    return kFont[sizeof(kFont) / sizeof(kFont[0]) - 1].rows;
}

uint32_t applyFogAndLight(uint32_t texel, float dist, float lr, float lg, float lb) {
    // Cyber-dark industrial fog
    float fog = std::clamp(1.0f - (dist / 16.5f), 0.14f, 1.0f);
    float rMul = fog * lr;
    float gMul = fog * lg;
    float bMul = fog * lb;
    int r = static_cast<int>(((texel >> 16) & 0xFF) * rMul + (1.0f - fog) * 10.0f);
    int g = static_cast<int>(((texel >> 8) & 0xFF) * gMul + (1.0f - fog) * 14.0f);
    int b = static_cast<int>((texel & 0xFF) * bMul + (1.0f - fog) * 22.0f);
    return makeRGB(r, g, b);
}

struct SpriteDrawItem {
    Vec2 pos;
    SpriteId sprite;
    float distSq;
    float scale;
    float vOffset;  // vertical shift in world units (+ moves down, - moves up)
    bool flashWhite;
    bool fullBright;
};

}  // namespace

Renderer::Renderer() : fb_(static_cast<size_t>(SCREEN_W * SCREEN_H), 0xFF000000u) {}

void Renderer::clear(uint32_t color) {
    std::fill(fb_.begin(), fb_.end(), color);
}

void Renderer::putPixel(int x, int y, uint32_t color) {
    if (x < 0 || y < 0 || x >= SCREEN_W || y >= SCREEN_H) return;
    fb_[static_cast<size_t>(y * SCREEN_W + x)] = color;
}

void Renderer::fillRect(int x, int y, int w, int h, uint32_t color) {
    int x0 = std::max(0, x);
    int y0 = std::max(0, y);
    int x1 = std::min(SCREEN_W, x + w);
    int y1 = std::min(SCREEN_H, y + h);
    for (int py = y0; py < y1; ++py) {
        uint32_t* row = fb_.data() + py * SCREEN_W;
        for (int px = x0; px < x1; ++px) {
            row[px] = color;
        }
    }
}

void Renderer::fillRectAlpha(int x, int y, int w, int h, uint32_t color, float alpha) {
    int x0 = std::max(0, x);
    int y0 = std::max(0, y);
    int x1 = std::min(SCREEN_W, x + w);
    int y1 = std::min(SCREEN_H, y + h);
    for (int py = y0; py < y1; ++py) {
        uint32_t* row = fb_.data() + py * SCREEN_W;
        for (int px = x0; px < x1; ++px) {
            row[px] = blendRGB(row[px], color, alpha);
        }
    }
}

void Renderer::drawRectOutline(int x, int y, int w, int h, uint32_t color) {
    fillRect(x, y, w, 1, color);
    fillRect(x, y + h - 1, w, 1, color);
    fillRect(x, y, 1, h, color);
    fillRect(x + w - 1, y, 1, h, color);
}

void Renderer::drawText(int x, int y, const std::string& text, uint32_t color, int scale) {
    int cx = x;
    for (char ch : text) {
        const uint8_t* rows = findGlyph(ch);
        for (int r = 0; r < 7; ++r) {
            uint8_t bits = rows[r];
            for (int c = 0; c < 5; ++c) {
                if (bits & (1u << (4 - c))) {
                    fillRect(cx + c * scale, y + r * scale, scale, scale, color);
                }
            }
        }
        cx += 6 * scale;
    }
}

void Renderer::drawTextCentered(int cx, int y, const std::string& text, uint32_t color, int scale) {
    int width = static_cast<int>(text.size()) * 6 * scale - scale;
    drawText(cx - width / 2, y, text, color, scale);
}

void Renderer::gatherLights(const Game& game) {
    frameLights_.clear();
    for (const auto& l : game.lights()) {
        if (l.maxTtl > 0.0f && l.ttl > 0.0f) {
            DynamicLight active = l;
            active.intensity *= (l.ttl / l.maxTtl);
            frameLights_.push_back(active);
        }
    }
    for (const auto& p : game.projectiles()) {
        if (p.fromPlayer) {
            frameLights_.push_back({p.pos, 3.2f, 0.2f, 0.95f, 1.0f, 0.95f, 1.0f, 1.0f});
        } else if (p.heavy) {
            frameLights_.push_back({p.pos, 3.8f, 1.0f, 0.45f, 0.12f, 1.15f, 1.0f, 1.0f});
        } else {
            frameLights_.push_back({p.pos, 2.4f, 1.0f, 0.22f, 0.18f, 0.75f, 1.0f, 1.0f});
        }
    }
}

void Renderer::computeLighting(const Vec2& worldPos, float /*dist*/, bool darkSide,
                               float& outR, float& outG, float& outB) const {
    float base = darkSide ? 0.72f : 1.0f;
    outR = base;
    outG = base;
    outB = base;

    for (const auto& l : frameLights_) {
        float dx = worldPos.x - l.pos.x;
        float dy = worldPos.y - l.pos.y;
        float d2 = dx * dx + dy * dy;
        float r2 = l.radius * l.radius;
        if (d2 < r2) {
            float att = (1.0f - std::sqrt(d2) / l.radius) * l.intensity;
            outR += l.r * att;
            outG += l.g * att;
            outB += l.b * att;
        }
    }
    outR = std::min(outR, 2.2f);
    outG = std::min(outG, 2.2f);
    outB = std::min(outB, 2.2f);
}

void Renderer::render(const Game& game) {
    gatherLights(game);

    if (game.state() == GameState::TITLE_MENU) {
        // Live animated full-screen 3D background camera sweeping the start room of Sector 01
        float sweepAngle = std::sin(game.elapsedTime() * 0.45f) * 0.45f;
        renderWorld(game, game.level().playerStart.x, game.level().playerStart.y, sweepAngle, 0.0f, 0.0f, SCREEN_H);
        renderTitleMenu(game);
        return;
    }

    const Player& pl = game.player();
    float bobY = std::sin(pl.bobPhase) * 3.5f * pl.bobAmount;
    float shakeX = (pl.screenShake > 0.0f) ? std::sin(game.elapsedTime() * 55.0f) * 4.0f * pl.screenShake : 0.0f;
    float shakeY = (pl.screenShake > 0.0f) ? std::cos(game.elapsedTime() * 48.0f) * 4.0f * pl.screenShake : 0.0f;

    renderWorld(game, pl.pos.x, pl.pos.y, pl.angle + shakeX * 0.002f, pl.pitch + shakeY, bobY, VIEW_H);
    renderWeapon(game);
    renderScreenFlashes(game);
    renderCrosshairAndPrompts(game);
    if (game.showMinimap()) {
        renderMinimap(game);
    }
    renderHud(game);

    if (game.state() == GameState::PAUSED) {
        renderPauseOverlay(game);
    } else if (game.state() == GameState::LEVEL_COMPLETE ||
               game.state() == GameState::GAME_OVER ||
               game.state() == GameState::VICTORY) {
        renderEndOverlay(game);
    }
}

void Renderer::renderWorld(const Game& game, float camX, float camY, float camAngle, float camPitch, float bobY, int viewH) {
    Vec2 dir{std::cos(camAngle), std::sin(camAngle)};
    Vec2 plane{-dir.y * kFovTan, dir.x * kFovTan};
    int horizonY = static_cast<int>(viewH * 0.5f + camPitch + bobY);

    renderFloorAndCeiling(game, camX, camY, dir, plane, horizonY, kProjH, viewH);
    renderWalls(game, camX, camY, dir, plane, horizonY, kProjH, viewH);
    renderSprites(game, camX, camY, dir, plane, horizonY, kProjH, viewH);
}

void Renderer::renderFloorAndCeiling(const Game& game, float camX, float camY,
                                     const Vec2& dir, const Vec2& plane, int horizonY, float projH, int viewH) {
    const Image& floorTex = game.assets().textures[TEX_FLOOR];
    const Image& ceilTex = game.assets().textures[TEX_CEILING];

    float rayDirX0 = dir.x - plane.x;
    float rayDirY0 = dir.y - plane.y;
    float rayDirX1 = dir.x + plane.x;
    float rayDirY1 = dir.y + plane.y;

    for (int y = 0; y < viewH; ++y) {
        uint32_t* rowPtr = fb_.data() + y * SCREEN_W;
        int p = y - horizonY;
        if (p == 0) {
            std::fill(rowPtr, rowPtr + SCREEN_W, makeRGB(10, 14, 22));
            continue;
        }
        bool isFloor = (p > 0);
        float rowDist = (0.5f * projH) / static_cast<float>(std::abs(p));
        float fog = std::clamp(1.0f - (rowDist / 15.5f), 0.12f, 1.0f);

        float stepX = rowDist * (rayDirX1 - rayDirX0) / static_cast<float>(SCREEN_W);
        float stepY = rowDist * (rayDirY1 - rayDirY0) / static_cast<float>(SCREEN_W);
        float wx = camX + rowDist * rayDirX0;
        float wy = camY + rowDist * rayDirY0;

        const Image& tex = isFloor ? floorTex : ceilTex;
        const uint32_t* texData = tex.pixels.data();

        for (int x = 0; x < SCREEN_W; ++x) {
            int tx = static_cast<int>(std::floor(wx * TEX_SIZE)) & (TEX_SIZE - 1);
            int ty = static_cast<int>(std::floor(wy * TEX_SIZE)) & (TEX_SIZE - 1);
            uint32_t c = texData[ty * TEX_SIZE + tx];

            int r = static_cast<int>(((c >> 16) & 0xFF) * fog + (1.0f - fog) * 10.0f);
            int g = static_cast<int>(((c >> 8) & 0xFF) * fog + (1.0f - fog) * 14.0f);
            int b = static_cast<int>((c & 0xFF) * fog + (1.0f - fog) * 22.0f);
            rowPtr[x] = makeRGB(r, g, b);

            wx += stepX;
            wy += stepY;
        }
    }
}

void Renderer::renderWalls(const Game& game, float camX, float camY,
                           const Vec2& dir, const Vec2& plane, int horizonY, float projH, int viewH) {
    const Level& lvl = game.level();

    for (int x = 0; x < SCREEN_W; ++x) {
        float cameraX = 2.0f * static_cast<float>(x) / static_cast<float>(SCREEN_W) - 1.0f;
        float rayDirX = dir.x + plane.x * cameraX;
        float rayDirY = dir.y + plane.y * cameraX;

        int mapX = static_cast<int>(std::floor(camX));
        int mapY = static_cast<int>(std::floor(camY));

        float deltaDistX = (std::abs(rayDirX) < 1e-6f) ? 1e30f : std::abs(1.0f / rayDirX);
        float deltaDistY = (std::abs(rayDirY) < 1e-6f) ? 1e30f : std::abs(1.0f / rayDirY);

        int stepX = 0, stepY = 0;
        float sideDistX = 0.0f, sideDistY = 0.0f;

        if (rayDirX < 0.0f) {
            stepX = -1;
            sideDistX = (camX - mapX) * deltaDistX;
        } else {
            stepX = 1;
            sideDistX = (mapX + 1.0f - camX) * deltaDistX;
        }
        if (rayDirY < 0.0f) {
            stepY = -1;
            sideDistY = (camY - mapY) * deltaDistY;
        } else {
            stepY = 1;
            sideDistY = (mapY + 1.0f - camY) * deltaDistY;
        }

        bool hit = false;
        int side = 0;
        float perpWallDist = 100.0f;
        float wallX = 0.0f;
        TileType hitTile = TileType::WALL_PANEL;

        for (int iter = 0; iter < 64 && !hit; ++iter) {
            if (sideDistX < sideDistY) {
                sideDistX += deltaDistX;
                mapX += stepX;
                side = 0;
            } else {
                sideDistY += deltaDistY;
                mapY += stepY;
                side = 1;
            }

            TileType t = lvl.tileAt(mapX, mapY);
            if (t == TileType::EMPTY) continue;

            if (lvl.isDoorTile(t)) {
                const DoorState* door = lvl.findDoor(mapX, mapY);
                float openAmt = door ? door->openAmount : 0.0f;
                // Recessed mid-tile door plane intersection
                float entryDist = (side == 0) ? (sideDistX - deltaDistX) : (sideDistY - deltaDistY);
                float midDist = entryDist + 0.5f * ((side == 0) ? deltaDistX : deltaDistY);
                float hitWX = camX + rayDirX * midDist;
                float hitWY = camY + rayDirY * midDist;
                // Ensure mid-plane hit still falls inside this tile
                if (static_cast<int>(std::floor(hitWX)) == mapX &&
                    static_cast<int>(std::floor(hitWY)) == mapY) {
                    float u = (side == 0) ? (hitWY - std::floor(hitWY)) : (hitWX - std::floor(hitWX));
                    if (u >= openAmt) {
                        perpWallDist = std::max(0.05f, midDist);
                        wallX = u - openAmt;
                        hitTile = t;
                        hit = true;
                    }
                }
            } else {
                perpWallDist = (side == 0) ? (sideDistX - deltaDistX) : (sideDistY - deltaDistY);
                perpWallDist = std::max(0.05f, perpWallDist);
                wallX = (side == 0) ? (camY + perpWallDist * rayDirY) : (camX + perpWallDist * rayDirX);
                wallX -= std::floor(wallX);
                hitTile = t;
                hit = true;
            }
        }

        zBuffer_[static_cast<size_t>(x)] = perpWallDist;
        if (!hit) continue;

        int lineHeight = static_cast<int>(projH / perpWallDist);
        int drawStart = horizonY - lineHeight / 2;
        int drawEnd = horizonY + lineHeight / 2;
        int clampedStart = std::max(0, drawStart);
        int clampedEnd = std::min(viewH - 1, drawEnd);

        const Image& tex = game.assets().textures[lvl.textureForTile(hitTile)];
        int texX = std::clamp(static_cast<int>(wallX * TEX_SIZE), 0, TEX_SIZE - 1);
        if ((side == 0 && rayDirX < 0.0f) || (side == 1 && rayDirY > 0.0f)) {
            if (!lvl.isDoorTile(hitTile)) {
                texX = TEX_SIZE - 1 - texX;
            }
        }

        Vec2 hitPos{camX + rayDirX * perpWallDist, camY + rayDirY * perpWallDist};
        float lr = 1.0f, lg = 1.0f, lb = 1.0f;
        computeLighting(hitPos, perpWallDist, side == 1, lr, lg, lb);

        float step = static_cast<float>(TEX_SIZE) / static_cast<float>(std::max(1, lineHeight));
        float texPos = static_cast<float>(clampedStart - drawStart) * step;

        for (int y = clampedStart; y <= clampedEnd; ++y) {
            int texY = std::clamp(static_cast<int>(texPos), 0, TEX_SIZE - 1);
            texPos += step;
            uint32_t texel = tex.pixels[static_cast<size_t>(texY * TEX_SIZE + texX)];
            fb_[static_cast<size_t>(y * SCREEN_W + x)] = applyFogAndLight(texel, perpWallDist, lr, lg, lb);
        }
    }
}

void Renderer::renderSprites(const Game& game, float camX, float camY,
                             const Vec2& dir, const Vec2& plane, int horizonY, float projH, int viewH) {
    std::vector<SpriteDrawItem> items;
    items.reserve(64);

    // Enemies
    for (const auto& e : game.enemies()) {
        SpriteId sid = SPR_WASP_IDLE;
        float scale = 0.85f;
        float vOffset = 0.0f;
        bool walkToggle = (static_cast<int>(e.animTimer * 4.5f) & 1) != 0;

        if (e.type == ENEMY_WASP) {
            scale = 0.72f;
            vOffset = (e.state == EnemyState::DEAD) ? 0.14f : (-0.12f + std::sin(game.elapsedTime() * 5.0f + e.pos.x) * 0.04f);
            if (e.state == EnemyState::DEAD) sid = SPR_WASP_DEAD;
            else if (e.state == EnemyState::WINDUP) sid = SPR_WASP_ATTACK;
            else sid = SPR_WASP_IDLE;
        } else if (e.type == ENEMY_SENTINEL) {
            scale = 0.96f;
            vOffset = 0.04f;
            if (e.state == EnemyState::DEAD) sid = SPR_SENTINEL_DEAD;
            else if (e.state == EnemyState::WINDUP) sid = SPR_SENTINEL_ATTACK;
            else sid = walkToggle ? SPR_SENTINEL_WALK2 : SPR_SENTINEL_WALK1;
        } else {
            scale = 1.18f;
            vOffset = -0.05f;
            if (e.state == EnemyState::DEAD) sid = SPR_GOLIATH_DEAD;
            else if (e.state == EnemyState::WINDUP) sid = SPR_GOLIATH_ATTACK;
            else sid = walkToggle ? SPR_GOLIATH_WALK2 : SPR_GOLIATH_WALK1;
        }

        float dx = e.pos.x - camX;
        float dy = e.pos.y - camY;
        items.push_back({e.pos, sid, dx * dx + dy * dy, scale, vOffset, e.painFlash > 0.0f, false});
    }

    // Barrels
    for (const auto& b : game.barrels()) {
        float dx = b.pos.x - camX;
        float dy = b.pos.y - camY;
        items.push_back({b.pos, b.exploded ? SPR_BARREL_BROKEN : SPR_BARREL, dx * dx + dy * dy, 0.78f, 0.12f, false, false});
    }

    // Pickups
    for (const auto& pk : game.pickups()) {
        if (pk.collected) continue;
        SpriteId sid = SPR_MEDKIT;
        bool fullBright = false;
        switch (pk.type) {
            case PickupType::MEDKIT: sid = SPR_MEDKIT; break;
            case PickupType::ARMOR: sid = SPR_ARMOR; break;
            case PickupType::AMMO_SHELLS: sid = SPR_SHELLS; break;
            case PickupType::AMMO_CELLS: sid = SPR_CELLS; fullBright = true; break;
            case PickupType::WEAPON_SHOTGUN: sid = SPR_PICKUP_SHOTGUN; break;
            case PickupType::WEAPON_PLASMA: sid = SPR_PICKUP_PLASMA; fullBright = true; break;
            case PickupType::KEY_CYAN: sid = SPR_KEY_CYAN; fullBright = true; break;
            case PickupType::KEY_RED: sid = SPR_KEY_RED; fullBright = true; break;
        }
        float dx = pk.pos.x - camX;
        float dy = pk.pos.y - camY;
        float bob = std::sin(pk.bobOffset) * 0.04f;
        items.push_back({pk.pos, sid, dx * dx + dy * dy, 0.62f, 0.22f + bob, false, fullBright});
    }

    // Projectiles
    for (const auto& p : game.projectiles()) {
        SpriteId sid = p.fromPlayer ? SPR_PROJ_PLASMA_PLAYER : (p.heavy ? SPR_PROJ_PLASMA_HEAVY : SPR_PROJ_LASER);
        float dx = p.pos.x - camX;
        float dy = p.pos.y - camY;
        items.push_back({p.pos, sid, dx * dx + dy * dy, p.heavy ? 0.52f : 0.38f, 0.0f, false, true});
    }

    // Temporary effects (explosions)
    for (const auto& fx : game.effects()) {
        float dx = fx.pos.x - camX;
        float dy = fx.pos.y - camY;
        items.push_back({fx.pos, fx.sprite, dx * dx + dy * dy, fx.scale, 0.0f, false, true});
    }

    std::sort(items.begin(), items.end(), [](const SpriteDrawItem& a, const SpriteDrawItem& b) {
        return a.distSq > b.distSq;
    });

    float invDet = 1.0f / (plane.x * dir.y - dir.x * plane.y);

    for (const auto& item : items) {
        float sx = item.pos.x - camX;
        float sy = item.pos.y - camY;

        float transformX = invDet * (dir.y * sx - dir.x * sy);
        float transformY = invDet * (-plane.y * sx + plane.x * sy);
        if (transformY <= 0.12f) continue;

        int spriteScreenX = static_cast<int>((SCREEN_W * 0.5f) * (1.0f + transformX / transformY));
        int spriteSize = static_cast<int>(std::abs(projH / transformY) * item.scale);
        int vMoveScreen = static_cast<int>((item.vOffset * projH) / transformY);

        int drawStartY = horizonY - spriteSize / 2 + vMoveScreen;
        int drawEndY = drawStartY + spriteSize;
        int drawStartX = spriteScreenX - spriteSize / 2;
        int drawEndX = drawStartX + spriteSize;

        if (drawEndX < 0 || drawStartX >= SCREEN_W || drawEndY < 0 || drawStartY >= viewH) continue;

        const Image& spr = game.assets().sprites[item.sprite];
        float lr = 1.0f, lg = 1.0f, lb = 1.0f;
        if (!item.fullBright) {
            computeLighting(item.pos, transformY, false, lr, lg, lb);
        }

        int x0 = std::max(0, drawStartX);
        int x1 = std::min(SCREEN_W - 1, drawEndX);
        int y0 = std::max(0, drawStartY);
        int y1 = std::min(viewH - 1, drawEndY);

        for (int stripe = x0; stripe <= x1; ++stripe) {
            if (transformY >= zBuffer_[static_cast<size_t>(stripe)]) continue;
            int texX = ((stripe - drawStartX) * spr.width) / std::max(1, spriteSize);
            if (texX < 0 || texX >= spr.width) continue;

            for (int y = y0; y <= y1; ++y) {
                int texY = ((y - drawStartY) * spr.height) / std::max(1, spriteSize);
                if (texY < 0 || texY >= spr.height) continue;
                uint32_t c = spr.pixels[static_cast<size_t>(texY * spr.width + texX)];
                if ((c >> 24) == 0) continue;

                if (item.flashWhite) {
                    c = blendRGB(c, makeRGB(255, 255, 255), 0.72f);
                } else if (!item.fullBright) {
                    c = applyFogAndLight(c, transformY, lr, lg, lb);
                }
                fb_[static_cast<size_t>(y * SCREEN_W + stripe)] = c;
            }
        }
    }
}

void Renderer::renderWeapon(const Game& game) {
    const Player& pl = game.player();
    bool firing = pl.muzzleFlashTimer > 0.0f;
    const Image& img = firing ? game.assets().weaponFire[pl.currentWeapon]
                              : game.assets().weaponIdle[pl.currentWeapon];

    int bobX = static_cast<int>(std::cos(pl.bobPhase * 0.5f) * 8.0f * pl.bobAmount);
    int bobY = static_cast<int>(std::abs(std::sin(pl.bobPhase * 0.5f)) * 7.0f * pl.bobAmount);
    int recoilY = (pl.weaponCooldown > 0.0f) ? static_cast<int>(std::min(1.0f, pl.weaponCooldown * 4.0f) * 10.0f) : 0;

    int dstX = (SCREEN_W - img.width) / 2 + bobX;
    int dstY = VIEW_H - img.height + 6 + bobY + recoilY;
    float lightBoost = firing ? 1.25f : 0.92f;

    for (int sy = 0; sy < img.height; ++sy) {
        int py = dstY + sy;
        if (py < 0 || py >= VIEW_H) continue;
        for (int sx = 0; sx < img.width; ++sx) {
            int px = dstX + sx;
            if (px < 0 || px >= SCREEN_W) continue;
            uint32_t c = img.pixels[static_cast<size_t>(sy * img.width + sx)];
            if ((c >> 24) == 0) continue;
            fb_[static_cast<size_t>(py * SCREEN_W + px)] = scaleRGB(c, lightBoost, lightBoost, lightBoost);
        }
    }
}

void Renderer::renderScreenFlashes(const Game& game) {
    const Player& pl = game.player();
    if (pl.hurtFlash > 0.01f) {
        fillRectAlpha(0, 0, SCREEN_W, VIEW_H, makeRGB(220, 20, 20), pl.hurtFlash * 0.42f);
    }
    if (pl.pickupFlash > 0.01f) {
        fillRectAlpha(0, 0, SCREEN_W, VIEW_H, makeRGB(50, 235, 255), pl.pickupFlash * 0.24f);
    }
}

void Renderer::renderCrosshairAndPrompts(const Game& game) {
    const int cx = SCREEN_W / 2;
    const int cy = VIEW_H / 2;
    uint32_t col = makeRGB(90, 245, 255);

    // Clean futuristic sci-fi reticle
    fillRect(cx - 6, cy, 4, 1, col);
    fillRect(cx + 3, cy, 4, 1, col);
    fillRect(cx, cy - 6, 1, 4, col);
    fillRect(cx, cy + 3, 1, 4, col);
    putPixel(cx, cy, makeRGB(255, 255, 255));

    // Hitmarker X
    if (game.player().hitMarkerTimer > 0.0f) {
        uint32_t hm = makeRGB(255, 80, 60);
        for (int d = 3; d <= 7; ++d) {
            putPixel(cx - d, cy - d, hm);
            putPixel(cx + d, cy - d, hm);
            putPixel(cx - d, cy + d, hm);
            putPixel(cx + d, cy + d, hm);
        }
    }

    // Status message top-center
    if (game.statusTimer() > 0.0f && !game.statusMessage().empty()) {
        int tw = static_cast<int>(game.statusMessage().size()) * 6 + 12;
        fillRectAlpha(cx - tw / 2, 8, tw, 15, makeRGB(8, 14, 22), 0.72f);
        drawRectOutline(cx - tw / 2, 8, tw, 15, makeRGB(40, 195, 235));
        drawTextCentered(cx, 12, game.statusMessage(), makeRGB(220, 250, 255), 1);
    }

    // Contextual interact prompt bottom-center above weapon
    if (!game.interactPrompt().empty()) {
        int tw = static_cast<int>(game.interactPrompt().size()) * 6 + 14;
        fillRectAlpha(cx - tw / 2, VIEW_H - 28, tw, 16, makeRGB(10, 14, 22), 0.78f);
        drawRectOutline(cx - tw / 2, VIEW_H - 28, tw, 16, makeRGB(245, 190, 45));
        drawTextCentered(cx, VIEW_H - 24, game.interactPrompt(), makeRGB(255, 230, 120), 1);
    }
}

void Renderer::renderMinimap(const Game& game) {
    const Level& lvl = game.level();
    const int cell = 4;
    const int mapW = lvl.width * cell;
    const int mapH = lvl.height * cell;
    const int ox = SCREEN_W - mapW - 8;
    const int oy = 8;

    fillRectAlpha(ox - 3, oy - 3, mapW + 6, mapH + 6, makeRGB(8, 12, 18), 0.75f);
    drawRectOutline(ox - 3, oy - 3, mapW + 6, mapH + 6, makeRGB(45, 160, 200));

    for (int y = 0; y < lvl.height; ++y) {
        for (int x = 0; x < lvl.width; ++x) {
            if (!lvl.explored[static_cast<size_t>(y * lvl.width + x)]) continue;
            TileType t = lvl.tileAt(x, y);
            uint32_t c = makeRGB(20, 28, 38);
            if (t == TileType::WALL_PANEL || t == TileType::WALL_LAB) c = makeRGB(88, 106, 126);
            else if (t == TileType::WALL_SERVER) c = makeRGB(50, 145, 165);
            else if (t == TileType::WALL_REACTOR) c = makeRGB(60, 195, 235);
            else if (t == TileType::DOOR_NORMAL) c = makeRGB(220, 175, 40);
            else if (t == TileType::DOOR_CYAN) c = makeRGB(45, 235, 255);
            else if (t == TileType::DOOR_RED) c = makeRGB(235, 50, 55);
            else if (t == TileType::EXIT) c = makeRGB(60, 255, 120);
            fillRect(ox + x * cell, oy + y * cell, cell, cell, c);
        }
    }

    // Active enemies within explored area
    for (const auto& e : game.enemies()) {
        if (e.state == EnemyState::DEAD) continue;
        int tx = static_cast<int>(std::floor(e.pos.x));
        int ty = static_cast<int>(std::floor(e.pos.y));
        if (tx >= 0 && ty >= 0 && tx < lvl.width && ty < lvl.height &&
            lvl.explored[static_cast<size_t>(ty * lvl.width + tx)]) {
            int px = ox + static_cast<int>(e.pos.x * cell);
            int py = oy + static_cast<int>(e.pos.y * cell);
            fillRect(px - 1, py - 1, 3, 3, makeRGB(255, 55, 55));
        }
    }

    // Player dot + look direction tick
    int plX = ox + static_cast<int>(game.player().pos.x * cell);
    int plY = oy + static_cast<int>(game.player().pos.y * cell);
    fillRect(plX - 1, plY - 1, 3, 3, makeRGB(100, 255, 160));
    int lookX = plX + static_cast<int>(std::cos(game.player().angle) * 4.0f);
    int lookY = plY + static_cast<int>(std::sin(game.player().angle) * 4.0f);
    putPixel(lookX, lookY, makeRGB(255, 255, 255));
}

void Renderer::renderHud(const Game& game) {
    const Player& pl = game.player();
    const int y0 = VIEW_H;

    // Metallic Doom-style bottom status panel
    fillRect(0, y0, SCREEN_W, HUD_H, makeRGB(22, 26, 34));
    fillRect(0, y0, SCREEN_W, 2, makeRGB(60, 200, 235));
    fillRect(0, y0 + 2, SCREEN_W, 1, makeRGB(14, 18, 24));

    // Section 1: HEALTH
    fillRect(6, y0 + 5, 92, 28, makeRGB(14, 18, 24));
    drawRectOutline(6, y0 + 5, 92, 28, makeRGB(46, 56, 70));
    drawText(11, y0 + 8, "HEALTH", makeRGB(130, 150, 170), 1);
    uint32_t hpCol = pl.health > 60 ? makeRGB(80, 245, 145)
                   : (pl.health > 30 ? makeRGB(245, 200, 50) : makeRGB(255, 65, 65));
    drawText(54, y0 + 8, std::to_string(pl.health) + "%", hpCol, 1);
    fillRect(11, y0 + 20, 82, 8, makeRGB(24, 30, 38));
    fillRect(11, y0 + 20, (82 * std::clamp(pl.health, 0, 100)) / 100, 8, hpCol);

    // Section 2: ARMOR
    fillRect(104, y0 + 5, 92, 28, makeRGB(14, 18, 24));
    drawRectOutline(104, y0 + 5, 92, 28, makeRGB(46, 56, 70));
    drawText(109, y0 + 8, "ARMOR", makeRGB(130, 150, 170), 1);
    uint32_t armCol = makeRGB(65, 195, 255);
    drawText(152, y0 + 8, std::to_string(pl.armor) + "%", armCol, 1);
    fillRect(109, y0 + 20, 82, 8, makeRGB(24, 30, 38));
    fillRect(109, y0 + 20, (82 * std::clamp(pl.armor, 0, 100)) / 100, 8, armCol);

    // Section 3: WEAPON & AMMO
    fillRect(202, y0 + 5, 132, 28, makeRGB(14, 18, 24));
    drawRectOutline(202, y0 + 5, 132, 28, makeRGB(46, 56, 70));
    const char* wName = (pl.currentWeapon == WEAPON_PISTOL) ? "PULSE PISTOL"
                      : (pl.currentWeapon == WEAPON_SHOTGUN ? "SCATTERGUN" : "PLASMA RIFLE");
    drawText(208, y0 + 8, wName, makeRGB(220, 235, 245), 1);
    std::string ammoStr = (pl.currentWeapon == WEAPON_PISTOL) ? "INF"
                        : std::to_string(pl.currentWeapon == WEAPON_SHOTGUN ? pl.ammoShells : pl.ammoCells);
    drawText(296, y0 + 8, ammoStr, makeRGB(255, 210, 70), 1);

    // Weapon slots [1] [2] [3]
    for (int i = 0; i < WEAPON_COUNT; ++i) {
        int sx = 208 + i * 38;
        bool owned = pl.hasWeapon[static_cast<size_t>(i)];
        bool active = (static_cast<int>(pl.currentWeapon) == i);
        uint32_t bg = active ? makeRGB(32, 110, 145) : (owned ? makeRGB(28, 34, 44) : makeRGB(16, 18, 22));
        uint32_t fg = active ? makeRGB(255, 255, 255) : (owned ? makeRGB(150, 165, 185) : makeRGB(55, 62, 72));
        fillRect(sx, y0 + 19, 32, 11, bg);
        drawRectOutline(sx, y0 + 19, 32, 11, active ? makeRGB(90, 235, 255) : makeRGB(42, 50, 62));
        const char* tag = (i == 0) ? "1:P" : (i == 1 ? "2:S" : "3:L");
        drawText(sx + 7, y0 + 21, tag, fg, 1);
    }

    // Section 4: KEYS
    fillRect(340, y0 + 5, 52, 28, makeRGB(14, 18, 24));
    drawRectOutline(340, y0 + 5, 52, 28, makeRGB(46, 56, 70));
    drawText(348, y0 + 8, "KEYS", makeRGB(130, 150, 170), 1);
    // Cyan keycard slot
    fillRect(347, y0 + 19, 16, 10, pl.hasKeyCyan ? makeRGB(40, 230, 255) : makeRGB(24, 30, 38));
    drawRectOutline(347, y0 + 19, 16, 10, makeRGB(40, 150, 175));
    // Red keycard slot
    fillRect(369, y0 + 19, 16, 10, pl.hasKeyRed ? makeRGB(240, 50, 55) : makeRGB(24, 30, 38));
    drawRectOutline(369, y0 + 19, 16, 10, makeRGB(165, 45, 50));

    // Section 5: SECTOR & KILLS
    fillRect(398, y0 + 5, 76, 28, makeRGB(14, 18, 24));
    drawRectOutline(398, y0 + 5, 76, 28, makeRGB(46, 56, 70));
    drawText(404, y0 + 8, game.level().name, makeRGB(90, 230, 255), 1);
    std::string killsStr = "BOTS " + std::to_string(game.killsCount()) + "/" + std::to_string(game.totalEnemies());
    drawText(404, y0 + 20, killsStr, makeRGB(235, 195, 80), 1);
}

void Renderer::renderTitleMenu(const Game& game) {
    fillRectAlpha(0, 0, SCREEN_W, SCREEN_H, makeRGB(6, 10, 18), 0.62f);

    // Header banner
    fillRectAlpha(44, 24, SCREEN_W - 88, 62, makeRGB(10, 18, 30), 0.85f);
    drawRectOutline(44, 24, SCREEN_W - 88, 62, makeRGB(45, 225, 255));
    drawTextCentered(SCREEN_W / 2 + 2, 34, "NEON BREACH", makeRGB(16, 55, 80), 3);
    drawTextCentered(SCREEN_W / 2, 32, "NEON BREACH", makeRGB(80, 245, 255), 3);
    drawTextCentered(SCREEN_W / 2, 64, "AEGIS-7 ROBOT UPRISING // 2089", makeRGB(245, 185, 55), 1);

    // Menu buttons
    const char* items[2] = {"START MISSION", "QUIT TO DESKTOP"};
    for (int i = 0; i < 2; ++i) {
        int by = 108 + i * 32;
        bool sel = (game.menuSelection() == i);
        fillRectAlpha(140, by, 200, 24, sel ? makeRGB(24, 95, 128) : makeRGB(14, 20, 30), 0.90f);
        drawRectOutline(140, by, 200, 24, sel ? makeRGB(100, 250, 255) : makeRGB(50, 68, 86));
        std::string label = sel ? (std::string("> ") + items[i] + " <") : std::string(items[i]);
        drawTextCentered(SCREEN_W / 2, by + 8, label, sel ? makeRGB(255, 255, 255) : makeRGB(155, 175, 195), 1);
    }

    // Controls summary box
    fillRectAlpha(44, 182, SCREEN_W - 88, 72, makeRGB(10, 14, 22), 0.82f);
    drawRectOutline(44, 182, SCREEN_W - 88, 72, makeRGB(45, 65, 85));
    drawTextCentered(SCREEN_W / 2, 190, "CONTROLS", makeRGB(80, 235, 255), 1);
    drawTextCentered(SCREEN_W / 2, 204, "WASD: MOVE   SHIFT: SPRINT   MOUSE: AIM   LMB: FIRE", makeRGB(195, 210, 225), 1);
    drawTextCentered(SCREEN_W / 2, 218, "E / SPACE: DOORS & EXIT   1-3 / WHEEL: WEAPONS", makeRGB(195, 210, 225), 1);
    drawTextCentered(SCREEN_W / 2, 232, "M / TAB: RADAR   F11: FULLSCREEN   ESC: PAUSE", makeRGB(195, 210, 225), 1);
}

void Renderer::renderPauseOverlay(const Game& game) {
    fillRectAlpha(0, 0, SCREEN_W, SCREEN_H, makeRGB(6, 10, 18), 0.68f);
    fillRectAlpha(120, 56, 240, 150, makeRGB(12, 18, 28), 0.92f);
    drawRectOutline(120, 56, 240, 150, makeRGB(60, 220, 255));
    drawTextCentered(SCREEN_W / 2, 68, "PAUSED", makeRGB(90, 245, 255), 2);

    const char* opts[3] = {"RESUME", "RESTART SECTOR", "MAIN MENU"};
    for (int i = 0; i < 3; ++i) {
        int by = 102 + i * 30;
        bool sel = (game.menuSelection() == i);
        fillRect(145, by, 190, 22, sel ? makeRGB(28, 100, 130) : makeRGB(20, 26, 36));
        drawRectOutline(145, by, 190, 22, sel ? makeRGB(100, 250, 255) : makeRGB(52, 64, 80));
        drawTextCentered(SCREEN_W / 2, by + 7, opts[i], sel ? makeRGB(255, 255, 255) : makeRGB(165, 180, 200), 1);
    }
}

void Renderer::renderEndOverlay(const Game& game) {
    fillRectAlpha(0, 0, SCREEN_W, SCREEN_H, makeRGB(6, 10, 18), 0.76f);
    fillRectAlpha(76, 48, SCREEN_W - 152, 166, makeRGB(12, 18, 28), 0.92f);

    uint32_t borderCol = makeRGB(60, 235, 160);
    std::string title;
    std::string sub;
    std::string action;

    if (game.state() == GameState::LEVEL_COMPLETE) {
        borderCol = makeRGB(60, 240, 165);
        title = "SECTOR CLEARED";
        sub = game.level().name + " SECURED";
        action = "PRESS [ENTER] FOR SECTOR 02";
    } else if (game.state() == GameState::GAME_OVER) {
        borderCol = makeRGB(245, 55, 55);
        title = "SYSTEM FAILURE";
        sub = "AGENT TERMINATED IN " + game.level().name;
        action = "PRESS [ENTER] OR [R] TO RETRY";
    } else {
        borderCol = makeRGB(70, 235, 255);
        title = "MISSION COMPLETE";
        sub = "AEGIS-7 REACTOR CORE LIBERATED!";
        action = "PRESS [ENTER] TO PLAY AGAIN";
    }

    drawRectOutline(76, 48, SCREEN_W - 152, 166, borderCol);
    drawTextCentered(SCREEN_W / 2, 66, title, borderCol, 2);
    drawTextCentered(SCREEN_W / 2, 92, sub, makeRGB(220, 235, 245), 1);

    char timeBuf[64];
    int sec = static_cast<int>(game.levelTime());
    std::snprintf(timeBuf, sizeof(timeBuf), "TIME: %02d:%02d", sec / 60, sec % 60);
    drawTextCentered(SCREEN_W / 2, 118, timeBuf, makeRGB(185, 205, 225), 1);

    std::string stats = "ROBOTS DESTROYED: " + std::to_string(game.killsCount()) + " / " + std::to_string(game.totalEnemies());
    drawTextCentered(SCREEN_W / 2, 136, stats, makeRGB(245, 205, 75), 1);

    drawTextCentered(SCREEN_W / 2, 174, action, makeRGB(255, 255, 255), 1);
    drawTextCentered(SCREEN_W / 2, 192, "ESC: MAIN MENU", makeRGB(135, 155, 175), 1);
}

}  // namespace nb
