#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <queue>
#include <string>
#include <vector>

#include "engine/renderer.hpp"
#include "game/game.hpp"

namespace {

int g_failed = 0;

void expect(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++g_failed;
    } else {
        std::cout << "[PASS] " << msg << "\n";
    }
}

void savePPM(const std::string& path, const nb::Renderer& renderer) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return;
    out << "P6\n" << renderer.width() << " " << renderer.height() << "\n255\n";
    for (uint32_t px : renderer.framebuffer()) {
        unsigned char rgb[3] = {
            static_cast<unsigned char>((px >> 16) & 0xFF),
            static_cast<unsigned char>((px >> 8) & 0xFF),
            static_cast<unsigned char>(px & 0xFF),
        };
        out.write(reinterpret_cast<const char*>(rgb), 3);
    }
}

// BFS reachability treating normal/keyed doors as passable if keys are granted
bool canReachTile(const nb::Level& lvl, int startX, int startY, int goalX, int goalY, bool allowCyan, bool allowRed) {
    std::vector<uint8_t> vis(static_cast<size_t>(lvl.width * lvl.height), 0);
    std::queue<std::pair<int, int>> q;
    q.push({startX, startY});
    vis[static_cast<size_t>(startY * lvl.width + startX)] = 1;
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};
    while (!q.empty()) {
        auto [x, y] = q.front();
        q.pop();
        if (x == goalX && y == goalY) return true;
        for (int k = 0; k < 4; ++k) {
            int nx = x + dx[k];
            int ny = y + dy[k];
            if (nx < 0 || ny < 0 || nx >= lvl.width || ny >= lvl.height) continue;
            if (vis[static_cast<size_t>(ny * lvl.width + nx)]) continue;
            nb::TileType t = lvl.tileAt(nx, ny);
            bool passable = (t == nb::TileType::EMPTY || t == nb::TileType::DOOR_NORMAL ||
                             (t == nb::TileType::DOOR_CYAN && allowCyan) ||
                             (t == nb::TileType::DOOR_RED && allowRed) ||
                             (nx == goalX && ny == goalY));
            if (passable) {
                vis[static_cast<size_t>(ny * lvl.width + nx)] = 1;
                q.push({nx, ny});
            }
        }
    }
    return false;
}

void testAssetsAndAudio() {
    nb::AssetBank bank;
    bank.generateAll();

    bool allTexOk = true;
    for (int i = 0; i < nb::TEX_COUNT; ++i) {
        const auto& img = bank.textures[i];
        if (img.width != nb::TEX_SIZE || img.height != nb::TEX_SIZE ||
            img.pixels.size() != static_cast<size_t>(nb::TEX_SIZE * nb::TEX_SIZE)) {
            allTexOk = false;
        }
    }
    expect(allTexOk, "All 10 procedural 64x64 textures generated properly");

    bool allSprOk = true;
    for (int i = 0; i < nb::SPR_COUNT; ++i) {
        const auto& img = bank.sprites[i];
        if (img.width <= 0 || img.height <= 0 || img.pixels.empty()) allSprOk = false;
        int opaque = 0;
        for (uint32_t c : img.pixels) {
            if ((c >> 24) != 0) ++opaque;
        }
        if (opaque < 16) allSprOk = false;
    }
    expect(allSprOk, "All robot, pickup, barrel, projectile, and FX sprites have visible pixels");

    nb::AudioMixer mixer;
    mixer.init();
    bool allSfxOk = true;
    for (int i = 0; i < nb::SFX_COUNT; ++i) {
        const auto& clip = mixer.clip(static_cast<nb::SfxId>(i));
        if (clip.samples.size() < 500) allSfxOk = false;
        int maxAbs = 0;
        for (int16_t s : clip.samples) maxAbs = std::max(maxAbs, std::abs(static_cast<int>(s)));
        if (maxAbs < 1000) allSfxOk = false;
    }
    expect(allSfxOk, "All 15 procedural PCM SFX clips have valid duration and non-silent waveform");

    mixer.setAmbientEnabled(true);
    mixer.play(nb::SFX_SHOTGUN, 1.0f);
    std::vector<int16_t> out(2048, 0);
    mixer.mixStereo(out.data(), 1024);
    int peak = 0;
    for (int16_t s : out) peak = std::max(peak, std::abs(static_cast<int>(s)));
    expect(peak > 1500, "Real-time stereo audio mixer produces audible output");
}

