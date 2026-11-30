#include "assets/procedural_assets.hpp"

#include <algorithm>
#include <cmath>

namespace nb {

namespace {

uint32_t hash2d(int x, int y, uint32_t seed) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + seed * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

Image makeImage(int w, int h, uint32_t clearColor = 0) {
    Image img;
    img.width = w;
    img.height = h;
    img.pixels.assign(static_cast<size_t>(w) * static_cast<size_t>(h), clearColor);
    return img;
}

void fillRect(Image& img, int x, int y, int w, int h, uint32_t c) {
    for (int py = y; py < y + h; ++py) {
        for (int px = x; px < x + w; ++px) {
            img.setPixel(px, py, c);
        }
    }
}

void drawRectOutline(Image& img, int x, int y, int w, int h, uint32_t c) {
    for (int px = x; px < x + w; ++px) {
        img.setPixel(px, y, c);
        img.setPixel(px, y + h - 1, c);
    }
    for (int py = y; py < y + h; ++py) {
        img.setPixel(x, py, c);
        img.setPixel(x + w - 1, py, c);
    }
}

void fillCircle(Image& img, float cx, float cy, float r, uint32_t c) {
    int x0 = static_cast<int>(std::floor(cx - r));
    int x1 = static_cast<int>(std::ceil(cx + r));
    int y0 = static_cast<int>(std::floor(cy - r));
    int y1 = static_cast<int>(std::ceil(cy + r));
    float r2 = r * r;
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float dx = (x + 0.5f) - cx;
            float dy = (y + 0.5f) - cy;
            if (dx * dx + dy * dy <= r2) {
                img.setPixel(x, y, c);
            }
        }
    }
}

void fillGlowCircle(Image& img, float cx, float cy, float r, uint32_t core, uint32_t edge) {
    int x0 = static_cast<int>(std::floor(cx - r));
    int x1 = static_cast<int>(std::ceil(cx + r));
    int y0 = static_cast<int>(std::floor(cy - r));
    int y1 = static_cast<int>(std::ceil(cy + r));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float dx = (x + 0.5f) - cx;
            float dy = (y + 0.5f) - cy;
            float d = std::sqrt(dx * dx + dy * dy) / r;
            if (d <= 1.0f) {
                uint32_t c = blendRGB(core, edge, d * d);
                img.setPixel(x, y, c);
            }
        }
    }
}

void fillBevelRect(Image& img, int x, int y, int w, int h, uint32_t base, uint32_t light, uint32_t dark) {
    fillRect(img, x, y, w, h, base);
    for (int px = x; px < x + w; ++px) {
        img.setPixel(px, y, light);
        img.setPixel(px, y + h - 1, dark);
    }
    for (int py = y; py < y + h; ++py) {
        img.setPixel(x, py, light);
        img.setPixel(x + w - 1, py, dark);
    }
}

