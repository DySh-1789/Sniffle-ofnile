#include "game/game.hpp"

#include <algorithm>
#include <cmath>

namespace nb {

namespace {

float wrapAngle(float a) {
    while (a > PI) a -= TWO_PI;
    while (a < -PI) a += TWO_PI;
    return a;
}

}  // namespace

Game::Game() = default;

void Game::init() {
    assets_.generateAll();
    audio_.init();
    loadLevel(0, false);
    state_ = GameState::TITLE_MENU;
    menuSelection_ = 0;
    audio_.setAmbientEnabled(false);
}

float Game::rand01() {
    rng_ = rng_ * 1664525u + 1013904223u;
    return static_cast<float>(rng_ >> 8) / 16777215.0f;
}

float Game::randRange(float lo, float hi) {
    return lo + (hi - lo) * rand01();
}

void Game::setStatus(const std::string& msg, float duration) {
    statusMessage_ = msg;
    statusTimer_ = duration;
}

void Game::spawnLight(const Vec2& pos, float radius, float r, float g, float b, float intensity, float ttl) {
    if (lights_.size() > 32) {
        lights_.erase(lights_.begin());
    }
    lights_.push_back({pos, radius, r, g, b, intensity, ttl, ttl});
}

void Game::playSpatialSfx(SfxId id, const Vec2& sourcePos, float baseGain) {
    float dist = (sourcePos - player_.pos).len();
    float atten = 1.0f / (1.0f + dist * 0.22f);
    audio_.play(id, baseGain * atten);
}

void Game::startNewCampaign() {
    totalKillsCampaign_ = 0;
    loadLevel(0, false);
    state_ = GameState::PLAYING;
    audio_.setAmbientEnabled(true);
    audio_.play(SFX_MENU_SELECT, 0.8f);
}

void Game::loadLevel(int index, bool keepGear) {
    level_ = buildLevel(index);
    enemies_.clear();
    barrels_.clear();
    pickups_.clear();
    projectiles_.clear();
    effects_.clear();
    lights_.clear();

    Player nextPlayer;
    if (keepGear) {
        nextPlayer = player_;
        nextPlayer.health = std::max(nextPlayer.health, 75);
        nextPlayer.hasKeyCyan = false;
        nextPlayer.hasKeyRed = false;
        nextPlayer.hurtFlash = 0.0f;
        nextPlayer.pickupFlash = 0.0f;
        nextPlayer.weaponCooldown = 0.0f;
        nextPlayer.muzzleFlashTimer = 0.0f;
    } else {
        nextPlayer.health = 100;
        nextPlayer.armor = 25;
        nextPlayer.hasWeapon = {true, false, false};
        nextPlayer.ammoShells = 0;
        nextPlayer.ammoCells = 0;
        nextPlayer.currentWeapon = WEAPON_PISTOL;
    }
    nextPlayer.pos = level_.playerStart;
    nextPlayer.angle = level_.playerStartAngle;
    nextPlayer.pitch = 0.0f;
    player_ = nextPlayer;

    for (const auto& sp : level_.enemySpawns) {
        Enemy e;
        e.type = sp.type;
        e.pos = sp.pos;
        e.state = EnemyState::IDLE;
        e.strafeDir = (rand01() > 0.5f) ? 1.0f : -1.0f;
        if (sp.type == ENEMY_WASP) {
            e.hp = e.maxHp = 40;
            e.radius = 0.28f;
            e.speed = 2.6f;
        } else if (sp.type == ENEMY_SENTINEL) {
            e.hp = e.maxHp = 90;
            e.radius = 0.34f;
            e.speed = 1.65f;
        } else {
            e.hp = e.maxHp = 230;
            e.radius = 0.42f;
            e.speed = 1.15f;
        }
        enemies_.push_back(e);
    }

    for (const auto& bp : level_.barrelSpawns) {
        barrels_.push_back({bp, 20, false});
    }

    for (const auto& pk : level_.pickupSpawns) {
        pickups_.push_back({pk.type, pk.pos, false, randRange(0.0f, TWO_PI)});
    }

    killsCount_ = 0;
    totalEnemies_ = static_cast<int>(enemies_.size());
    levelTime_ = 0.0f;
    interactPrompt_.clear();
    level_.markExplored(player_.pos.x, player_.pos.y, 4);
    setStatus(level_.name + " - " + level_.subtitle, 3.2f);
}

void Game::update(float dt, const InputState& input) {
    dt = std::clamp(dt, 0.0f, 0.05f);
    elapsedTime_ += dt;

    switch (state_) {
        case GameState::TITLE_MENU:
            updateMenu(input);
            break;
        case GameState::PLAYING:
            updatePlaying(dt, input);
            break;
        case GameState::PAUSED:
            updatePaused(input);
            break;
        case GameState::LEVEL_COMPLETE:
        case GameState::GAME_OVER:
        case GameState::VICTORY:
            updateEndScreen(input);
            break;
    }
}

void Game::updateMenu(const InputState& input) {
    if (input.menuUpPressed) {
        menuSelection_ = (menuSelection_ + 1) % 2;
        audio_.play(SFX_MENU_MOVE, 0.7f);
    }
    if (input.menuDownPressed) {
        menuSelection_ = (menuSelection_ + 1) % 2;
        audio_.play(SFX_MENU_MOVE, 0.7f);
    }
    if (input.pausePressed) {
        shouldQuit_ = true;
        return;
    }
    if (input.menuConfirmPressed) {
        if (menuSelection_ == 0) {
            startNewCampaign();
        } else {
            shouldQuit_ = true;
        }
    }
}

void Game::updatePaused(const InputState& input) {
    if (input.pausePressed) {
        state_ = GameState::PLAYING;
        audio_.setAmbientEnabled(true);
        audio_.play(SFX_MENU_SELECT, 0.6f);
        return;
    }
    if (input.menuUpPressed) {
        menuSelection_ = (menuSelection_ + 2) % 3;
        audio_.play(SFX_MENU_MOVE, 0.7f);
    }
    if (input.menuDownPressed) {
        menuSelection_ = (menuSelection_ + 1) % 3;
        audio_.play(SFX_MENU_MOVE, 0.7f);
    }
    if (input.menuConfirmPressed) {
        audio_.play(SFX_MENU_SELECT, 0.75f);
        if (menuSelection_ == 0) {
            state_ = GameState::PLAYING;
            audio_.setAmbientEnabled(true);
        } else if (menuSelection_ == 1) {
            loadLevel(level_.index, false);
            state_ = GameState::PLAYING;
            audio_.setAmbientEnabled(true);
        } else {
            state_ = GameState::TITLE_MENU;
            menuSelection_ = 0;
            audio_.setAmbientEnabled(false);
        }
    }
}

void Game::updateEndScreen(const InputState& input) {
    if (input.pausePressed) {
        state_ = GameState::TITLE_MENU;
        menuSelection_ = 0;
        audio_.setAmbientEnabled(false);
        return;
    }
    if (input.menuConfirmPressed || input.restartPressed) {
        if (state_ == GameState::LEVEL_COMPLETE) {
            loadLevel(level_.index + 1, true);
            state_ = GameState::PLAYING;
            audio_.setAmbientEnabled(true);
            audio_.play(SFX_MENU_SELECT, 0.8f);
        } else if (state_ == GameState::GAME_OVER) {
            loadLevel(level_.index, false);
            state_ = GameState::PLAYING;
            audio_.setAmbientEnabled(true);
            audio_.play(SFX_MENU_SELECT, 0.8f);
        } else if (state_ == GameState::VICTORY) {
            startNewCampaign();
        }
    }
}

void Game::updatePlaying(float dt, const InputState& input) {
    if (input.pausePressed) {
        state_ = GameState::PAUSED;
        menuSelection_ = 0;
        audio_.setAmbientEnabled(false);
        audio_.play(SFX_MENU_MOVE, 0.6f);
        return;
    }

    if (input.toggleMapPressed) {
        showMinimap_ = !showMinimap_;
        audio_.play(SFX_MENU_MOVE, 0.5f);
    }

    levelTime_ += dt;
    if (statusTimer_ > 0.0f) {
        statusTimer_ = std::max(0.0f, statusTimer_ - dt);
    }

    player_.hurtFlash = std::max(0.0f, player_.hurtFlash - dt * 2.4f);
    player_.pickupFlash = std::max(0.0f, player_.pickupFlash - dt * 3.0f);
    player_.hitMarkerTimer = std::max(0.0f, player_.hitMarkerTimer - dt * 5.0f);
    player_.screenShake = std::max(0.0f, player_.screenShake - dt * 4.5f);

    movePlayer(dt, input);
    handleInteract(input.usePressed);
    if (state_ != GameState::PLAYING) return;

    handleWeapons(dt, input);
    updateDoors(dt);
    updatePickups(dt);
    updateEnemies(dt);
    updateProjectiles(dt);
    updateEffectsAndLights(dt);

    level_.markExplored(player_.pos.x, player_.pos.y, 4);
}

bool Game::collidesWithWorld(const Vec2& pos, float radius, bool checkEnemies, int ignoreEnemyIdx) const {
    int minX = static_cast<int>(std::floor(pos.x - radius));
    int maxX = static_cast<int>(std::floor(pos.x + radius));
    int minY = static_cast<int>(std::floor(pos.y - radius));
    int maxY = static_cast<int>(std::floor(pos.y + radius));

    for (int ty = minY; ty <= maxY; ++ty) {
        for (int tx = minX; tx <= maxX; ++tx) {
            if (level_.isSolidAt(tx, ty)) {
                return true;
            }
        }
    }

    for (const auto& b : barrels_) {
        if (b.exploded) continue;
        float minDist = radius + 0.24f;
        if ((pos - b.pos).lenSq() < minDist * minDist) {
            return true;
        }
    }

    if (checkEnemies) {
        for (int i = 0; i < static_cast<int>(enemies_.size()); ++i) {
            if (i == ignoreEnemyIdx) continue;
            const auto& e = enemies_[static_cast<size_t>(i)];
            if (e.state == EnemyState::DEAD) continue;
            float minDist = radius + e.radius * 0.85f;
            if ((pos - e.pos).lenSq() < minDist * minDist) {
                return true;
            }
        }
    }
    return false;
}

void Game::movePlayer(float dt, const InputState& input) {
    // Raw Input mouse look + keyboard turning
    constexpr float kMouseSensX = 0.0028f;
    constexpr float kMouseSensY = 0.16f;
    constexpr float kKeyTurnSpeed = 2.45f;

    player_.angle = wrapAngle(player_.angle + input.mouseDX * kMouseSensX);
    if (input.turnLeft) player_.angle = wrapAngle(player_.angle - kKeyTurnSpeed * dt);
    if (input.turnRight) player_.angle = wrapAngle(player_.angle + kKeyTurnSpeed * dt);

    player_.pitch = std::clamp(player_.pitch - input.mouseDY * kMouseSensY, -55.0f, 55.0f);

    Vec2 forward{std::cos(player_.angle), std::sin(player_.angle)};
    Vec2 right{-forward.y, forward.x};

    Vec2 moveDir{0.0f, 0.0f};
    if (input.forward) moveDir += forward;
    if (input.backward) moveDir -= forward;
    if (input.strafeRight) moveDir += right;
    if (input.strafeLeft) moveDir -= right;

    float moveLen = moveDir.len();
    if (moveLen > 0.001f) {
        moveDir = moveDir * (1.0f / moveLen);
        float speed = input.sprint ? 5.1f : 3.45f;
        Vec2 delta = moveDir * (speed * dt);
        constexpr float kPlayerRadius = 0.26f;

        Vec2 tryX{player_.pos.x + delta.x, player_.pos.y};
        if (!collidesWithWorld(tryX, kPlayerRadius, true)) {
            player_.pos.x = tryX.x;
        }
        Vec2 tryY{player_.pos.x, player_.pos.y + delta.y};
        if (!collidesWithWorld(tryY, kPlayerRadius, true)) {
            player_.pos.y = tryY.y;
        }

        player_.bobPhase += dt * (input.sprint ? 12.0f : 8.5f);
        player_.bobAmount = std::min(1.0f, player_.bobAmount + dt * 7.0f);
    } else {
        player_.bobAmount = std::max(0.0f, player_.bobAmount - dt * 6.0f);
    }
}

void Game::handleWeapons(float dt, const InputState& input) {
    player_.weaponCooldown = std::max(0.0f, player_.weaponCooldown - dt);
    player_.muzzleFlashTimer = std::max(0.0f, player_.muzzleFlashTimer - dt);

    if (input.weaponSelect >= 1 && input.weaponSelect <= WEAPON_COUNT) {
        int idx = input.weaponSelect - 1;
        if (player_.hasWeapon[static_cast<size_t>(idx)] && player_.currentWeapon != static_cast<WeaponType>(idx)) {
            player_.currentWeapon = static_cast<WeaponType>(idx);
            player_.weaponCooldown = 0.16f;
            audio_.play(SFX_MENU_MOVE, 0.55f);
        }
    }

    if (input.weaponCycle != 0) {
        int cur = static_cast<int>(player_.currentWeapon);
        for (int step = 1; step <= WEAPON_COUNT; ++step) {
            int next = (cur + input.weaponCycle * step + WEAPON_COUNT * 4) % WEAPON_COUNT;
            if (player_.hasWeapon[static_cast<size_t>(next)]) {
                if (next != cur) {
                    player_.currentWeapon = static_cast<WeaponType>(next);
                    player_.weaponCooldown = 0.16f;
                    audio_.play(SFX_MENU_MOVE, 0.55f);
                }
                break;
            }
        }
    }

    bool wantsFire = (player_.currentWeapon == WEAPON_PLASMA) ? input.fireHeld : (input.fireHeld || input.firePressed);
    if (wantsFire && player_.weaponCooldown <= 0.0f) {
        fireWeapon();
    }
}

void Game::fireWeapon() {
    if (player_.currentWeapon == WEAPON_PISTOL) {
        player_.weaponCooldown = 0.24f;
        player_.muzzleFlashTimer = 0.08f;
        audio_.play(SFX_PISTOL, 0.85f);
        spawnLight(player_.pos, 3.8f, 0.4f, 0.9f, 1.0f, 0.9f, 0.09f);
        fireHitscanRay(player_.angle + randRange(-0.01f, 0.01f), 18, 22.0f);
        alertNearbyEnemies(player_.pos, 9.0f);
        return;
    }

    if (player_.currentWeapon == WEAPON_SHOTGUN) {
        if (player_.ammoShells <= 0) {
            setStatus("OUT OF SHELLS - SWITCHING TO PULSE PISTOL", 1.8f);
            player_.currentWeapon = WEAPON_PISTOL;
            audio_.play(SFX_LOCKED, 0.5f);
            return;
        }
        player_.ammoShells--;
        player_.weaponCooldown = 0.72f;
        player_.muzzleFlashTimer = 0.11f;
        player_.screenShake = 0.25f;
        audio_.play(SFX_SHOTGUN, 0.95f);
        spawnLight(player_.pos, 5.2f, 1.0f, 0.65f, 0.25f, 1.3f, 0.12f);
        for (int i = 0; i < 7; ++i) {
            float spread = (static_cast<float>(i) - 3.0f) * 0.025f + randRange(-0.012f, 0.012f);
            fireHitscanRay(player_.angle + spread, 13, 14.0f);
        }
        alertNearbyEnemies(player_.pos, 13.0f);
        return;
    }

    if (player_.currentWeapon == WEAPON_PLASMA) {
        if (player_.ammoCells <= 0) {
            setStatus("OUT OF CELLS - SWITCHING TO PULSE PISTOL", 1.8f);
            player_.currentWeapon = WEAPON_PISTOL;
            audio_.play(SFX_LOCKED, 0.5f);
            return;
        }
        player_.ammoCells--;
        player_.weaponCooldown = 0.13f;
        player_.muzzleFlashTimer = 0.07f;
        audio_.play(SFX_PLASMA, 0.80f);
        Vec2 dir{std::cos(player_.angle), std::sin(player_.angle)};
        Projectile p;
        p.pos = player_.pos + dir * 0.35f;
        p.vel = dir * 13.5f;
        p.fromPlayer = true;
        p.heavy = false;
        p.damage = 26;
        p.radius = 0.18f;
        p.ttl = 2.4f;
        projectiles_.push_back(p);
        spawnLight(player_.pos, 4.2f, 0.25f, 0.92f, 1.0f, 1.1f, 0.08f);
        alertNearbyEnemies(player_.pos, 11.0f);
    }
}

void Game::fireHitscanRay(float rayAngle, int damage, float maxRange) {
    Vec2 dir{std::cos(rayAngle), std::sin(rayAngle)};

    // 1. Find distance to first solid wall/door
    float wallDist = maxRange;
    const float step = 0.05f;
    for (float d = 0.15f; d < maxRange; d += step) {
        Vec2 p = player_.pos + dir * d;
        int tx = static_cast<int>(std::floor(p.x));
        int ty = static_cast<int>(std::floor(p.y));
        if (level_.isSolidAt(tx, ty)) {
            wallDist = d;
            break;
        }
    }

    // 2. Check closest enemy or barrel along ray before wallDist
    float bestDist = wallDist;
    int hitEnemy = -1;
    int hitBarrel = -1;

    for (int i = 0; i < static_cast<int>(enemies_.size()); ++i) {
        const auto& e = enemies_[static_cast<size_t>(i)];
        if (e.state == EnemyState::DEAD) continue;
        Vec2 toE = e.pos - player_.pos;
        float proj = Vec2::dot(toE, dir);
        if (proj <= 0.1f || proj >= bestDist) continue;
        Vec2 closest = player_.pos + dir * proj;
        float perpSq = (e.pos - closest).lenSq();
        float hitR = e.radius + 0.12f;
        if (perpSq <= hitR * hitR) {
            bestDist = proj;
            hitEnemy = i;
            hitBarrel = -1;
        }
    }

    for (int i = 0; i < static_cast<int>(barrels_.size()); ++i) {
        const auto& b = barrels_[static_cast<size_t>(i)];
        if (b.exploded) continue;
        Vec2 toB = b.pos - player_.pos;
        float proj = Vec2::dot(toB, dir);
        if (proj <= 0.1f || proj >= bestDist) continue;
        Vec2 closest = player_.pos + dir * proj;
        float perpSq = (b.pos - closest).lenSq();
        if (perpSq <= 0.30f * 0.30f) {
            bestDist = proj;
            hitBarrel = i;
            hitEnemy = -1;
        }
    }

    if (hitEnemy >= 0) {
        damageEnemy(static_cast<size_t>(hitEnemy), damage);
        player_.hitMarkerTimer = 0.18f;
    } else if (hitBarrel >= 0) {
        barrels_[static_cast<size_t>(hitBarrel)].hp -= damage;
        player_.hitMarkerTimer = 0.18f;
        if (barrels_[static_cast<size_t>(hitBarrel)].hp <= 0) {
            explodeBarrel(static_cast<size_t>(hitBarrel));
        } else {
            playSpatialSfx(SFX_ROBOT_HIT, barrels_[static_cast<size_t>(hitBarrel)].pos, 0.7f);
        }
    }
}

void Game::damageEnemy(size_t idx, int damage) {
    if (idx >= enemies_.size()) return;
    Enemy& e = enemies_[idx];
    if (e.state == EnemyState::DEAD) return;

    e.hp -= damage;
    e.painFlash = 0.15f;

    if (e.hp <= 0) {
        e.hp = 0;
        e.state = EnemyState::DEAD;
        killsCount_++;
        totalKillsCampaign_++;
        playSpatialSfx(SFX_EXPLOSION, e.pos, 0.9f);
        effects_.push_back({e.pos, SPR_EXPLOSION_1, 0.32f, 0.32f, e.type == ENEMY_GOLIATH ? 1.45f : 1.0f});
        spawnLight(e.pos, 5.0f, 1.0f, 0.55f, 0.15f, 1.6f, 0.35f);

        // Goliath drops bonus plasma cells
        if (e.type == ENEMY_GOLIATH) {
            pickups_.push_back({PickupType::AMMO_CELLS, e.pos, false, 0.0f});
        }
    } else {
        playSpatialSfx(SFX_ROBOT_HIT, e.pos, 0.8f);
        if (e.state == EnemyState::IDLE) {
            e.state = EnemyState::CHASE;
        }
        if (e.type != ENEMY_GOLIATH || damage >= 25) {
            e.state = EnemyState::PAIN;
            e.stateTimer = 0.14f;
        }
    }
}

void Game::explodeBarrel(size_t idx) {
    if (idx >= barrels_.size() || barrels_[idx].exploded) return;
    barrels_[idx].exploded = true;
    Vec2 origin = barrels_[idx].pos;

    playSpatialSfx(SFX_EXPLOSION, origin, 1.15f);
    effects_.push_back({origin, SPR_EXPLOSION_2, 0.42f, 0.42f, 1.5f});
    spawnLight(origin, 6.8f, 1.0f, 0.50f, 0.12f, 2.0f, 0.45f);
    alertNearbyEnemies(origin, 14.0f);

    const float blastRadius = 2.8f;

    // Damage enemies in blast radius
    for (size_t i = 0; i < enemies_.size(); ++i) {
        if (enemies_[i].state == EnemyState::DEAD) continue;
        float dist = (enemies_[i].pos - origin).len();
        if (dist < blastRadius) {
            int dmg = static_cast<int>(120.0f * (1.0f - dist / blastRadius) + 20.0f);
            damageEnemy(i, dmg);
        }
    }

    // Damage player if too close
    float pDist = (player_.pos - origin).len();
    if (pDist < blastRadius) {
        int dmg = static_cast<int>(48.0f * (1.0f - pDist / blastRadius));
        if (dmg > 0) damagePlayer(dmg);
        player_.screenShake = std::max(player_.screenShake, 0.6f);
    }

    // Chain-detonate nearby barrels
    for (size_t i = 0; i < barrels_.size(); ++i) {
        if (barrels_[i].exploded) continue;
        if ((barrels_[i].pos - origin).len() < blastRadius) {
            explodeBarrel(i);
        }
    }
}

void Game::damagePlayer(int amount) {
    if (amount <= 0 || state_ != GameState::PLAYING) return;

    int armorAbsorb = std::min(player_.armor, (amount * 2) / 3);
    player_.armor -= armorAbsorb;
    int hpDmg = amount - armorAbsorb;
    player_.health = std::max(0, player_.health - hpDmg);
    player_.hurtFlash = std::min(1.0f, player_.hurtFlash + 0.65f);
    player_.screenShake = std::max(player_.screenShake, 0.35f);
    audio_.play(SFX_PLAYER_HURT, 0.9f);

    if (player_.health <= 0) {
        state_ = GameState::GAME_OVER;
        audio_.setAmbientEnabled(false);
        setStatus("SYSTEM FAILURE - TERMINATED", 5.0f);
    }
}

void Game::handleInteract(bool pressed) {
    interactPrompt_.clear();
    Vec2 dir{std::cos(player_.angle), std::sin(player_.angle)};

    int targetX = -1;
    int targetY = -1;
    TileType targetTile = TileType::EMPTY;

    for (float d = 0.45f; d <= 1.45f; d += 0.15f) {
        Vec2 p = player_.pos + dir * d;
        int tx = static_cast<int>(std::floor(p.x));
        int ty = static_cast<int>(std::floor(p.y));
        TileType t = level_.tileAt(tx, ty);
        if (t == TileType::EXIT || level_.isDoorTile(t)) {
            targetX = tx;
            targetY = ty;
            targetTile = t;
            break;
        }
        if (level_.isWallTile(t)) {
            break;
        }
    }

    if (targetTile == TileType::EXIT) {
        interactPrompt_ = "[E] ACTIVATE EXIT AIRLOCK";
        if (pressed) {
            audio_.play(SFX_LEVEL_CLEAR, 0.95f);
            audio_.setAmbientEnabled(false);
            if (level_.index + 1 < TOTAL_LEVELS) {
                state_ = GameState::LEVEL_COMPLETE;
            } else {
                state_ = GameState::VICTORY;
            }
        }
        return;
    }

    if (level_.isDoorTile(targetTile)) {
        DoorState* door = level_.findDoor(targetX, targetY);
        if (!door) return;
        if (door->openAmount < 0.85f) {
            if (door->requiredKey == 1 && !player_.hasKeyCyan) {
                interactPrompt_ = "LOCKED - CYAN KEYCARD REQUIRED";
            } else if (door->requiredKey == 2 && !player_.hasKeyRed) {
                interactPrompt_ = "LOCKED - RED KEYCARD REQUIRED";
            } else {
                interactPrompt_ = "[E] OPEN BLAST DOOR";
            }
        }

        if (pressed) {
            if (door->requiredKey == 1 && !player_.hasKeyCyan) {
                audio_.play(SFX_LOCKED, 0.85f);
                setStatus("ACCESS DENIED: CYAN KEYCARD REQUIRED", 2.4f);
                return;
            }
            if (door->requiredKey == 2 && !player_.hasKeyRed) {
                audio_.play(SFX_LOCKED, 0.85f);
                setStatus("ACCESS DENIED: RED KEYCARD REQUIRED", 2.4f);
                return;
            }
            if (!door->opening && door->openAmount < 0.95f) {
                door->opening = true;
                door->closing = false;
                audio_.play(SFX_DOOR, 0.85f);
                if (door->requiredKey == 1) setStatus("CYAN SECURITY DOOR UNLOCKED", 2.0f);
                else if (door->requiredKey == 2) setStatus("RED SECURITY DOOR UNLOCKED", 2.0f);
            }
        }
    }
}

void Game::updateDoors(float dt) {
    const float doorSpeed = 1.85f;
    for (auto& d : level_.doors) {
        if (d.opening) {
            d.openAmount += doorSpeed * dt;
            if (d.openAmount >= 1.0f) {
                d.openAmount = 1.0f;
                d.opening = false;
                d.holdTimer = 4.5f;
            }
        } else if (d.holdTimer > 0.0f) {
            d.holdTimer -= dt;
            if (d.holdTimer <= 0.0f) {
                d.closing = true;
            }
        } else if (d.closing) {
            // Check if player or any alive enemy is inside the doorway tile
            bool blocked = false;
            if (static_cast<int>(std::floor(player_.pos.x)) == d.tx &&
                static_cast<int>(std::floor(player_.pos.y)) == d.ty) {
                blocked = true;
            }
            for (const auto& e : enemies_) {
                if (e.state == EnemyState::DEAD) continue;
                if (std::abs(e.pos.x - (d.tx + 0.5f)) < 0.65f &&
                    std::abs(e.pos.y - (d.ty + 0.5f)) < 0.65f) {
                    blocked = true;
                    break;
                }
            }
            if (blocked) {
                d.opening = true;
                d.closing = false;
            } else {
                d.openAmount -= doorSpeed * dt;
                if (d.openAmount <= 0.0f) {
                    d.openAmount = 0.0f;
                    d.closing = false;
                }
            }
        }
    }
}

void Game::updatePickups(float dt) {
    for (auto& pk : pickups_) {
        if (pk.collected) continue;
        pk.bobOffset += dt * 3.5f;
        if ((pk.pos - player_.pos).lenSq() > 0.62f * 0.62f) continue;

        bool take = false;
        switch (pk.type) {
            case PickupType::MEDKIT:
                if (player_.health < 100) {
                    player_.health = std::min(100, player_.health + 30);
                    setStatus("MEDKIT +30 HEALTH", 1.8f);
                    audio_.play(SFX_PICKUP, 0.85f);
                    take = true;
                }
                break;
            case PickupType::ARMOR:
                if (player_.armor < 100) {
                    player_.armor = std::min(100, player_.armor + 35);
                    setStatus("COMBAT ARMOR +35", 1.8f);
                    audio_.play(SFX_PICKUP, 0.85f);
                    take = true;
                }
                break;
            case PickupType::AMMO_SHELLS:
                player_.ammoShells = std::min(60, player_.ammoShells + 8);
                setStatus("SCATTERGUN SHELLS +8", 1.8f);
                audio_.play(SFX_PICKUP, 0.8f);
                take = true;
                break;
            case PickupType::AMMO_CELLS:
                player_.ammoCells = std::min(180, player_.ammoCells + 25);
                setStatus("PLASMA CELLS +25", 1.8f);
                audio_.play(SFX_PICKUP, 0.8f);
                take = true;
                break;
            case PickupType::WEAPON_SHOTGUN:
                player_.hasWeapon[WEAPON_SHOTGUN] = true;
                player_.ammoShells = std::min(60, player_.ammoShells + 12);
                player_.currentWeapon = WEAPON_SHOTGUN;
                setStatus("ACQUIRED: ARC SCATTERGUN [2]", 2.6f);
                audio_.play(SFX_KEYCARD, 0.85f);
                take = true;
                break;
            case PickupType::WEAPON_PLASMA:
                player_.hasWeapon[WEAPON_PLASMA] = true;
                player_.ammoCells = std::min(180, player_.ammoCells + 45);
                player_.currentWeapon = WEAPON_PLASMA;
                setStatus("ACQUIRED: PLASMA RIFLE [3]", 2.6f);
                audio_.play(SFX_KEYCARD, 0.85f);
                take = true;
                break;
            case PickupType::KEY_CYAN:
                player_.hasKeyCyan = true;
                setStatus("ACQUIRED: CYAN KEYCARD", 2.8f);
                audio_.play(SFX_KEYCARD, 0.95f);
                take = true;
                break;
            case PickupType::KEY_RED:
                player_.hasKeyRed = true;
                setStatus("ACQUIRED: RED KEYCARD", 2.8f);
                audio_.play(SFX_KEYCARD, 0.95f);
                take = true;
                break;
        }

        if (take) {
            pk.collected = true;
            player_.pickupFlash = 0.55f;
        }
    }
}

bool Game::hasLineOfSight(const Vec2& a, const Vec2& b) const {
    Vec2 diff = b - a;
    float dist = diff.len();
    if (dist < 0.05f) return true;
    Vec2 dir = diff * (1.0f / dist);
    const float step = 0.14f;
    for (float d = 0.2f; d < dist - 0.15f; d += step) {
        Vec2 p = a + dir * d;
        int tx = static_cast<int>(std::floor(p.x));
        int ty = static_cast<int>(std::floor(p.y));
        if (level_.isSolidAt(tx, ty)) return false;
    }
    return true;
}

void Game::alertNearbyEnemies(const Vec2& origin, float radius) {
    float r2 = radius * radius;
    for (auto& e : enemies_) {
        if (e.state != EnemyState::IDLE) continue;
        if ((e.pos - origin).lenSq() <= r2) {
            e.state = EnemyState::CHASE;
            e.attackCooldown = randRange(0.4f, 1.0f);
        }
    }
}

void Game::updateEnemies(float dt) {
    for (int i = 0; i < static_cast<int>(enemies_.size()); ++i) {
        Enemy& e = enemies_[static_cast<size_t>(i)];
        if (e.state == EnemyState::DEAD) continue;

        e.animTimer += dt;
        e.painFlash = std::max(0.0f, e.painFlash - dt);
        e.attackCooldown = std::max(0.0f, e.attackCooldown - dt);

        Vec2 toPlayer = player_.pos - e.pos;
        float dist = toPlayer.len();
        bool los = (dist < 15.0f) && hasLineOfSight(e.pos, player_.pos);

        if (e.state == EnemyState::IDLE) {
            if (los && dist < 11.5f) {
                e.state = EnemyState::CHASE;
                e.attackCooldown = 0.65f;
                playSpatialSfx(SFX_ROBOT_ALERT, e.pos, 0.85f);
            }
            continue;
        }

        if (e.state == EnemyState::PAIN) {
            e.stateTimer -= dt;
            if (e.stateTimer <= 0.0f) {
                e.state = EnemyState::CHASE;
            }
            continue;
        }

        if (e.state == EnemyState::WINDUP) {
            e.stateTimer -= dt;
            if (e.stateTimer <= 0.0f) {
                // Fire projectile toward player
                Vec2 aimDir = toPlayer.normalized();
                float spread = (e.type == ENEMY_WASP) ? 0.045f : 0.03f;
                float a = std::atan2(aimDir.y, aimDir.x) + randRange(-spread, spread);
                Vec2 shotDir{std::cos(a), std::sin(a)};

                Projectile p;
                p.pos = e.pos + shotDir * (e.radius + 0.15f);
                p.fromPlayer = false;
                if (e.type == ENEMY_GOLIATH) {
                    p.heavy = true;
                    p.vel = shotDir * 6.4f;
                    p.damage = 22;
                    p.radius = 0.22f;
                    spawnLight(e.pos, 4.5f, 1.0f, 0.45f, 0.12f, 1.4f, 0.15f);
                } else {
                    p.heavy = false;
                    p.vel = shotDir * (e.type == ENEMY_WASP ? 8.0f : 7.6f);
                    p.damage = (e.type == ENEMY_WASP) ? 9 : 11;
                    p.radius = 0.14f;
                    spawnLight(e.pos, 3.2f, 1.0f, 0.2f, 0.15f, 1.0f, 0.12f);
                }
                p.ttl = 3.2f;
                projectiles_.push_back(p);
                playSpatialSfx(SFX_ROBOT_SHOOT, e.pos, 0.85f);

                if (e.burstRemaining > 1) {
                    e.burstRemaining--;
                    e.stateTimer = 0.18f;
                } else {
                    e.state = EnemyState::CHASE;
                    if (e.type == ENEMY_WASP) e.attackCooldown = randRange(1.1f, 1.7f);
                    else if (e.type == ENEMY_SENTINEL) e.attackCooldown = randRange(1.4f, 2.1f);
                    else e.attackCooldown = randRange(1.6f, 2.3f);
                }
            }
            continue;
        }

        // CHASE state
        if (los && e.attackCooldown <= 0.0f && dist < 11.5f) {
            e.state = EnemyState::WINDUP;
            e.stateTimer = (e.type == ENEMY_GOLIATH) ? 0.46f : 0.32f;
            e.burstRemaining = (e.type == ENEMY_SENTINEL) ? 2 : 1;
            continue;
        }

        // Move toward player (and strafe slightly for Wasp drones)
        Vec2 desired{0.0f, 0.0f};
        Vec2 dir = toPlayer.normalized();
        float preferredDist = (e.type == ENEMY_WASP) ? 3.2f : (e.type == ENEMY_SENTINEL ? 2.6f : 3.5f);
        if (dist > preferredDist || !los) {
            desired += dir;
        } else if (dist < preferredDist * 0.55f) {
            desired -= dir * 0.6f;
        }
        if (e.type == ENEMY_WASP && los) {
            Vec2 perp{-dir.y * e.strafeDir, dir.x * e.strafeDir};
            desired += perp * 0.7f;
            if (static_cast<int>(e.animTimer * 0.5f) != static_cast<int>((e.animTimer - dt) * 0.5f)) {
                e.strafeDir = -e.strafeDir;
            }
        }

        if (desired.lenSq() > 0.001f) {
            Vec2 stepVec = desired.normalized() * (e.speed * dt);
            Vec2 tryX{e.pos.x + stepVec.x, e.pos.y};
            bool hitPlayerX = (tryX - player_.pos).lenSq() < (e.radius + 0.35f) * (e.radius + 0.35f);
            if (!hitPlayerX && !collidesWithWorld(tryX, e.radius, true, i)) {
                e.pos.x = tryX.x;
            }
            Vec2 tryY{e.pos.x, e.pos.y + stepVec.y};
            bool hitPlayerY = (tryY - player_.pos).lenSq() < (e.radius + 0.35f) * (e.radius + 0.35f);
            if (!hitPlayerY && !collidesWithWorld(tryY, e.radius, true, i)) {
                e.pos.y = tryY.y;
            }
        }
    }
}

void Game::updateProjectiles(float dt) {
    for (size_t i = 0; i < projectiles_.size();) {
        Projectile& p = projectiles_[i];
        p.ttl -= dt;
        p.pos += p.vel * dt;

        bool destroy = (p.ttl <= 0.0f);
        int tx = static_cast<int>(std::floor(p.pos.x));
        int ty = static_cast<int>(std::floor(p.pos.y));
        if (!destroy && level_.isSolidAt(tx, ty)) {
            destroy = true;
            if (p.fromPlayer) {
                spawnLight(p.pos, 3.0f, 0.25f, 0.9f, 1.0f, 1.0f, 0.14f);
            } else if (p.heavy) {
                spawnLight(p.pos, 3.8f, 1.0f, 0.45f, 0.15f, 1.2f, 0.18f);
            }
        }

        if (!destroy && p.fromPlayer) {
            for (size_t ei = 0; ei < enemies_.size(); ++ei) {
                if (enemies_[ei].state == EnemyState::DEAD) continue;
                float r = enemies_[ei].radius + p.radius;
                if ((enemies_[ei].pos - p.pos).lenSq() <= r * r) {
                    damageEnemy(ei, p.damage);
                    player_.hitMarkerTimer = 0.18f;
                    spawnLight(p.pos, 3.4f, 0.3f, 0.95f, 1.0f, 1.2f, 0.14f);
                    destroy = true;
                    break;
                }
            }
        }

        if (!destroy && p.fromPlayer) {
            for (size_t bi = 0; bi < barrels_.size(); ++bi) {
                if (barrels_[bi].exploded) continue;
                float r = 0.28f + p.radius;
                if ((barrels_[bi].pos - p.pos).lenSq() <= r * r) {
                    barrels_[bi].hp -= p.damage;
                    player_.hitMarkerTimer = 0.18f;
                    if (barrels_[bi].hp <= 0) explodeBarrel(bi);
                    destroy = true;
                    break;
                }
            }
        }

        if (!destroy && !p.fromPlayer) {
            float r = 0.28f + p.radius;
            if ((player_.pos - p.pos).lenSq() <= r * r) {
                damagePlayer(p.damage);
                destroy = true;
            }
        }

        if (destroy) {
            projectiles_.erase(projectiles_.begin() + static_cast<ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}

void Game::updateEffectsAndLights(float dt) {
    for (size_t i = 0; i < effects_.size();) {
        effects_[i].ttl -= dt;
        if (effects_[i].ttl <= 0.0f) {
            effects_.erase(effects_.begin() + static_cast<ptrdiff_t>(i));
        } else {
            ++i;
        }
    }

    for (size_t i = 0; i < lights_.size();) {
        lights_[i].ttl -= dt;
        if (lights_[i].ttl <= 0.0f) {
            lights_.erase(lights_.begin() + static_cast<ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}

}  // namespace nb
