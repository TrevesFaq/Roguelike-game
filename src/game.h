#pragma once

#include "map.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace foundry {

enum class Checkpoint;
enum class Outcome { Playing, Dead, Explosion, Escaped };
enum class Weapon { Pipe, Gear, Nailgun };
enum class Shot { Gear, Nail, Acid };

struct PlayerInput {
    Vec movement;
    std::optional<Vec> aim;
    bool attacking = false;
};

struct Projectile {
    Vec position;
    Vec velocity;
    Shot type;
    float lifetime;
};

struct FallenEnemy {
    Enemy enemy;
    float remaining;
};

struct CombatEffect {
    Vec position;
    float remaining;
    bool burst;
};

class Game {
public:
    static constexpr int maxHealth = 52;
    static constexpr float playerSpeed = 10.1f; // Floor cells per second.
    static constexpr float flashlightRadius = 5.6f;
    static constexpr float explosionRadius = 3.1f;
    static constexpr float escapeTime = 90.f;
    static constexpr float swingDuration = .22f;
    static constexpr float fireDuration = .18f;
    static constexpr float hurtDuration = .24f;
    static constexpr float enemyAttackDuration = .30f;
    static constexpr float enemyHurtDuration = .20f;
    static constexpr float deathDuration = .36f;
    static constexpr float sparkDuration = .23f;
    static constexpr float burstDuration = .34f;

    explicit Game(std::uint32_t seed);
    void update(float seconds, const PlayerInput& input = {});
    void interact();
    void select(Weapon weapon);
    void setPaused(bool value) { paused = value; }

    const Floor& map() const { return floors[level]; }
    FloorId currentFloor() const { return level; }
    Vec player() const { return position; }
    Vec facing() const { return aim; }
    float swing() const { return swingTime; }
    Vec swingDirection() const { return swingAim; }
    float firing() const { return fireTime; }
    Vec fireDirection() const { return fireAim; }
    Shot lastShot() const { return firedShot; }
    float hurt() const { return hurtTime; }
    float stride() const { return walkDistance; }
    bool walking() const { return moving; }
    float animationTime() const { return visualTime; }
    int health() const { return hp; }
    int gearCount() const { return gears; }
    int nailCount() const { return nails; }
    bool hasPipe() const { return pipe; }
    float pipeReadiness() const;
    bool hasNailgun() const { return nailgun; }
    Weapon weapon() const { return selected; }
    bool visible(Point p) const;
    bool lightsOn() const { return power; }
    bool talking() const { return dialogueLine >= 0; }
    std::wstring dialogueText() const;
    const std::vector<Projectile>& projectiles() const { return shots; }
    const std::vector<FallenEnemy>& fallenEnemies() const { return fallen; }
    const std::vector<CombatEffect>& combatEffects() const { return effects; }
    float blastTime() const { return blastFuse; }
    Vec blastPosition() const { return blast; }
    bool alarmActive() const { return armed; }
    float timeLeft() const { return static_cast<float>(remaining); }
    Outcome outcome() const { return result; }
    const std::wstring& message() const { return log; }
    const wchar_t* notice() const { return noticeTime > 0.f ? log.c_str() : L""; }
    const wchar_t* objective() const;
    const wchar_t* prompt() const;

private:
    Game() = default;
    friend bool writeTestCheckpoint(const Game&, const std::filesystem::path&, Checkpoint);
    friend std::optional<Game> loadCheckpoint(const std::filesystem::path&, Checkpoint);

    enum class Interaction { None, Up, Down, Panel, Survivor, Reactor, Exit };

    std::vector<Floor> floors = std::vector<Floor>(FloorCount);
    FloorId level = F1;
    Vec position;
    Vec aim{1.f, 0.f};
    Vec swingAim{1.f, 0.f};
    Vec fireAim{1.f, 0.f};
    int hp = maxHealth;
    int gears = 0;
    int nails = 0;
    bool pipe = false;
    bool nailgun = false;
    bool grateKey = false;
    bool basementKey = false;
    bool power = false;
    bool bomb = false;
    bool exitKey = false;
    bool armed = false;
    bool paused = false;
    double remaining = escapeTime;
    float attackCooldown = 0.f;
    float pipeCooldown = 0.f;
    float swingTime = 0.f;
    float fireTime = 0.f;
    float hurtTime = 0.f;
    float invulnerability = 0.f;
    float walkDistance = 0.f;
    float visualTime = 0.f;
    bool moving = false;
    Shot firedShot = Shot::Gear;
    Weapon selected = Weapon::Pipe;
    Outcome result = Outcome::Playing;
    std::wstring log = L"ВЫ ПОСЛЕДНИЙ ИЗ ЭКСПЕДИЦИИ.";
    float noticeTime = 3.f;
    int dialogueLine = -1;
    float dialogueTime = 0.f;
    Floor::Flags vision{};
    Floor::Distances paths{};
    Floor::Distances largePaths{};
    std::vector<Projectile> shots;
    std::vector<FallenEnemy> fallen;
    std::vector<CombatEffect> effects;
    Vec blast;
    float blastFuse = 0.f;
    float blastCooldown = 1.3f;
    unsigned waves = 0;

    Floor& floor() { return floors[level]; }
    Interaction nearby() const;
    void enter(FloorId destination, bool fromBelow);
    void collect();
    void setNote(const wchar_t* text);
    void advanceDialogue();
    void openEvacuationPassage();
    void refreshMap();
    void restorePower();
    void attack();
    void strikeWithPipe();
    void hurtEnemy(Enemy& enemy, int damage);
    bool takeDamage(int damage, const wchar_t* cause);
    void step(float dt, const PlayerInput& input);
    void updateShots(float dt);
    void updateEnemies(float dt);
    void moveEnemy(Enemy& enemy, float speed, float dt);
    void bossAction(Enemy& boss, float dt);
    void summonBossWave();
};

float enemyRadius(Mob mob);

} // namespace foundry
