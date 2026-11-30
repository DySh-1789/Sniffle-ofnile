#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace nb {

constexpr int SCREEN_W = 480;
constexpr int SCREEN_H = 270;
constexpr int HUD_H = 38;
constexpr int VIEW_H = SCREEN_H - HUD_H;  // 232
constexpr int TEX_SIZE = 64;
constexpr float PI = 3.14159265358979323846f;
constexpr float TWO_PI = 2.0f * PI;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}

    Vec2 operator+(const Vec2& o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(const Vec2& o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2& operator+=(const Vec2& o) {
        x += o.x;
        y += o.y;
        return *this;
    }
    Vec2& operator-=(const Vec2& o) {
        x -= o.x;
        y -= o.y;
        return *this;
    }

    float lenSq() const { return x * x + y * y; }
    float len() const { return std::sqrt(lenSq()); }
    Vec2 normalized() const {
        float l = len();
        return l > 1e-6f ? Vec2{x / l, y / l} : Vec2{0.0f, 0.0f};
    }
    static float dot(const Vec2& a, const Vec2& b) { return a.x * b.x + a.y * b.y; }
};

inline uint32_t makeRGB(int r, int g, int b) {
    r = std::clamp(r, 0, 255);
    g = std::clamp(g, 0, 255);
    b = std::clamp(b, 0, 255);
    return 0xFF000000u | (static_cast<uint32_t>(r) << 16) |
           (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
}

inline uint32_t makeARGB(int a, int r, int g, int b) {
    a = std::clamp(a, 0, 255);
    r = std::clamp(r, 0, 255);
    g = std::clamp(g, 0, 255);
    b = std::clamp(b, 0, 255);
    return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(r) << 16) |
           (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
}

inline uint32_t scaleRGB(uint32_t c, float rMul, float gMul, float bMul) {
    int r = static_cast<int>(((c >> 16) & 0xFF) * rMul);
    int g = static_cast<int>(((c >> 8) & 0xFF) * gMul);
    int b = static_cast<int>((c & 0xFF) * bMul);
    return makeRGB(r, g, b);
}

inline uint32_t blendRGB(uint32_t dst, uint32_t src, float alpha) {
    alpha = std::clamp(alpha, 0.0f, 1.0f);
    float inv = 1.0f - alpha;
    int r = static_cast<int>(((dst >> 16) & 0xFF) * inv + ((src >> 16) & 0xFF) * alpha);
    int g = static_cast<int>(((dst >> 8) & 0xFF) * inv + ((src >> 8) & 0xFF) * alpha);
    int b = static_cast<int>((dst & 0xFF) * inv + (src & 0xFF) * alpha);
    return makeRGB(r, g, b);
}

inline uint32_t addRGB(uint32_t a, int dr, int dg, int db) {
    int r = static_cast<int>((a >> 16) & 0xFF) + dr;
    int g = static_cast<int>((a >> 8) & 0xFF) + dg;
    int b = static_cast<int>(a & 0xFF) + db;
    return makeRGB(r, g, b);
}

enum class GameState {
    TITLE_MENU,
    PLAYING,
    PAUSED,
    LEVEL_COMPLETE,
    GAME_OVER,
    VICTORY
};

enum WeaponType : int {
    WEAPON_PISTOL = 0,
    WEAPON_SHOTGUN = 1,
    WEAPON_PLASMA = 2,
    WEAPON_COUNT = 3
};

enum EnemyType : int {
    ENEMY_WASP = 0,
    ENEMY_SENTINEL = 1,
    ENEMY_GOLIATH = 2
};

enum class EnemyState {
    IDLE,
    CHASE,
    WINDUP,
    PAIN,
    DEAD
};

enum class PickupType {
    MEDKIT,
    ARMOR,
    AMMO_SHELLS,
    AMMO_CELLS,
    WEAPON_SHOTGUN,
    WEAPON_PLASMA,
    KEY_CYAN,
    KEY_RED
};

enum TextureId : int {
    TEX_WALL_PANEL = 0,
    TEX_WALL_SERVER = 1,
    TEX_WALL_REACTOR = 2,
    TEX_WALL_LAB = 3,
    TEX_DOOR_NORMAL = 4,
    TEX_DOOR_CYAN = 5,
    TEX_DOOR_RED = 6,
    TEX_EXIT = 7,
    TEX_FLOOR = 8,
    TEX_CEILING = 9,
    TEX_COUNT = 10
};

enum SpriteId : int {
    SPR_WASP_IDLE = 0,
    SPR_WASP_ATTACK,
    SPR_WASP_DEAD,
    SPR_SENTINEL_WALK1,
    SPR_SENTINEL_WALK2,
    SPR_SENTINEL_ATTACK,
    SPR_SENTINEL_DEAD,
    SPR_GOLIATH_WALK1,
    SPR_GOLIATH_WALK2,
    SPR_GOLIATH_ATTACK,
    SPR_GOLIATH_DEAD,
    SPR_BARREL,
    SPR_BARREL_BROKEN,
    SPR_MEDKIT,
    SPR_ARMOR,
    SPR_SHELLS,
    SPR_CELLS,
    SPR_PICKUP_SHOTGUN,
    SPR_PICKUP_PLASMA,
    SPR_KEY_CYAN,
    SPR_KEY_RED,
    SPR_PROJ_LASER,
    SPR_PROJ_PLASMA_PLAYER,
    SPR_PROJ_PLASMA_HEAVY,
    SPR_EXPLOSION_1,
    SPR_EXPLOSION_2,
    SPR_COUNT
};

enum SfxId : int {
    SFX_PISTOL = 0,
    SFX_SHOTGUN,
    SFX_PLASMA,
    SFX_ROBOT_HIT,
    SFX_ROBOT_ALERT,
    SFX_ROBOT_SHOOT,
    SFX_EXPLOSION,
    SFX_DOOR,
    SFX_LOCKED,
    SFX_PICKUP,
    SFX_KEYCARD,
    SFX_PLAYER_HURT,
    SFX_MENU_MOVE,
    SFX_MENU_SELECT,
    SFX_LEVEL_CLEAR,
    SFX_COUNT
};

struct InputState {
    bool forward = false;
    bool backward = false;
    bool strafeLeft = false;
    bool strafeRight = false;
    bool turnLeft = false;
    bool turnRight = false;
    bool sprint = false;
    bool fireHeld = false;
    bool firePressed = false;
    bool usePressed = false;
    bool toggleMapPressed = false;
    bool pausePressed = false;
    bool menuUpPressed = false;
    bool menuDownPressed = false;
    bool menuConfirmPressed = false;
    bool restartPressed = false;
    int weaponSelect = 0;   // 1..3 or 0 for none
    int weaponCycle = 0;    // -1, 0, +1
    float mouseDX = 0.0f;   // Raw Input delta X
    float mouseDY = 0.0f;   // Raw Input delta Y
};

struct DynamicLight {
    Vec2 pos;
    float radius = 3.0f;
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float intensity = 1.0f;
    float ttl = 0.0f;
    float maxTtl = 0.0f;
};

}  // namespace nb