void drawLine(Image& img, int x0, int y0, int x1, int y1, uint32_t c, int thickness = 1) {
    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    while (true) {
        fillRect(img, x0 - thickness / 2, y0 - thickness / 2, thickness, thickness, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void addMetalNoise(Image& img, uint32_t seed, int amplitude) {
    for (int y = 0; y < img.height; ++y) {
        for (int x = 0; x < img.width; ++x) {
            uint32_t c = img.sample(x, y);
            if ((c >> 24) == 0) continue;
            int n = static_cast<int>(hash2d(x, y, seed) % static_cast<uint32_t>(amplitude * 2 + 1)) - amplitude;
            img.setPixel(x, y, addRGB(c, n, n, n));
        }
    }
}

// ---------- WALL / FLOOR / CEILING TEXTURES (64x64) ----------

Image genWallPanel() {
    Image img = makeImage(TEX_SIZE, TEX_SIZE, makeRGB(56, 64, 74));
    // Vertical brushed steel panels
    fillBevelRect(img, 2, 2, 29, 44, makeRGB(68, 78, 90), makeRGB(98, 110, 124), makeRGB(38, 44, 52));
    fillBevelRect(img, 33, 2, 29, 44, makeRGB(64, 74, 86), makeRGB(94, 106, 120), makeRGB(36, 42, 50));

    // Recessed cyan tech slit
    fillRect(img, 8, 12, 17, 4, makeRGB(20, 30, 38));
    fillRect(img, 9, 13, 15, 2, makeRGB(40, 210, 235));
    fillRect(img, 39, 12, 17, 4, makeRGB(20, 30, 38));
    fillRect(img, 40, 13, 15, 2, makeRGB(40, 210, 235));

    // Rivets
    int rivets[][2] = {{5, 5}, {27, 5}, {5, 42}, {27, 42}, {36, 5}, {58, 5}, {36, 42}, {58, 42}};
    for (auto& rv : rivets) {
        fillRect(img, rv[0], rv[1], 2, 2, makeRGB(130, 144, 158));
        img.setPixel(rv[0] + 1, rv[1] + 1, makeRGB(32, 38, 44));
    }

    // Bottom hazard stripe
    fillRect(img, 0, 48, 64, 16, makeRGB(32, 36, 42));
    for (int y = 50; y < 58; ++y) {
        for (int x = 0; x < 64; ++x) {
            bool yellow = ((x + y) / 6) % 2 == 0;
            img.setPixel(x, y, yellow ? makeRGB(215, 170, 32) : makeRGB(28, 30, 34));
        }
    }
    fillRect(img, 0, 48, 64, 2, makeRGB(20, 24, 28));
    fillRect(img, 0, 58, 64, 6, makeRGB(46, 52, 60));
    addMetalNoise(img, 101, 6);
    return img;
}

Image genWallServer() {
    Image img = makeImage(TEX_SIZE, TEX_SIZE, makeRGB(24, 28, 36));
    fillBevelRect(img, 2, 2, 60, 60, makeRGB(30, 36, 46), makeRGB(60, 70, 84), makeRGB(16, 20, 26));
    // Rack bays
    for (int row = 0; row < 5; ++row) {
        int y = 6 + row * 11;
        fillBevelRect(img, 6, y, 52, 9, makeRGB(20, 24, 32), makeRGB(45, 52, 66), makeRGB(12, 14, 18));
        // Ventilation slots
        for (int vx = 10; vx < 34; vx += 3) {
            fillRect(img, vx, y + 2, 1, 5, makeRGB(10, 12, 16));
        }
        // Status LEDs
        for (int lx = 38; lx < 54; lx += 4) {
            uint32_t h = hash2d(lx, row, 202);
            uint32_t col = makeRGB(24, 40, 48);
            if ((h & 7u) < 3u) col = makeRGB(30, 240, 255);
            else if ((h & 7u) == 3u) col = makeRGB(60, 255, 120);
            else if ((h & 7u) == 4u) col = makeRGB(255, 160, 35);
            fillRect(img, lx, y + 3, 2, 3, col);
        }
    }
    addMetalNoise(img, 203, 4);
    return img;
}

Image genWallReactor() {
    Image img = makeImage(TEX_SIZE, TEX_SIZE, makeRGB(38, 42, 48));
    // Heavy steel pillars left & right
    fillBevelRect(img, 0, 0, 14, 64, makeRGB(56, 62, 72), makeRGB(84, 92, 104), makeRGB(28, 32, 38));
    fillBevelRect(img, 50, 0, 14, 64, makeRGB(56, 62, 72), makeRGB(84, 92, 104), makeRGB(28, 32, 38));
    // Central glowing plasma conduit
    fillRect(img, 14, 0, 36, 64, makeRGB(18, 22, 30));
    for (int y = 0; y < 64; ++y) {
        for (int x = 20; x < 44; ++x) {
            float d = std::abs((x + 0.5f) - 32.0f) / 12.0f;
            float pulse = 0.85f + 0.15f * std::sin(y * 0.35f);
            int r = static_cast<int>((40 + (1.0f - d) * 180) * pulse);
            int g = static_cast<int>((140 + (1.0f - d) * 115) * pulse);
            int b = static_cast<int>((210 + (1.0f - d) * 45) * pulse);
            img.setPixel(x, y, makeRGB(r, g, b));
        }
    }
    // Horizontal containment rings
    for (int y : {8, 28, 48}) {
        fillBevelRect(img, 14, y, 36, 6, makeRGB(70, 76, 86), makeRGB(110, 118, 130), makeRGB(30, 34, 40));
        fillRect(img, 29, y + 2, 6, 2, makeRGB(255, 140, 40));
    }
    addMetalNoise(img, 303, 5);
    return img;
}

Image genWallLab() {
    Image img = makeImage(TEX_SIZE, TEX_SIZE, makeRGB(122, 132, 144));
    fillBevelRect(img, 2, 2, 60, 42, makeRGB(134, 144, 156), makeRGB(172, 182, 194), makeRGB(84, 92, 104));
    // Futuristic blue stripe
    fillRect(img, 2, 20, 60, 6, makeRGB(26, 116, 188));
    fillRect(img, 2, 22, 60, 2, makeRGB(90, 210, 255));
    // Lower dark trim
    fillBevelRect(img, 0, 46, 64, 18, makeRGB(56, 64, 74), makeRGB(80, 90, 102), makeRGB(30, 36, 44));
    addMetalNoise(img, 404, 5);
    return img;
}

Image genDoor(uint32_t accent, uint32_t accentBright) {
    Image img = makeImage(TEX_SIZE, TEX_SIZE, makeRGB(46, 52, 60));
    // Outer frame
    fillBevelRect(img, 0, 0, 64, 64, makeRGB(58, 66, 76), makeRGB(88, 98, 112), makeRGB(28, 34, 40));
    // Inner blast panels
    fillBevelRect(img, 5, 4, 25, 56, makeRGB(76, 84, 96), makeRGB(110, 120, 134), makeRGB(40, 46, 54));
    fillBevelRect(img, 34, 4, 25, 56, makeRGB(76, 84, 96), makeRGB(110, 120, 134), makeRGB(40, 46, 54));
    // Seam down middle
    fillRect(img, 30, 0, 4, 64, makeRGB(20, 24, 30));
    // Accent stripes top and bottom
    fillRect(img, 8, 8, 19, 6, accent);
    fillRect(img, 37, 8, 19, 6, accent);
    fillRect(img, 8, 50, 19, 6, accent);
    fillRect(img, 37, 50, 19, 6, accent);
    // Glowing lock core in center
    fillBevelRect(img, 22, 24, 20, 16, makeRGB(28, 34, 42), makeRGB(60, 68, 80), makeRGB(14, 18, 22));
    fillRect(img, 25, 27, 14, 10, accent);
    fillRect(img, 28, 29, 8, 6, accentBright);
    addMetalNoise(img, 505, 4);
    return img;
}

Image genExitWall() {
    Image img = makeImage(TEX_SIZE, TEX_SIZE, makeRGB(44, 52, 58));
    fillBevelRect(img, 2, 2, 60, 60, makeRGB(54, 62, 70), makeRGB(86, 98, 110), makeRGB(28, 34, 40));
    // Bright green exit header panel
    fillRect(img, 8, 8, 48, 16, makeRGB(16, 40, 26));
    drawRectOutline(img, 8, 8, 48, 16, makeRGB(60, 255, 130));
    // Crisp pixel letters "EXIT"
    uint32_t g = makeRGB(110, 255, 155);
    // E
    fillRect(img, 14, 12, 2, 8, g);
    fillRect(img, 14, 12, 6, 2, g);
    fillRect(img, 14, 15, 5, 2, g);
    fillRect(img, 14, 18, 6, 2, g);
    // X
    drawLine(img, 24, 12, 30, 19, g, 2);
    drawLine(img, 30, 12, 24, 19, g, 2);
    // I
    fillRect(img, 34, 12, 6, 2, g);
    fillRect(img, 36, 12, 2, 8, g);
    fillRect(img, 34, 18, 6, 2, g);
    // T
    fillRect(img, 43, 12, 8, 2, g);
    fillRect(img, 46, 12, 2, 8, g);

    // Airlock switch console
    fillBevelRect(img, 18, 30, 28, 24, makeRGB(30, 38, 46), makeRGB(64, 76, 88), makeRGB(16, 20, 24));
    fillGlowCircle(img, 32.0f, 42.0f, 7.5f, makeRGB(180, 255, 200), makeRGB(20, 180, 80));
    addMetalNoise(img, 606, 4);
    return img;
}

Image genFloor() {
    Image img = makeImage(TEX_SIZE, TEX_SIZE, makeRGB(36, 40, 48));
    // 2x2 metal deck tiles
    for (int ty = 0; ty < 2; ++ty) {
        for (int tx = 0; tx < 2; ++tx) {
            int ox = tx * 32;
            int oy = ty * 32;
            fillBevelRect(img, ox + 1, oy + 1, 30, 30, makeRGB(44, 48, 56), makeRGB(60, 66, 76), makeRGB(26, 30, 36));
            // Tread pattern
            for (int y = oy + 5; y < oy + 27; y += 6) {
                for (int x = ox + 5; x < ox + 27; x += 6) {
                    fillRect(img, x, y, 3, 2, makeRGB(54, 60, 70));
                    img.setPixel(x + 2, y + 1, makeRGB(30, 34, 40));
                }
            }
        }
    }
    addMetalNoise(img, 707, 4);
    return img;
}

Image genCeiling() {
    Image img = makeImage(TEX_SIZE, TEX_SIZE, makeRGB(22, 26, 34));
    fillBevelRect(img, 2, 2, 60, 60, makeRGB(28, 32, 42), makeRGB(42, 48, 60), makeRGB(16, 18, 24));
    // Recessed ceiling light panel in middle
    fillRect(img, 20, 20, 24, 24, makeRGB(18, 24, 30));
    fillRect(img, 23, 23, 18, 18, makeRGB(115, 165, 190));
    fillRect(img, 26, 26, 12, 12, makeRGB(185, 235, 255));
    addMetalNoise(img, 808, 3);
    return img;
}

// ---------- ROBOT SPRITES (64x64) ----------

Image genWasp(bool attacking, bool dead) {
    Image img = makeImage(64, 64, 0);
    if (dead) {
        // Crashed smoking drone wreckage on floor
        fillRect(img, 14, 48, 36, 8, makeRGB(44, 48, 56));
        fillBevelRect(img, 18, 44, 26, 10, makeRGB(68, 74, 86), makeRGB(96, 104, 118), makeRGB(30, 34, 40));
        fillRect(img, 26, 46, 10, 4, makeRGB(90, 28, 28));
        fillRect(img, 12, 52, 8, 3, makeRGB(190, 140, 30));
        fillRect(img, 44, 51, 9, 4, makeRGB(60, 66, 76));
        fillGlowCircle(img, 36.0f, 45.0f, 4.0f, makeRGB(255, 170, 50), makeRGB(120, 40, 10));
        addMetalNoise(img, 901, 6);
        return img;
    }

    // Hovering scout drone (upper-mid body)
    // Wing thrusters
    fillBevelRect(img, 6, 18, 14, 14, makeRGB(66, 74, 88), makeRGB(108, 120, 138), makeRGB(32, 36, 44));
    fillBevelRect(img, 44, 18, 14, 14, makeRGB(66, 74, 88), makeRGB(108, 120, 138), makeRGB(32, 36, 44));
    // Thruster blue glow underneath wings
    fillGlowCircle(img, 13.0f, 34.0f, 4.5f, makeRGB(180, 250, 255), makeRGB(20, 140, 220));
    fillGlowCircle(img, 51.0f, 34.0f, 4.5f, makeRGB(180, 250, 255), makeRGB(20, 140, 220));

    // Main spherical/armored chassis
    fillCircle(img, 32.0f, 26.0f, 15.0f, makeRGB(54, 62, 74));
    fillCircle(img, 32.0f, 25.0f, 13.0f, makeRGB(84, 96, 112));
    // Hazard yellow crown stripe
    fillRect(img, 24, 13, 16, 4, makeRGB(230, 180, 32));
    // Antennae
    drawLine(img, 24, 13, 20, 6, makeRGB(160, 175, 190), 2);
    drawLine(img, 40, 13, 44, 6, makeRGB(160, 175, 190), 2);
    // Dark faceplate
    fillRect(img, 21, 20, 22, 11, makeRGB(20, 24, 30));
    // Glowing red optic eye
    if (attacking) {
        fillGlowCircle(img, 32.0f, 25.5f, 7.5f, makeRGB(255, 245, 180), makeRGB(255, 40, 30));
    } else {
        fillGlowCircle(img, 32.0f, 25.5f, 4.8f, makeRGB(255, 120, 90), makeRGB(210, 20, 20));
    }
    // Underslung laser cannon
    fillBevelRect(img, 28, 37, 8, 9, makeRGB(46, 52, 62), makeRGB(80, 88, 100), makeRGB(22, 26, 32));
    if (attacking) {
        fillGlowCircle(img, 32.0f, 46.0f, 5.0f, makeRGB(255, 255, 220), makeRGB(255, 60, 30));
    }
    addMetalNoise(img, 902, 5);
    return img;
}

Image genSentinel(int frame, bool attacking, bool dead) {
    Image img = makeImage(64, 64, 0);
    if (dead) {
        // Fallen patrol mech
        fillBevelRect(img, 10, 46, 44, 12, makeRGB(70, 78, 90), makeRGB(102, 112, 126), makeRGB(30, 36, 44));
        fillRect(img, 18, 49, 14, 5, makeRGB(26, 30, 38));
        fillRect(img, 20, 50, 8, 2, makeRGB(110, 30, 30));
        fillRect(img, 36, 44, 14, 8, makeRGB(190, 95, 28));
        fillGlowCircle(img, 42.0f, 46.0f, 4.5f, makeRGB(255, 200, 70), makeRGB(180, 50, 15));
        addMetalNoise(img, 903, 6);
        return img;
    }

    int legShift = (frame == 1) ? 2 : -2;
    // Legs
    fillBevelRect(img, 20, 39 + (legShift > 0 ? 1 : 0), 9, 21, makeRGB(56, 64, 76), makeRGB(90, 100, 114), makeRGB(28, 32, 38));
    fillBevelRect(img, 35, 39 + (legShift < 0 ? 1 : 0), 9, 21, makeRGB(56, 64, 76), makeRGB(90, 100, 114), makeRGB(28, 32, 38));
    // Feet
    fillRect(img, 18, 57, 12, 4, makeRGB(40, 46, 54));
    fillRect(img, 34, 57, 12, 4, makeRGB(40, 46, 54));

    // Armored torso (steel + tactical orange accents)
    fillBevelRect(img, 17, 19, 30, 22, makeRGB(84, 94, 108), makeRGB(128, 140, 156), makeRGB(42, 48, 56));
    fillRect(img, 21, 22, 22, 6, makeRGB(210, 105, 28));
    // Chest energy vent
    fillRect(img, 25, 30, 14, 6, makeRGB(22, 28, 36));
    fillRect(img, 27, 32, 10, 2, attacking ? makeRGB(255, 90, 50) : makeRGB(60, 215, 255));

    // Shoulder pads & weapon arms
    fillBevelRect(img, 8, 19, 10, 11, makeRGB(205, 100, 26), makeRGB(240, 145, 65), makeRGB(120, 52, 14));
    fillBevelRect(img, 46, 19, 10, 11, makeRGB(205, 100, 26), makeRGB(240, 145, 65), makeRGB(120, 52, 14));
    // Arms / blaster barrels
    fillBevelRect(img, 9, 30, 8, 14, makeRGB(54, 60, 70), makeRGB(86, 94, 106), makeRGB(24, 28, 34));
    fillBevelRect(img, 47, 30, 8, 14, makeRGB(54, 60, 70), makeRGB(86, 94, 106), makeRGB(24, 28, 34));

    if (attacking) {
        fillGlowCircle(img, 13.0f, 43.0f, 6.0f, makeRGB(255, 250, 200), makeRGB(255, 65, 30));
        fillGlowCircle(img, 51.0f, 43.0f, 6.0f, makeRGB(255, 250, 200), makeRGB(255, 65, 30));
    }

    // Head + red tactical visor
    fillBevelRect(img, 23, 7, 18, 12, makeRGB(96, 106, 120), makeRGB(140, 152, 168), makeRGB(46, 52, 62));
    fillRect(img, 25, 11, 14, 4, makeRGB(20, 16, 18));
    uint32_t visor = attacking ? makeRGB(255, 230, 120) : makeRGB(255, 45, 45);
    fillRect(img, 26, 12, 12, 2, visor);

    addMetalNoise(img, 904, 5);
    return img;
}

Image genGoliath(int frame, bool attacking, bool dead) {
    Image img = makeImage(64, 64, 0);
    if (dead) {
        // Massive shattered chassis
        fillBevelRect(img, 6, 42, 52, 18, makeRGB(72, 44, 48), makeRGB(115, 70, 74), makeRGB(32, 20, 24));
        fillRect(img, 14, 46, 36, 8, makeRGB(38, 42, 48));
        fillGlowCircle(img, 26.0f, 46.0f, 6.0f, makeRGB(255, 190, 60), makeRGB(200, 40, 10));
        fillGlowCircle(img, 44.0f, 50.0f, 4.5f, makeRGB(255, 130, 40), makeRGB(140, 20, 10));
        addMetalNoise(img, 905, 6);
        return img;
    }

    int stomp = (frame == 1) ? 1 : 0;
    // Heavy armored legs
    fillBevelRect(img, 14, 38 + stomp, 14, 24 - stomp, makeRGB(54, 58, 66), makeRGB(88, 94, 104), makeRGB(26, 28, 34));
    fillBevelRect(img, 36, 38 + (1 - stomp), 14, 24 - (1 - stomp), makeRGB(54, 58, 66), makeRGB(88, 94, 104), makeRGB(26, 28, 34));
    fillRect(img, 12, 58, 17, 5, makeRGB(34, 38, 44));
    fillRect(img, 35, 58, 17, 5, makeRGB(34, 38, 44));

    // Massive crimson/gunmetal hull
    fillBevelRect(img, 11, 12, 42, 28, makeRGB(128, 38, 44), makeRGB(185, 64, 70), makeRGB(68, 18, 22));
    fillBevelRect(img, 16, 16, 32, 20, makeRGB(58, 64, 74), makeRGB(92, 100, 112), makeRGB(28, 32, 38));

    // Glowing reactor core in chest
    fillGlowCircle(img, 32.0f, 26.0f, attacking ? 8.5f : 6.5f,
                   attacking ? makeRGB(255, 255, 200) : makeRGB(255, 170, 50),
                   makeRGB(235, 50, 20));

    // Huge shoulder missile/plasma pods
    fillBevelRect(img, 2, 11, 11, 24, makeRGB(142, 44, 50), makeRGB(198, 74, 80), makeRGB(70, 20, 24));
    fillBevelRect(img, 51, 11, 11, 24, makeRGB(142, 44, 50), makeRGB(198, 74, 80), makeRGB(70, 20, 24));
    // Twin plasma cannons
    fillBevelRect(img, 3, 30, 9, 14, makeRGB(38, 42, 50), makeRGB(72, 80, 92), makeRGB(18, 20, 26));
    fillBevelRect(img, 52, 30, 9, 14, makeRGB(38, 42, 50), makeRGB(72, 80, 92), makeRGB(18, 20, 26));

    if (attacking) {
        fillGlowCircle(img, 7.5f, 43.0f, 7.0f, makeRGB(255, 255, 220), makeRGB(255, 110, 20));
        fillGlowCircle(img, 56.5f, 43.0f, 7.0f, makeRGB(255, 255, 220), makeRGB(255, 110, 20));
    }

    // Armored head dome
    fillBevelRect(img, 22, 3, 20, 11, makeRGB(78, 84, 96), makeRGB(116, 126, 140), makeRGB(36, 40, 48));
    fillRect(img, 25, 7, 14, 4, makeRGB(20, 14, 14));
    fillRect(img, 26, 8, 4, 2, makeRGB(255, 60, 40));
    fillRect(img, 34, 8, 4, 2, makeRGB(255, 60, 40));

    addMetalNoise(img, 906, 5);
    return img;
}

// ---------- PROPS, PICKUPS & PROJECTILES (48x48) ----------

Image genBarrel(bool broken) {
    Image img = makeImage(48, 48, 0);
    if (broken) {
        fillRect(img, 10, 38, 28, 7, makeRGB(56, 36, 30));
        fillRect(img, 14, 34, 18, 6, makeRGB(90, 46, 32));
        fillGlowCircle(img, 24.0f, 38.0f, 5.0f, makeRGB(255, 150, 40), makeRGB(140, 35, 10));
        return img;
    }
    fillBevelRect(img, 13, 14, 22, 31, makeRGB(180, 46, 36), makeRGB(230, 88, 70), makeRGB(100, 22, 18));
    // Steel ribs
    fillRect(img, 12, 15, 24, 3, makeRGB(70, 76, 86));
    fillRect(img, 12, 28, 24, 3, makeRGB(70, 76, 86));
    fillRect(img, 12, 42, 24, 3, makeRGB(70, 76, 86));
    // Hazard bio/fuel diamond
    fillRect(img, 20, 20, 8, 7, makeRGB(240, 200, 40));
    fillRect(img, 22, 22, 4, 3, makeRGB(28, 24, 20));
    addMetalNoise(img, 910, 5);
    return img;
}

Image genMedkit() {
    Image img = makeImage(48, 48, 0);
    fillBevelRect(img, 10, 22, 28, 21, makeRGB(220, 228, 236), makeRGB(250, 252, 255), makeRGB(120, 132, 146));
    fillRect(img, 18, 18, 12, 4, makeRGB(110, 122, 136));
    // Bright green/red medical cross
    fillRect(img, 21, 26, 6, 13, makeRGB(30, 210, 110));
    fillRect(img, 17, 30, 14, 5, makeRGB(30, 210, 110));
    return img;
}

Image genArmor() {
    Image img = makeImage(48, 48, 0);
    fillBevelRect(img, 12, 18, 24, 24, makeRGB(34, 135, 215), makeRGB(95, 205, 255), makeRGB(18, 68, 125));
    fillBevelRect(img, 16, 22, 16, 14, makeRGB(54, 180, 245), makeRGB(150, 235, 255), makeRGB(24, 92, 156));
    fillRect(img, 21, 26, 6, 6, makeRGB(220, 250, 255));
    return img;
}

Image genAmmoShells() {
    Image img = makeImage(48, 48, 0);
    fillBevelRect(img, 11, 27, 26, 16, makeRGB(92, 82, 52), makeRGB(134, 122, 78), makeRGB(48, 42, 26));
    for (int i = 0; i < 4; ++i) {
        int x = 14 + i * 5;
        fillRect(img, x, 22, 4, 8, makeRGB(220, 56, 40));
        fillRect(img, x, 30, 4, 3, makeRGB(225, 190, 60));
    }
    return img;
}

Image genAmmoCells() {
    Image img = makeImage(48, 48, 0);
    fillBevelRect(img, 13, 21, 22, 22, makeRGB(52, 62, 74), makeRGB(92, 106, 124), makeRGB(26, 32, 40));
    fillRect(img, 17, 25, 14, 14, makeRGB(22, 54, 72));
    fillRect(img, 19, 27, 10, 10, makeRGB(50, 235, 255));
    fillRect(img, 22, 29, 4, 6, makeRGB(220, 255, 255));
    return img;
}

Image genPickupShotgun() {
    Image img = makeImage(48, 48, 0);
    fillBevelRect(img, 6, 28, 36, 7, makeRGB(76, 84, 96), makeRGB(120, 132, 146), makeRGB(36, 42, 50));
    fillRect(img, 14, 34, 14, 5, makeRGB(195, 110, 36));
    fillRect(img, 8, 35, 7, 7, makeRGB(54, 60, 68));
    fillRect(img, 26, 26, 16, 3, makeRGB(150, 162, 176));
    return img;
}

Image genPickupPlasma() {
    Image img = makeImage(48, 48, 0);
    fillBevelRect(img, 6, 25, 36, 11, makeRGB(60, 72, 92), makeRGB(108, 124, 152), makeRGB(28, 36, 48));
    fillRect(img, 16, 28, 18, 4, makeRGB(45, 235, 255));
    fillRect(img, 18, 29, 14, 2, makeRGB(210, 255, 255));
    fillRect(img, 8, 36, 8, 6, makeRGB(44, 52, 64));
    return img;
}

Image genKeycard(uint32_t mainCol, uint32_t glowCol) {
    Image img = makeImage(48, 48, 0);
    fillGlowCircle(img, 24.0f, 29.0f, 15.0f, glowCol, makeRGB(10, 20, 30));
    // Clear outer dark halo softly by redrawing crisp card
    img = makeImage(48, 48, 0);
    fillBevelRect(img, 11, 20, 26, 18, mainCol, glowCol, scaleRGB(mainCol, 0.5f, 0.5f, 0.5f));
    fillRect(img, 11, 24, 26, 3, makeRGB(20, 26, 34));
    fillRect(img, 14, 30, 8, 5, makeRGB(235, 215, 95));
    fillRect(img, 25, 30, 9, 2, glowCol);
    fillRect(img, 25, 33, 6, 2, glowCol);
    return img;
}

Image genProjectile(uint32_t core, uint32_t mid, uint32_t outer, float radius) {
    Image img = makeImage(32, 32, 0);
    fillGlowCircle(img, 16.0f, 16.0f, radius, mid, outer);
    fillGlowCircle(img, 16.0f, 16.0f, radius * 0.52f, core, mid);
    return img;
}

Image genExplosion(int stage) {
    Image img = makeImage(64, 64, 0);
    float r = stage == 1 ? 20.0f : 28.0f;
    fillGlowCircle(img, 32.0f, 32.0f, r, makeRGB(255, 220, 90), makeRGB(210, 45, 10));
    fillGlowCircle(img, 32.0f, 32.0f, r * 0.55f, makeRGB(255, 255, 235), makeRGB(255, 140, 30));
    // Debris sparks
    for (int i = 0; i < 12; ++i) {
        float ang = i * (TWO_PI / 12.0f) + stage * 0.3f;
        float dist = r * (0.65f + 0.3f * ((i % 3) * 0.5f));
        fillCircle(img, 32.0f + std::cos(ang) * dist, 32.0f + std::sin(ang) * dist, 2.5f, makeRGB(255, 190, 60));
    }
    return img;
}

// ---------- FIRST-PERSON WEAPON VIEWMODELS (160x110) ----------

Image genWeaponPistol(bool firing) {
    Image img = makeImage(160, 110, 0);
    if (firing) {
        // Bright cyan-yellow muzzle flash behind barrel
        fillGlowCircle(img, 80.0f, 26.0f, 24.0f, makeRGB(255, 255, 220), makeRGB(40, 210, 255));
        drawLine(img, 80, 2, 80, 48, makeRGB(255, 255, 255), 3);
        drawLine(img, 54, 26, 106, 26, makeRGB(180, 250, 255), 3);
    }
    int recoil = firing ? 8 : 0;
    // Barrel / slide
    fillBevelRect(img, 67, 34 + recoil, 26, 42, makeRGB(76, 86, 98), makeRGB(124, 138, 154), makeRGB(36, 42, 50));
    // Top rail & glowing cyan sights
    fillRect(img, 73, 30 + recoil, 14, 28, makeRGB(50, 58, 68));
    fillRect(img, 78, 31 + recoil, 4, 4, makeRGB(60, 245, 255));
    fillRect(img, 69, 44 + recoil, 3, 18, makeRGB(40, 215, 245));
    fillRect(img, 88, 44 + recoil, 3, 18, makeRGB(40, 215, 245));
    // Lower receiver & grip
    fillBevelRect(img, 64, 72 + recoil, 32, 38, makeRGB(46, 52, 62), makeRGB(78, 86, 98), makeRGB(22, 26, 32));
    // Tactical glove holding grip
    fillBevelRect(img, 56, 84 + recoil, 48, 26, makeRGB(34, 38, 46), makeRGB(60, 66, 78), makeRGB(18, 20, 26));
    addMetalNoise(img, 950, 4);
    return img;
}

Image genWeaponShotgun(bool firing) {
    Image img = makeImage(160, 110, 0);
    if (firing) {
        fillGlowCircle(img, 80.0f, 22.0f, 30.0f, makeRGB(255, 250, 210), makeRGB(255, 115, 25));
        drawLine(img, 50, 18, 110, 26, makeRGB(255, 230, 140), 4);
        drawLine(img, 52, 28, 108, 16, makeRGB(255, 230, 140), 4);
    }
    int recoil = firing ? 10 : 0;
    // Twin heavy barrels
    fillBevelRect(img, 61, 28 + recoil, 17, 46, makeRGB(66, 74, 86), makeRGB(116, 128, 144), makeRGB(30, 34, 42));
    fillBevelRect(img, 82, 28 + recoil, 17, 46, makeRGB(66, 74, 86), makeRGB(116, 128, 144), makeRGB(30, 34, 42));
    // Barrel vents
    fillRect(img, 65, 26 + recoil, 9, 4, makeRGB(18, 20, 24));
    fillRect(img, 86, 26 + recoil, 9, 4, makeRGB(18, 20, 24));
    // Center sight ridge
    fillRect(img, 78, 30 + recoil, 4, 44, makeRGB(38, 44, 52));
    fillRect(img, 79, 31 + recoil, 2, 5, makeRGB(255, 160, 40));
    // Industrial orange pump grip & heavy receiver
    fillBevelRect(img, 55, 64 + recoil, 50, 46, makeRGB(185, 92, 28), makeRGB(235, 138, 62), makeRGB(96, 44, 14));
    fillBevelRect(img, 62, 72 + recoil, 36, 38, makeRGB(54, 60, 70), makeRGB(88, 96, 110), makeRGB(26, 30, 36));
    addMetalNoise(img, 951, 5);
    return img;
}

Image genWeaponPlasma(bool firing) {
    Image img = makeImage(160, 110, 0);
    if (firing) {
        fillGlowCircle(img, 80.0f, 24.0f, 28.0f, makeRGB(240, 255, 255), makeRGB(30, 170, 255));
    }
    int recoil = firing ? 6 : 0;
    // Left and right magnetic rails
    fillBevelRect(img, 50, 34 + recoil, 18, 52, makeRGB(64, 74, 92), makeRGB(110, 126, 152), makeRGB(28, 34, 44));
    fillBevelRect(img, 92, 34 + recoil, 18, 52, makeRGB(64, 74, 92), makeRGB(110, 126, 152), makeRGB(28, 34, 44));
    // Glowing plasma core chamber between rails
    fillRect(img, 68, 38 + recoil, 24, 44, makeRGB(16, 34, 54));
    for (int y = 40 + recoil; y < 80 + recoil; y += 6) {
        uint32_t col = firing ? makeRGB(185, 255, 255) : makeRGB(45, 220, 255);
        fillRect(img, 70, y, 20, 3, col);
    }
    // Lower housing
    fillBevelRect(img, 46, 76 + recoil, 68, 34, makeRGB(48, 58, 74), makeRGB(84, 98, 122), makeRGB(22, 28, 36));
    fillRect(img, 66, 84 + recoil, 28, 8, makeRGB(18, 26, 36));
    fillRect(img, 69, 86 + recoil, 22, 4, firing ? makeRGB(255, 255, 255) : makeRGB(60, 240, 255));
    addMetalNoise(img, 952, 4);
    return img;
}

}  // namespace

void AssetBank::generateAll() {
    textures[TEX_WALL_PANEL] = genWallPanel();
    textures[TEX_WALL_SERVER] = genWallServer();
    textures[TEX_WALL_REACTOR] = genWallReactor();
    textures[TEX_WALL_LAB] = genWallLab();
    textures[TEX_DOOR_NORMAL] = genDoor(makeRGB(215, 165, 30), makeRGB(255, 230, 110));
    textures[TEX_DOOR_CYAN] = genDoor(makeRGB(25, 175, 215), makeRGB(140, 250, 255));
    textures[TEX_DOOR_RED] = genDoor(makeRGB(205, 38, 42), makeRGB(255, 125, 120));
    textures[TEX_EXIT] = genExitWall();
    textures[TEX_FLOOR] = genFloor();
    textures[TEX_CEILING] = genCeiling();

    sprites[SPR_WASP_IDLE] = genWasp(false, false);
    sprites[SPR_WASP_ATTACK] = genWasp(true, false);
    sprites[SPR_WASP_DEAD] = genWasp(false, true);

    sprites[SPR_SENTINEL_WALK1] = genSentinel(0, false, false);
    sprites[SPR_SENTINEL_WALK2] = genSentinel(1, false, false);
    sprites[SPR_SENTINEL_ATTACK] = genSentinel(0, true, false);
    sprites[SPR_SENTINEL_DEAD] = genSentinel(0, false, true);

    sprites[SPR_GOLIATH_WALK1] = genGoliath(0, false, false);
    sprites[SPR_GOLIATH_WALK2] = genGoliath(1, false, false);
    sprites[SPR_GOLIATH_ATTACK] = genGoliath(0, true, false);
    sprites[SPR_GOLIATH_DEAD] = genGoliath(0, false, true);

    sprites[SPR_BARREL] = genBarrel(false);
    sprites[SPR_BARREL_BROKEN] = genBarrel(true);
    sprites[SPR_MEDKIT] = genMedkit();
    sprites[SPR_ARMOR] = genArmor();
    sprites[SPR_SHELLS] = genAmmoShells();
    sprites[SPR_CELLS] = genAmmoCells();
    sprites[SPR_PICKUP_SHOTGUN] = genPickupShotgun();
    sprites[SPR_PICKUP_PLASMA] = genPickupPlasma();
    sprites[SPR_KEY_CYAN] = genKeycard(makeRGB(26, 185, 225), makeRGB(145, 250, 255));
    sprites[SPR_KEY_RED] = genKeycard(makeRGB(215, 42, 48), makeRGB(255, 145, 140));

    sprites[SPR_PROJ_LASER] = genProjectile(makeRGB(255, 255, 220), makeRGB(255, 70, 45), makeRGB(190, 15, 15), 8.0f);
    sprites[SPR_PROJ_PLASMA_PLAYER] = genProjectile(makeRGB(240, 255, 255), makeRGB(50, 220, 255), makeRGB(20, 80, 200), 10.0f);
    sprites[SPR_PROJ_PLASMA_HEAVY] = genProjectile(makeRGB(255, 250, 210), makeRGB(255, 130, 30), makeRGB(190, 30, 15), 12.0f);
    sprites[SPR_EXPLOSION_1] = genExplosion(1);
    sprites[SPR_EXPLOSION_2] = genExplosion(2);

    weaponIdle[WEAPON_PISTOL] = genWeaponPistol(false);
    weaponFire[WEAPON_PISTOL] = genWeaponPistol(true);
    weaponIdle[WEAPON_SHOTGUN] = genWeaponShotgun(false);
    weaponFire[WEAPON_SHOTGUN] = genWeaponShotgun(true);
    weaponIdle[WEAPON_PLASMA] = genWeaponPlasma(false);
    weaponFire[WEAPON_PLASMA] = genWeaponPlasma(true);
}

}  // namespace nb
