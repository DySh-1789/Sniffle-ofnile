#pragma once

#include <string>
#include <vector>

#include "core/types.hpp"

namespace nb {

enum class TileType : uint8_t {
    EMPTY = 0,
    WALL_PANEL = 1,
    WALL_SERVER = 2,
    WALL_REACTOR = 3,
    WALL_LAB = 4,
    DOOR_NORMAL = 5,
    DOOR_CYAN = 6,
    DOOR_RED = 7,
    EXIT = 8
};

struct DoorState {
    int tx = 0;
    int ty = 0;
    int requiredKey = 0;  // 0 = none, 1 = cyan, 2 = red
    float openAmount = 0.0f;  // 0.0 closed .. 1.0 fully open
    bool opening = false;
    bool closing = false;
    float holdTimer = 0.0f;
};

struct EnemySpawn {
    EnemyType type = ENEMY_WASP;
    Vec2 pos;
};

struct PickupSpawn {
    PickupType type = PickupType::MEDKIT;
    Vec2 pos;
};

struct Level {
    int index = 0;
    std::string name;
    std::string subtitle;
    int width = 0;
    int height = 0;
    std::vector<TileType> tiles;
    std::vector<uint8_t> explored;
    std::vector<DoorState> doors;
    Vec2 playerStart{2.5f, 2.5f};
    float playerStartAngle = 0.0f;
    std::vector<EnemySpawn> enemySpawns;
    std::vector<PickupSpawn> pickupSpawns;
    std::vector<Vec2> barrelSpawns;

    TileType tileAt(int x, int y) const;
    bool isWallTile(TileType t) const;
    bool isDoorTile(TileType t) const;
    bool isSolidAt(int x, int y) const;
    DoorState* findDoor(int x, int y);
    const DoorState* findDoor(int x, int y) const;
    TextureId textureForTile(TileType t) const;
    void markExplored(float worldX, float worldY, int radius = 4);
};

constexpr int TOTAL_LEVELS = 2;
Level buildLevel(int levelIndex);

}  // namespace nb
