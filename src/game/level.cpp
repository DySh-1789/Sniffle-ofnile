#include "game/level.hpp"

#include <cmath>

namespace nb {

namespace {

Level parseAsciiLevel(int idx, const std::string& name, const std::string& subtitle,
                      const std::vector<std::string>& rows, float startAngle) {
    Level lvl;
    lvl.index = idx;
    lvl.name = name;
    lvl.subtitle = subtitle;
    lvl.height = static_cast<int>(rows.size());
    lvl.width = rows.empty() ? 0 : static_cast<int>(rows[0].size());
    lvl.tiles.assign(static_cast<size_t>(lvl.width * lvl.height), TileType::EMPTY);
    lvl.explored.assign(static_cast<size_t>(lvl.width * lvl.height), 0);
    lvl.playerStartAngle = startAngle;

    for (int y = 0; y < lvl.height; ++y) {
        for (int x = 0; x < lvl.width; ++x) {
            char ch = (x < static_cast<int>(rows[y].size())) ? rows[y][x] : '#';
            Vec2 center{x + 0.5f, y + 0.5f};
            TileType tile = TileType::EMPTY;

            switch (ch) {
                case '#': tile = TileType::WALL_PANEL; break;
                case 'S': tile = TileType::WALL_SERVER; break;
                case 'R': tile = TileType::WALL_REACTOR; break;
                case 'L': tile = TileType::WALL_LAB; break;
                case 'X': tile = TileType::EXIT; break;
                case 'D':
                    tile = TileType::DOOR_NORMAL;
                    lvl.doors.push_back({x, y, 0, 0.0f, false, false, 0.0f});
                    break;
                case 'C':
                    tile = TileType::DOOR_CYAN;
                    lvl.doors.push_back({x, y, 1, 0.0f, false, false, 0.0f});
                    break;
                case 'K':
                    tile = TileType::DOOR_RED;
                    lvl.doors.push_back({x, y, 2, 0.0f, false, false, 0.0f});
                    break;
                case '@':
                    lvl.playerStart = center;
                    break;
                case 'w':
                    lvl.enemySpawns.push_back({ENEMY_WASP, center});
                    break;
                case 'm':
                    lvl.enemySpawns.push_back({ENEMY_SENTINEL, center});
                    break;
                case 'g':
                    lvl.enemySpawns.push_back({ENEMY_GOLIATH, center});
                    break;
                case 'B':
                    lvl.barrelSpawns.push_back(center);
                    break;
                case 'h':
                    lvl.pickupSpawns.push_back({PickupType::MEDKIT, center});
                    break;
                case 'a':
                    lvl.pickupSpawns.push_back({PickupType::ARMOR, center});
                    break;
                case 's':
                    lvl.pickupSpawns.push_back({PickupType::AMMO_SHELLS, center});
                    break;
                case 'e':
                    lvl.pickupSpawns.push_back({PickupType::AMMO_CELLS, center});
                    break;
                case '2':
                    lvl.pickupSpawns.push_back({PickupType::WEAPON_SHOTGUN, center});
                    break;
                case '3':
                    lvl.pickupSpawns.push_back({PickupType::WEAPON_PLASMA, center});
                    break;
                case 'c':
                    lvl.pickupSpawns.push_back({PickupType::KEY_CYAN, center});
                    break;
                case 'r':
                    lvl.pickupSpawns.push_back({PickupType::KEY_RED, center});
                    break;
                default:
                    tile = TileType::EMPTY;
                    break;
            }
            lvl.tiles[static_cast<size_t>(y * lvl.width + x)] = tile;
        }
    }
    return lvl;
}

}  // namespace

TileType Level::tileAt(int x, int y) const {
    if (x < 0 || y < 0 || x >= width || y >= height) return TileType::WALL_PANEL;
    return tiles[static_cast<size_t>(y * width + x)];
}

bool Level::isWallTile(TileType t) const {
    return t == TileType::WALL_PANEL || t == TileType::WALL_SERVER ||
           t == TileType::WALL_REACTOR || t == TileType::WALL_LAB || t == TileType::EXIT;
}

bool Level::isDoorTile(TileType t) const {
    return t == TileType::DOOR_NORMAL || t == TileType::DOOR_CYAN || t == TileType::DOOR_RED;
}

bool Level::isSolidAt(int x, int y) const {
    TileType t = tileAt(x, y);
    if (t == TileType::EMPTY) return false;
    if (isDoorTile(t)) {
        const DoorState* d = findDoor(x, y);
        return !d || d->openAmount < 0.72f;
    }
    return true;
}

DoorState* Level::findDoor(int x, int y) {
    for (auto& d : doors) {
        if (d.tx == x && d.ty == y) return &d;
    }
    return nullptr;
}

const DoorState* Level::findDoor(int x, int y) const {
    for (const auto& d : doors) {
        if (d.tx == x && d.ty == y) return &d;
    }
    return nullptr;
}

TextureId Level::textureForTile(TileType t) const {
    switch (t) {
        case TileType::WALL_PANEL: return TEX_WALL_PANEL;
        case TileType::WALL_SERVER: return TEX_WALL_SERVER;
        case TileType::WALL_REACTOR: return TEX_WALL_REACTOR;
        case TileType::WALL_LAB: return TEX_WALL_LAB;
        case TileType::DOOR_NORMAL: return TEX_DOOR_NORMAL;
        case TileType::DOOR_CYAN: return TEX_DOOR_CYAN;
        case TileType::DOOR_RED: return TEX_DOOR_RED;
        case TileType::EXIT: return TEX_EXIT;
        default: return TEX_WALL_PANEL;
    }
}

void Level::markExplored(float worldX, float worldY, int radius) {
    int cx = static_cast<int>(std::floor(worldX));
    int cy = static_cast<int>(std::floor(worldY));
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            if (dx * dx + dy * dy > radius * radius) continue;
            int tx = cx + dx;
            int ty = cy + dy;
            if (tx >= 0 && ty >= 0 && tx < width && ty < height) {
                explored[static_cast<size_t>(ty * width + tx)] = 1;
            }
        }
    }
}

