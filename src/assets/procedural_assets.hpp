#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "core/types.hpp"

namespace nb {

struct Image {
    int width = 0;
    int height = 0;
    std::vector<uint32_t> pixels;  // ARGB32; alpha == 0 means transparent

    uint32_t sample(int x, int y) const {
        if (x < 0 || y < 0 || x >= width || y >= height) return 0;
        return pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)];
    }

    void setPixel(int x, int y, uint32_t color) {
        if (x < 0 || y < 0 || x >= width || y >= height) return;
        pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] = color;
    }
};

struct AssetBank {
    std::array<Image, TEX_COUNT> textures;
    std::array<Image, SPR_COUNT> sprites;
    std::array<Image, WEAPON_COUNT> weaponIdle;
    std::array<Image, WEAPON_COUNT> weaponFire;

    void generateAll();
};

}  // namespace nb