void testLevelIntegrityAndReachability() {
    for (int li = 0; li < nb::TOTAL_LEVELS; ++li) {
        nb::Level lvl = nb::buildLevel(li);
        int sx = static_cast<int>(std::floor(lvl.playerStart.x));
        int sy = static_cast<int>(std::floor(lvl.playerStart.y));
        expect(!lvl.isSolidAt(sx, sy), li == 0 ? "Level 1 player spawn is non-solid" : "Level 2 player spawn is non-solid");

        bool enclosed = true;
        for (int x = 0; x < lvl.width; ++x) {
            if (!lvl.isWallTile(lvl.tileAt(x, 0)) || !lvl.isWallTile(lvl.tileAt(x, lvl.height - 1))) enclosed = false;
        }
        for (int y = 0; y < lvl.height; ++y) {
            if (!lvl.isWallTile(lvl.tileAt(0, y)) || !lvl.isWallTile(lvl.tileAt(lvl.width - 1, y))) enclosed = false;
        }
        expect(enclosed, li == 0 ? "Level 1 boundary is completely enclosed" : "Level 2 boundary is completely enclosed");

        int exitX = -1, exitY = -1;
        for (int y = 0; y < lvl.height; ++y) {
            for (int x = 0; x < lvl.width; ++x) {
                if (lvl.tileAt(x, y) == nb::TileType::EXIT) {
                    exitX = x;
                    exitY = y;
                }
            }
        }
        expect(exitX >= 0 && exitY >= 0, li == 0 ? "Level 1 has EXIT tile" : "Level 2 has EXIT tile");

        // Find keycard pickups and verify progression reachability
        for (const auto& pk : lvl.pickupSpawns) {
            int px = static_cast<int>(std::floor(pk.pos.x));
            int py = static_cast<int>(std::floor(pk.pos.y));
            if (pk.type == nb::PickupType::KEY_CYAN) {
                expect(canReachTile(lvl, sx, sy, px, py, false, false),
                       li == 0 ? "Level 1 Cyan Keycard reachable without keys" : "Level 2 Cyan Keycard reachable without keys");
            }
            if (pk.type == nb::PickupType::KEY_RED) {
                expect(canReachTile(lvl, sx, sy, px, py, true, false),
                       "Level 2 Red Keycard reachable without Red key");
            }
        }

        expect(canReachTile(lvl, sx, sy, exitX, exitY, true, true),
               li == 0 ? "Level 1 EXIT reachable with Cyan key" : "Level 2 EXIT reachable with Red key");
    }
}

void testGameplayMechanics() {
    nb::Game game;
    game.init();
    expect(game.state() == nb::GameState::TITLE_MENU, "Game starts in TITLE_MENU state");

    // Start mission via menu confirm
    nb::InputState inp{};
    inp.menuConfirmPressed = true;
    game.update(0.016f, inp);
    expect(game.state() == nb::GameState::PLAYING, "Menu confirm transitions to PLAYING");
    expect(game.wantsMouseCapture(), "PLAYING state requests mouse capture");

    // Test Raw Input mouse look
    float angle0 = game.player().angle;
    inp = {};
    inp.mouseDX = 100.0f;
    inp.mouseDY = -50.0f;
    game.update(0.016f, inp);
    expect(game.player().angle > angle0 + 0.1f, "Raw Input mouseDX rotates camera yaw");
    expect(game.player().pitch > 1.0f, "Raw Input mouseDY adjusts camera pitch");

    // Test pause releases mouse capture
    inp = {};
    inp.pausePressed = true;
    game.update(0.016f, inp);
    expect(game.state() == nb::GameState::PAUSED && !game.wantsMouseCapture(),
           "PAUSED state releases mouse capture");
    game.update(0.016f, inp);  // unpause
    expect(game.state() == nb::GameState::PLAYING, "ESC resumes PLAYING state");

    // Test Cyan locked door gating at (15, 2) on Level 1
    game.playerMutable().pos = {14.2f, 2.5f};
    game.playerMutable().angle = 0.0f;
    game.playerMutable().pitch = 0.0f;
    inp = {};
    inp.usePressed = true;
    game.update(0.016f, inp);
    const nb::DoorState* cyanDoor = game.level().findDoor(15, 2);
    expect(cyanDoor != nullptr && !cyanDoor->opening && cyanDoor->openAmount == 0.0f,
           "Cyan door remains locked without Cyan keycard");

    game.playerMutable().hasKeyCyan = true;
    game.update(0.016f, inp);
    for (int i = 0; i < 45; ++i) game.update(0.016f, {});
    expect(cyanDoor->openAmount > 0.9f, "Cyan door slides open after acquiring Cyan keycard");

    // Test shooting robot directly in front
    game.loadLevel(0, false);
    game.playerMutable().pos = {5.2f, 2.5f};
    game.playerMutable().angle = 0.0f;  // Facing Wasp drone at (7.5, 2.5)
    int killsBefore = game.killsCount();
    for (int shot = 0; shot < 4; ++shot) {
        nb::InputState fire{};
        fire.firePressed = true;
        fire.fireHeld = true;
        game.update(0.016f, fire);
        for (int w = 0; w < 20; ++w) game.update(0.016f, {});
    }
    expect(game.killsCount() > killsBefore, "Pulse Pistol hitscan kills Wasp-01 robot");

    // Test plasma rifle projectile & explosive barrel chain
    game.playerMutable().hasWeapon[nb::WEAPON_PLASMA] = true;
    game.playerMutable().ammoCells = 20;
    game.playerMutable().currentWeapon = nb::WEAPON_PLASMA;
    game.playerMutable().pos = {9.0f, 2.5f};
    game.playerMutable().angle = 0.0f;  // Facing Barrel at (11.5, 2.5)
    {
        nb::InputState fire{};
        fire.fireHeld = true;
        game.update(0.016f, fire);
    }
    expect(!game.projectiles().empty(), "Plasma Rifle spawns energy projectile");
    for (int i = 0; i < 30; ++i) game.update(0.016f, {});
    bool anyBarrelExploded = false;
    for (const auto& b : game.barrels()) {
        if (b.exploded) anyBarrelExploded = true;
    }
    expect(anyBarrelExploded, "Plasma projectile detonates explosive barrel");

    // Test Game Over on 0 HP
    game.damagePlayer(500);
    expect(game.state() == nb::GameState::GAME_OVER && game.player().health == 0,
           "Fatal damage triggers GAME_OVER state");
}

