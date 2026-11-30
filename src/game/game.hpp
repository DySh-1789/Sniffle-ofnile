#pragma once

#include <array>
#include <string>
#include <vector>

#include "assets/procedural_assets.hpp"
#include "audio/audio_synth.hpp"
#include "core/types.hpp"
#include "game/level.hpp"

namespace nb {

struct Player {
    Vec2 pos{2.5f, 2.5f};
    float angle = 0.0f;
    float pitch = 0.0f;  // Y-shearing pixels [-55..55]
    int health = 100;
    int armor = 25;
    std::array<bool, WEAPON_COUNT> hasWeapon{true, false, false};
    int ammoShells = 0;
    int ammoCells = 0;
    WeaponType currentWeapon = WEAPON_PISTOL;
    bool hasKeyCyan = false;
    bool hasKeyRed = false;

    float weaponCooldown = 0.0f;
    float muzzleFlashTimer = 0.0f;
    float bobPhase = 0.0f;
    float bobAmount = 0.0f;
    float hurtFlash = 0.0f;
    float pickupFlash = 0.0f;
    float hitMarkerTimer = 0.0f;
    float screenShake = 0.0f;
};

struct Enemy {
    EnemyType type = ENEMY_WASP;
    EnemyState state = EnemyState::IDLE;
    Vec2 pos;
    int hp = 40;
    int maxHp = 40;
    float radius = 0.30f;
    float speed = 2.0f;
    float stateTimer = 0.0f;
    float attackCooldown = 0.0f;
    float animTimer = 0.0f;
    float painFlash = 0.0f;
    int burstRemaining = 0;
    float strafeDir = 1.0f;
};

struct Barrel {
    Vec2 pos;
    int hp = 20;
    bool exploded = false;
};

struct Pickup {
    PickupType type = PickupType::MEDKIT;
    Vec2 pos;
    bool collected = false;
    float bobOffset = 0.0f;
};

struct Projectile {
    Vec2 pos;
    Vec2 vel;
    bool fromPlayer = false;
    bool heavy = false;
    int damage = 10;
    float radius = 0.14f;
    float ttl = 3.0f;
};

struct TempEffect {
    Vec2 pos;
    SpriteId sprite = SPR_EXPLOSION_1;
    float ttl = 0.35f;
    float maxTtl = 0.35f;
    float scale = 1.0f;
};

class Game {
public:
    Game();

    void init();
    void startNewCampaign();
    void loadLevel(int index, bool keepGear);
    void update(float dt, const InputState& input);

    bool shouldQuit() const { return shouldQuit_; }
    bool wantsMouseCapture() const { return state_ == GameState::PLAYING; }

    // Accessors for renderer and tests
    GameState state() const { return state_; }
    const Level& level() const { return level_; }
    Level& levelMutable() { return level_; }
    const Player& player() const { return player_; }
    Player& playerMutable() { return player_; }
    const std::vector<Enemy>& enemies() const { return enemies_; }
    std::vector<Enemy>& enemiesMutable() { return enemies_; }
    const std::vector<Barrel>& barrels() const { return barrels_; }
    const std::vector<Pickup>& pickups() const { return pickups_; }
    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    const std::vector<TempEffect>& effects() const { return effects_; }
    const std::vector<DynamicLight>& lights() const { return lights_; }
    const AssetBank& assets() const { return assets_; }
    AudioMixer& audio() { return audio_; }
    const AudioMixer& audio() const { return audio_; }

    bool showMinimap() const { return showMinimap_; }
    int menuSelection() const { return menuSelection_; }
    float elapsedTime() const { return elapsedTime_; }
    float levelTime() const { return levelTime_; }
    int killsCount() const { return killsCount_; }
    int totalEnemies() const { return totalEnemies_; }
    int totalKillsCampaign() const { return totalKillsCampaign_; }
    const std::string& statusMessage() const { return statusMessage_; }
    float statusTimer() const { return statusTimer_; }
    const std::string& interactPrompt() const { return interactPrompt_; }

    // Public helpers also useful for deterministic testing
    bool hasLineOfSight(const Vec2& a, const Vec2& b) const;
    void damagePlayer(int amount);

private:
    GameState state_ = GameState::TITLE_MENU;
    Level level_;
    Player player_;
    std::vector<Enemy> enemies_;
    std::vector<Barrel> barrels_;
    std::vector<Pickup> pickups_;
    std::vector<Projectile> projectiles_;
    std::vector<TempEffect> effects_;
    std::vector<DynamicLight> lights_;
    AssetBank assets_;
    AudioMixer audio_;

    bool shouldQuit_ = false;
    bool showMinimap_ = true;
    int menuSelection_ = 0;
    float elapsedTime_ = 0.0f;
    float levelTime_ = 0.0f;
    int killsCount_ = 0;
    int totalEnemies_ = 0;
    int totalKillsCampaign_ = 0;
    std::string statusMessage_;
    float statusTimer_ = 0.0f;
    std::string interactPrompt_;
    uint32_t rng_ = 0x9E3779B9u;

    float rand01();
    float randRange(float lo, float hi);
    void setStatus(const std::string& msg, float duration = 2.6f);
    void spawnLight(const Vec2& pos, float radius, float r, float g, float b, float intensity, float ttl);
    void playSpatialSfx(SfxId id, const Vec2& sourcePos, float baseGain = 1.0f);

    void updateMenu(const InputState& input);
    void updatePaused(const InputState& input);
    void updateEndScreen(const InputState& input);
    void updatePlaying(float dt, const InputState& input);

    void movePlayer(float dt, const InputState& input);
    bool collidesWithWorld(const Vec2& pos, float radius, bool checkEnemies, int ignoreEnemyIdx = -1) const;
    void handleWeapons(float dt, const InputState& input);
    void fireWeapon();
    void fireHitscanRay(float rayAngle, int damage, float maxRange);
    void damageEnemy(size_t idx, int damage);
    void explodeBarrel(size_t idx);
    void handleInteract(bool pressed);
    void updateDoors(float dt);
    void updatePickups(float dt);
    void updateEnemies(float dt);
    void updateProjectiles(float dt);
    void updateEffectsAndLights(float dt);
    void alertNearbyEnemies(const Vec2& origin, float radius);
};

}  // namespace nb