Level buildLevel(int levelIndex) {
    if (levelIndex == 0) {
        const std::vector<std::string> map1 = {
            "####################",
            "#h...S.........#...#",
            "#.@....w...B...C..X#",
            "#....S....s....#a..#",
            "###D####...#########",
            "#......#...#.......#",
            "#.2..s.#...#..m.B..#",
            "#......D...D.......#",
            "#......#...#...#####",
            "########...#...D.c.#",
            "#LLLL..#...#...#.h.#",
            "#L..a..D...#...#####",
            "#L..w..#...#..R...R#",
            "#L..s..#...D....m..#",
            "#LLLL..#.B.#..e...R#",
            "####################"
        };
        return parseAsciiLevel(0, "SECTOR 01", "MAINTENANCE BAY", map1, 0.0f);
    }

    const std::vector<std::string> map2 = {
        "######################",
        "#a...#....S.S....#...#",
        "#.@..D..w.....w..#...#",
        "#h...#.....B.....K..X#",
        "######....#.#....#####",
        "#...R#....#.#....#S.S#",
        "#.3..D....R.R....D.m.#",
        "#.e..#..m..B..m..#.c.#",
        "#...R#....R.R....#S.S#",
        "######....#.#....#####",
        "#....#...........#...#",
        "#.s..C..B..g..B..#.r.#",
        "#.h..#...........D.g.#",
        "#....#...R...R...#.e.#",
        "#a.e.#..w.....w..#h..#",
        "######################"
    };
    return parseAsciiLevel(1, "SECTOR 02", "REACTOR CORE", map2, 0.0f);
}

}  // namespace nb