void renderVisualShots() {
    nb::Game game;
    nb::Renderer renderer;
    game.init();

    // Shot 1: Title menu
    renderer.render(game);
    savePPM("build/shot_menu.ppm", renderer);

    // Shot 2: Level 1 start view (seeing Wasp drone, Server pillars, Explosive Barrel, HUD, Minimap)
    game.startNewCampaign();
    renderer.render(game);
    savePPM("build/shot_level1_start.ppm", renderer);

    // Shot 3: Level 1 firing Arc Scattergun in combat
    game.playerMutable().hasWeapon[nb::WEAPON_SHOTGUN] = true;
    game.playerMutable().ammoShells = 12;
    game.playerMutable().currentWeapon = nb::WEAPON_SHOTGUN;
    game.playerMutable().pos = {5.4f, 2.5f};
    game.playerMutable().angle = 0.02f;
    nb::InputState fire{};
    fire.firePressed = true;
    fire.fireHeld = true;
    game.update(0.016f, fire);
    renderer.render(game);
    savePPM("build/shot_level1_action.ppm", renderer);

    // Shot 4: Level 2 Reactor Core with Plasma Rifle and Goliath-X visible
    game.loadLevel(1, false);
    game.playerMutable().hasWeapon[nb::WEAPON_SHOTGUN] = true;
    game.playerMutable().hasWeapon[nb::WEAPON_PLASMA] = true;
    game.playerMutable().ammoShells = 18;
    game.playerMutable().ammoCells = 60;
    game.playerMutable().currentWeapon = nb::WEAPON_PLASMA;
    game.playerMutable().hasKeyCyan = true;
    game.playerMutable().pos = {11.5f, 9.2f};
    game.playerMutable().angle = nb::PI * 0.5f;  // Facing South toward Goliath-X at (11.5, 11.5) & barrels
    game.levelMutable().markExplored(11.5f, 9.2f, 6);
    {
        nb::InputState pf{};
        pf.fireHeld = true;
        game.update(0.016f, pf);
        game.update(0.04f, {});
    }
    renderer.render(game);
    savePPM("build/shot_level2_reactor.ppm", renderer);

    int nonBlack = 0;
    for (uint32_t px : renderer.framebuffer()) {
        if ((px & 0x00FFFFFFu) != 0) ++nonBlack;
    }
    expect(nonBlack > nb::SCREEN_W * nb::SCREEN_H / 2, "Renderer produces rich non-blank 3D framebuffer");
}

}  // namespace

int main() {
    testAssetsAndAudio();
    testLevelIntegrityAndReachability();
    testGameplayMechanics();
    renderVisualShots();

    if (g_failed == 0) {
        std::cout << "\nALL TESTS PASSED!\n";
        return 0;
    }
    std::cerr << "\n" << g_failed << " TEST(S) FAILED!\n";
    return 1;
}
