#include "game.h"

#include <algorithm>
#include <cmath>

namespace foundry {
namespace {

constexpr float playerRadius = .92f;
constexpr float pipeReach = 2.9f;
constexpr float pipeRecovery = .62f;
constexpr int pipeDamage = 6;
constexpr float dialogueRate = 36.f;
constexpr float enemySight = 14.f;
constexpr float bossSight = 18.f;
constexpr float smallClearance = 1.25f;
constexpr float largeClearance = 2.2f;
constexpr std::array<const wchar_t*, 6> survivorLines{{
    L"СТОЙ. Я СВОЙ. ДУМАЛ, ИЗ ВАШЕЙ ЭКСПЕДИЦИИ НИКТО НЕ ВЫЖИЛ.",
    L"МЫ ПЕРЕГРЕЛИ ПЕЧЬ. ПОТОМ ИЗ РЕАКТОРА ПОЛЕЗЛО ЧТО-ТО ЖИВОЕ.",
    L"Я ЗАПЕР ЕГО НА МИНУС ВТОРОМ. ОБЕСТОЧИТЬ ЗАВОД УЖЕ ПОЗДНО.",
    L"ДЕРЖИ КЛЮЧ И ЗАРЯД. СНАЧАЛА УБЕЙ МАССУ, ПОТОМ ЗАМИНИРУЙ РЕАКТОР.",
    L"СРАБОТАЕТ АВАРИЙНЫЙ ПРОХОД НА ПЕРВОМ. ДАЛЬШЕ БЕГИ К ПОЖАРНОМУ ВЫХОДУ НА ТРЕТЬЕМ.",
    L"У ТЕБЯ БУДЕТ ПОЛТОРЫ МИНУТЫ. ИДИ. Я ПРИКРОЮ ДВЕРЬ."
}};

const wchar_t* name(Mob kind) {
    switch (kind) {
    case Mob::Worker: return L"РАБОЧИЙ";
    case Mob::Screamer: return L"ОРУЩИЙ";
    case Mob::Crawler: return L"ПОЛЗУН";
    case Mob::Spitter: return L"КИСЛОТОПЛЮЙ";
    case Mob::Spider: return L"ПАУК";
    case Mob::Giant: return L"ГИГАНТ";
    case Mob::Exploder: return L"ВЗРЫВНОЙ";
    case Mob::Vomiter: return L"БЛЕВУН";
    case Mob::Boss: return L"МАССА РЕАКТОРА";
    }
    return L"МОНСТР";
}

bool ranged(Mob kind) {
    return kind == Mob::Spitter || kind == Mob::Vomiter;
}

float enemySpeed(Mob kind) {
    switch (kind) {
    case Mob::Giant: return 4.4f;
    case Mob::Crawler: return 5.1f;
    case Mob::Spider:
    case Mob::Screamer: return 6.6f;
    case Mob::Exploder: return 6.9f;
    default: return 5.8f;
    }
}

Point pathCellNear(const Floor& floor, Vec p, float clearance, const Floor::Distances* paths = nullptr) {
    const Point cell = cellAt(p);
    Point best = nowhere;
    float gap = 5.f;
    for (int y = cell.y - 3; y <= cell.y + 3; ++y) {
        for (int x = cell.x - 3; x <= cell.x + 3; ++x) {
            const Point next{x, y};
            const float distance = length(middle(next) - p);
            if (distance < gap && floor.fits(middle(next), clearance) &&
                (!paths || (*paths)[Floor::index(next)] >= 0) &&
                floor.clearLine(cell, next)) {
                best = next;
                gap = distance;
            }
        }
    }
    return best;
}

} // namespace

float enemyRadius(Mob mob) {
    switch (mob) {
    case Mob::Boss: return 2.2f;
    case Mob::Giant: return 1.63f;
    case Mob::Spider: return 1.25f;
    case Mob::Crawler: return .69f;
    case Mob::Exploder: return .86f;
    case Mob::Spitter:
    case Mob::Vomiter: return 1.07f;
    default: return .96f;
    }
}

Game::Game(std::uint32_t seed) {
    std::mt19937 random(seed);
    for (int id = 0; id < FloorCount; ++id) {
        floors[id] = makeFloor(static_cast<FloorId>(id), random);
    }
    position = middle(map().entry);
    refreshMap();
}

bool Game::visible(Point p) const {
    return Floor::contains(p) && vision[Floor::index(p)];
}

void Game::refreshMap() {
    const Point cell = cellAt(position);
    if (!map().enemies.empty()) {
        const Point start = pathCellNear(map(), position, smallClearance);
        paths = map().distancesFrom(start == nowhere ? cell : start, smallClearance);
        if (std::any_of(map().enemies.begin(), map().enemies.end(), [](const Enemy& enemy) {
            return enemyRadius(enemy.kind) > smallClearance;
        })) {
            const Point wideStart = pathCellNear(map(), position, largeClearance);
            largePaths = map().distancesFrom(wideStart == nowhere ? cell : wideStart, largeClearance);
        }
    }
    if (power) {
        vision.fill(true);
        floor().seen.fill(true);
        return;
    }
    vision.fill(false);
    const int radius = static_cast<int>(flashlightRadius) + 1;
    for (int y = std::max(0, cell.y - radius); y < std::min(Floor::height, cell.y + radius + 1); ++y) {
        for (int x = std::max(0, cell.x - radius); x < std::min(Floor::width, cell.x + radius + 1); ++x) {
            const Point p{x, y};
            const int dx = x - cell.x;
            const int dy = y - cell.y;
            const int index = Floor::index(p);
            vision[index] = dx * dx + dy * dy <= flashlightRadius * flashlightRadius && map().clearLine(cell, p);
            floor().seen[index] = floor().seen[index] || vision[index];
        }
    }
}

void Game::setNote(const wchar_t* text) {
    log = text;
    noticeTime = 2.8f;
}

std::wstring Game::dialogueText() const {
    if (!talking()) return {};
    return std::wstring(survivorLines[dialogueLine]).substr(0, static_cast<std::size_t>(dialogueTime * dialogueRate));
}

void Game::advanceDialogue() {
    const auto length = std::char_traits<wchar_t>::length(survivorLines[dialogueLine]);
    if (dialogueTime * dialogueRate < length) {
        dialogueTime = (length + 1.f) / dialogueRate;
        return;
    }
    dialogueTime = 0.f;
    if (++dialogueLine == survivorLines.size()) {
        dialogueLine = -1;
        bomb = true;
        setNote(L"ПОЛУЧЕНЫ ЗАРЯД И КЛЮЧ ОТ РЕАКТОРНОГО ЗАЛА.");
    }
}

void Game::collect() {
    Item& item = floor().items[Floor::index(cellAt(position))];
    switch (item) {
    case Item::None: return;
    case Item::Pipe:
        pipe = true;
        selected = Weapon::Pipe;
        setNote(L"ТРУБА ПОДОБРАНА. ЛКМ / ПРОБЕЛ ДЛЯ УДАРА.");
        break;
    case Item::Gear:
        gears += 2;
        setNote(L"НАЙДЕНЫ ШЕСТЕРЁНКИ.");
        break;
    case Item::Nailgun:
        nailgun = true;
        nails += 24;
        selected = Weapon::Nailgun;
        setNote(L"ГВОЗДЕМЁТ ПОДОБРАН. ЦЕЛЬТЕСЬ МЫШЬЮ.");
        break;
    case Item::Nails:
        nails += 12;
        setNote(L"НАЙДЕНЫ ГВОЗДИ.");
        break;
    case Item::Medkit:
        if (hp == maxHealth) return;
        hp = std::min(maxHealth, hp + 20);
        setNote(L"АПТЕЧКА ВОССТАНОВИЛА ЗДОРОВЬЕ.");
        break;
    case Item::GrateKey:
        grateKey = true;
        setNote(L"КЛЮЧ ОТ РЕШЁТКИ НАЙДЕН.");
        break;
    case Item::BasementKey:
        basementKey = true;
        setNote(L"КЛЮЧ ОТ ПОДВАЛА НАЙДЕН. ВЕРНИТЕСЬ НА 1 ЭТАЖ.");
        break;
    }
    item = Item::None;
}

void Game::enter(FloorId destination, bool fromBelow) {
    level = destination;
    position = middle(fromBelow ? map().down : map().up);
    shots.clear();
    fallen.clear();
    effects.clear();
    blastFuse = 0.f;
    swingTime = 0.f;
    fireTime = 0.f;
    moving = false;
    noticeTime = 0.f;
    refreshMap();
}

Game::Interaction Game::nearby() const {
    const Floor& current = map();
    const std::array<Point, 6> objects{{current.up, current.down, current.panel, current.survivor,
                                        current.reactor, current.exit}};
    Interaction closest = Interaction::None;
    float best = 3.2f;
    for (std::size_t i = 0; i < objects.size(); ++i) {
        const Point object = objects[i];
        if (object == nowhere) continue;
        const float gap = length(middle(object) - position);
        if (gap < best && map().clearLine(cellAt(position), object)) {
            closest = static_cast<Interaction>(i + 1);
            best = gap;
        }
    }
    return closest;
}

void Game::interact() {
    if (paused || result != Outcome::Playing) return;
    if (talking()) {
        advanceDialogue();
        return;
    }
    switch (nearby()) {
    case Interaction::Up:
        if (level == F1 && !pipe) setNote(L"СНАЧАЛА ПОДБЕРИТЕ ТРУБУ.");
        else if (level == F2 && !grateKey) setNote(L"НУЖЕН КЛЮЧ ОТ РЕШЁТКИ.");
        else enter(static_cast<FloorId>(level + 1), true);
        break;
    case Interaction::Down:
        if (level == F1 && !basementKey) setNote(L"НУЖЕН КЛЮЧ ОТ ПОДВАЛА.");
        else if (level == B1 && !bomb) setNote(L"ВХОД В РЕАКТОРНЫЙ ЗАЛ ЗАПЕРТ.");
        else enter(static_cast<FloorId>(level - 1), false);
        break;
    case Interaction::Panel:
        if (!power) restorePower();
        break;
    case Interaction::Survivor:
        if (power && !bomb) {
            dialogueLine = 0;
            dialogueTime = 0.f;
        }
        break;
    case Interaction::Reactor:
        if (!exitKey) setNote(L"СНАЧАЛА УНИЧТОЖЬТЕ МАССУ.");
        else if (!armed) {
            armed = true;
            openEvacuationPassage();
            setNote(L"ЗАРЯД УСТАНОВЛЕН. АВАРИЙНЫЙ ПРОХОД НА 1 ЭТАЖЕ ОТКРЫТ.");
        }
        break;
    case Interaction::Exit:
        if (exitKey && armed) {
            result = Outcome::Escaped;
            log = L"ВЫ ВЫБРАЛИСЬ С ЗАВОДА.";
        } else setNote(L"ПОЖАРНЫЙ ВЫХОД ЗАПЕРТ.");
        break;
    case Interaction::None: break;
    }
}

void Game::openEvacuationPassage() {
    Floor& first = floors[F1];
    for (Point p : first.servicePassage) {
        const int index = Floor::index(p);
        if (first.tiles[index] == Tile::Wall) first.tiles[index] = Tile::Bridge;
    }
}

void Game::restorePower() {
    power = true;
    Floor& third = floors[F3];
    for (Point p : third.gate) third.tiles[Floor::index(p)] = Tile::Bridge;
    for (int id = B1; id <= F3; ++id) {
        auto& enemies = floors[id].enemies;
        for (Enemy& enemy : enemies) {
            Mob next = Mob::Spider;
            switch (enemy.kind) {
            case Mob::Screamer:
                if (id == F1 || id == F2) next = Mob::Giant;
                break;
            case Mob::Crawler: next = Mob::Exploder; break;
            case Mob::Spitter: next = Mob::Vomiter; break;
            default: break;
            }
            if (!floors[id].fits(enemy.position, enemyRadius(next))) {
                const Point space = pathCellNear(floors[id], enemy.position, enemyRadius(next));
                if (space != nowhere) {
                    enemy.position = middle(space);
                    enemy.waypoint = nowhere;
                }
            }
            enemy.kind = next;
            enemy.hp = std::min(enemyHealth(next), enemy.hp);
        }
    }
    for (int id = F1; id <= F3; ++id) {
        Floor& destination = floors[id];
        for (Point step : directions) {
            const Point spawn = destination.reinforcement + step;
            const bool occupied = std::any_of(destination.enemies.begin(), destination.enemies.end(),
                [spawn](const Enemy& enemy) { return length(enemy.position - middle(spawn)) < 3.f; });
            if (destination.fits(middle(spawn), 1.63f) && !occupied) {
                destination.enemies.push_back(makeEnemy(spawn, id == F3 ? Mob::Exploder : Mob::Giant));
                break;
            }
        }
    }
    setNote(L"СВЕТ ВКЛЮЧЁН. НАВЕРХУ ЧТО-ТО ДВИЖЕТСЯ.");
    refreshMap();
}

void Game::select(Weapon weapon) {
    if (paused || talking() || result != Outcome::Playing) return;
    if (weapon == Weapon::Nailgun && !nailgun) setNote(L"ГВОЗДЕМЁТ НАХОДИТСЯ В ПОДВАЛЕ.");
    else selected = weapon;
}

float Game::pipeReadiness() const {
    return 1.f - std::clamp(pipeCooldown / pipeRecovery, 0.f, 1.f);
}

void Game::strikeWithPipe() {
    swingTime = swingDuration;
    swingAim = aim;
    const Point cell = cellAt(position);
    for (Enemy& enemy : floor().enemies) {
        const Vec offset = enemy.position - position;
        if (enemy.hp > 0 && length(offset) <= pipeReach + enemyRadius(enemy.kind) &&
            dot(directionOf(offset), aim) > .3f && map().clearLine(cell, cellAt(enemy.position))) {
            hurtEnemy(enemy, pipeDamage);
        }
    }
    for (Point machine : map().machines) {
        if (map().tile(machine) != Tile::Machine || length(middle(machine) - position) > pipeReach + 2.f) continue;
        bool hit = false;
        for (int y = -1; y <= 1; ++y) {
            for (int x = -1; x <= 1; ++x) {
                const Point edge = machine + Point{x, y};
                const Vec offset = middle(edge) - position;
                if (length(offset) <= pipeReach && dot(directionOf(offset), aim) > .3f &&
                    map().clearLine(cell, edge)) hit = true;
            }
        }
        if (hit) {
            for (int y = -1; y <= 1; ++y) {
                for (int x = -1; x <= 1; ++x) floor().tiles[Floor::index(machine + Point{x, y})] = Tile::Floor;
            }
            gears += 4;
            if (nailgun) nails += 5;
            setNote(nailgun ? L"СТАНОК РАЗБИТ. +4 ШЕСТЕРЁНКИ, +5 ГВОЗДЕЙ." : L"СТАНОК РАЗБИТ. +4 ШЕСТЕРЁНКИ.");
            refreshMap();
        }
    }
}

void Game::attack() {
    if (selected == Weapon::Pipe) {
        if (pipeCooldown > 0.f) return;
        pipeCooldown = pipeRecovery;
        if (pipe) strikeWithPipe();
        else setNote(L"СНАЧАЛА ПОДБЕРИТЕ ТРУБУ.");
        return;
    }
    if (attackCooldown > 0.f) return;
    const bool usingNails = selected == Weapon::Nailgun;
    int& ammo = usingNails ? nails : gears;
    attackCooldown = usingNails ? .25f : .47f;
    if (ammo == 0) {
        setNote(L"БОЕПРИПАСЫ КОНЧИЛИСЬ. СМЕНИТЕ ОРУЖИЕ.");
        return;
    }
    --ammo;
    fireTime = fireDuration;
    fireAim = aim;
    firedShot = usingNails ? Shot::Nail : Shot::Gear;
    shots.push_back({position, aim * (usingNails ? 26.f : 17.f), firedShot, usingNails ? .68f : .75f});
}

void Game::hurtEnemy(Enemy& enemy, int damage) {
    const int armor = enemy.kind == Mob::Boss || enemy.kind == Mob::Giant ? 1 : 0;
    const int previousHealth = enemy.hp;
    enemy.hp -= std::max(1, damage - armor);
    enemy.alert = true;
    enemy.flash = enemyHurtDuration;
    effects.push_back({enemy.position, sparkDuration, false});
    if (enemy.hp <= 0) fallen.push_back({enemy, deathDuration});
    if (enemy.kind == Mob::Boss) {
        const int halfHealth = enemyHealth(Mob::Boss) / 2;
        if (enemy.hp > 0) {
            if (previousHealth > halfHealth && enemy.hp <= halfHealth) {
                enemy.cooldown = std::min(enemy.cooldown, .55f);
                setNote(L"МАССА ОТОРВАЛАСЬ ОТ РЕАКТОРА. ИДЁТ НОВАЯ ВОЛНА!");
            }
            return;
        }
        exitKey = true;
        blastFuse = 0.f;
        setNote(L"МАССА УНИЧТОЖЕНА. КЛЮЧ ОТ ПОЖАРНОГО ВЫХОДА У ВАС.");
    } else if (enemy.hp <= 0 && nailgun) {
        nails += 4;
    }
}

bool Game::takeDamage(int damage, const wchar_t* cause) {
    if (invulnerability > 0.f) return false;
    invulnerability = .86f;
    hurtTime = hurtDuration;
    effects.push_back({position, sparkDuration, false});
    hp = std::max(0, hp - damage);
    if (hp == 0) {
        log = std::wstring(cause) + L" / СМЕРТЕЛЬНЫЙ УРОН";
        result = Outcome::Dead;
    }
    return true;
}

void Game::update(float seconds, const PlayerInput& input) {
    if (talking() && !paused) {
        dialogueTime = std::min(5.f, dialogueTime + seconds);
        return;
    }
    // Small steps keep characters and projectiles from skipping through walls.
    while (seconds > .00001f && !paused && result == Outcome::Playing) {
        const float dt = std::min(seconds, 1.f / 120.f);
        step(dt, input);
        seconds -= dt;
    }
}

void Game::step(float dt, const PlayerInput& input) {
    if (noticeTime > 0.f) noticeTime -= dt;
    if (armed) {
        remaining -= dt;
        if (remaining <= .0001f) {
            remaining = 0.f;
            result = Outcome::Explosion;
            log = L"РЕАКТОР ВЗОРВАЛСЯ.";
            return;
        }
    }
    attackCooldown -= dt;
    pipeCooldown -= dt;
    swingTime -= dt;
    fireTime -= dt;
    hurtTime -= dt;
    invulnerability -= dt;
    visualTime += dt;
    for (auto& corpse : fallen) corpse.remaining -= dt;
    for (auto& effect : effects) effect.remaining -= dt;
    fallen.erase(std::remove_if(fallen.begin(), fallen.end(),
                                [](const FallenEnemy& corpse) { return corpse.remaining <= 0.f; }), fallen.end());
    effects.erase(std::remove_if(effects.begin(), effects.end(),
                                [](const CombatEffect& effect) { return effect.remaining <= 0.f; }), effects.end());
    const Vec previousPosition = position;
    const Point before = cellAt(position);
    const Vec movement = directionOf(input.movement) * (playerSpeed * dt);
    for (Vec axis : {Vec{movement.x, 0.f}, Vec{0.f, movement.y}}) {
        const Vec next = position + axis;
        if (!map().fits(next, playerRadius)) continue;
        const bool blocked = std::any_of(map().enemies.begin(), map().enemies.end(), [&](const Enemy& enemy) {
            const float gap = length(next - enemy.position);
            return enemy.hp > 0 && gap < playerRadius + enemyRadius(enemy.kind) - .15f &&
                   gap < length(position - enemy.position);
        });
        if (!blocked) position = next;
    }
    const float traveled = length(position - previousPosition);
    moving = traveled > .0001f;
    walkDistance += traveled;
    if (cellAt(position) != before) refreshMap();
    collect();
    if (input.aim && length(*input.aim - position) > .04f) aim = directionOf(*input.aim - position);
    if (input.attacking) attack();
    updateShots(dt);
    if (result == Outcome::Playing) updateEnemies(dt);
}

void Game::updateShots(float dt) {
    for (Projectile& shot : shots) {
        shot.position = shot.position + shot.velocity * dt;
        shot.lifetime -= dt;
        if (!map().walkable(cellAt(shot.position))) {
            effects.push_back({shot.position - shot.velocity * dt, sparkDuration, false});
            shot.lifetime = 0.f;
        }
        if (shot.lifetime <= 0.f) continue;
        if (shot.type == Shot::Acid) {
            if (length(shot.position - position) < playerRadius + .12f) {
                takeDamage(3, L"КИСЛОТА");
                shot.lifetime = 0.f;
            }
        } else {
            for (Enemy& enemy : floor().enemies) {
                if (enemy.hp > 0 && length(shot.position - enemy.position) < enemyRadius(enemy.kind) + .16f) {
                    hurtEnemy(enemy, shot.type == Shot::Nail ? 14 : 9);
                    shot.lifetime = 0.f;
                    break;
                }
            }
        }
    }
    shots.erase(std::remove_if(shots.begin(), shots.end(),
                               [](const Projectile& shot) { return shot.lifetime <= 0.f; }), shots.end());
}

void Game::moveEnemy(Enemy& enemy, float speed, float dt) {
    const float radius = enemyRadius(enemy.kind);
    const bool large = radius > smallClearance;
    const auto& route = large ? largePaths : paths;
    const float clearance = large ? largeClearance : smallClearance;
    const Point cell = cellAt(enemy.position);
    const float gap = length(position - enemy.position);
    const auto stepToward = [&](Vec target) {
        const Vec offset = target - enemy.position;
        return map().slide(enemy.position, directionOf(offset) * std::min(speed * dt, length(offset)), radius);
    };

    Vec target = position;
    const bool close = gap <= 3.5f && map().clearLine(cell, cellAt(position));
    if (close && gap < playerRadius + radius - .03f) return;
    const bool canStepDirectly = close && length(stepToward(position) - enemy.position) > .0001f;
    if (canStepDirectly) {
        enemy.waypoint = nowhere;
    } else {
        if (enemy.waypoint == nowhere || route[Floor::index(enemy.waypoint)] < 0) {
            enemy.waypoint = pathCellNear(map(), enemy.position, clearance, &route);
        }
        if (enemy.waypoint == nowhere) return;
        if (length(middle(enemy.waypoint) - enemy.position) < .055f) {
            const int here = route[Floor::index(cell)];
            if (here <= 0) return;
            for (Point offset : directions) {
                const Point next = cell + offset;
                if (map().walkable(next) && route[Floor::index(next)] == here - 1) {
                    enemy.waypoint = next;
                    break;
                }
            }
        }
        target = middle(enemy.waypoint);
    }
    const Vec next = stepToward(target);
    if (length(next - enemy.position) <= .0001f) {
        enemy.waypoint = nowhere;
        return;
    }
    for (const Enemy& other : map().enemies) {
        const float gap = length(next - other.position);
        const float spacing = .8f * (enemyRadius(enemy.kind) + enemyRadius(other.kind));
        if (&other != &enemy && other.hp > 0 && gap < spacing && gap < length(enemy.position - other.position)) return;
    }
    const Vec moved = next - enemy.position;
    const float traveled = length(moved);
    enemy.moving = traveled > .0001f;
    enemy.stride += traveled;
    if (std::abs(moved.x) > .001f && enemy.strike <= 0.f) enemy.faceLeft = moved.x < 0.f;
    enemy.position = next;
}

void Game::bossAction(Enemy& boss, float dt) {
    const bool secondPhase = boss.hp <= enemyHealth(Mob::Boss) / 2;
    const float gap = length(boss.position - position);
    if (secondPhase) moveEnemy(boss, 5.f, dt);
    if (gap < 3.25f && takeDamage(secondPhase ? 6 : 5, name(boss.kind))) {
        boss.strike = enemyAttackDuration;
        boss.faceLeft = position.x < boss.position.x;
    }

    if (blastFuse > 0.f) {
        blastFuse -= dt;
        if (blastFuse <= 0.f) {
            effects.push_back({blast, burstDuration, true});
            if (length(position - blast) < explosionRadius) takeDamage(8, L"УДАРНАЯ ВОЛНА");
        }
    } else if (secondPhase && (blastCooldown -= dt) <= 0.f && gap < 18.f) {
        blast = position;
        blastFuse = 1.35f;
        blastCooldown = 2.6f;
        boss.strike = enemyAttackDuration;
        boss.faceLeft = position.x < boss.position.x;
        setNote(L"УХОДИТЕ ИЗ ЗОНЫ УДАРА!");
    }
}

void Game::summonBossWave() {
    auto& enemies = floor().enemies;
    const auto boss = std::find_if(enemies.begin(), enemies.end(),
                                   [](const Enemy& enemy) { return enemy.kind == Mob::Boss; });
    if (boss == enemies.end() || !boss->alert || boss->cooldown > 0.f ||
        length(boss->position - position) > 23.f) return;

    const bool secondPhase = boss->hp <= enemyHealth(Mob::Boss) / 2;
    const int aliveLimit = secondPhase ? 16 : 8;
    const int waveSize = secondPhase ? 8 : 4;
    const int alive = static_cast<int>(enemies.size()) - 1;
    const int count = std::min(waveSize, aliveLimit - alive);
    if (count <= 0) return;

    const Point center = cellAt(boss->position);
    boss->cooldown = secondPhase ? 4.f : 4.8f;
    boss->strike = enemyAttackDuration;
    constexpr std::array<Point, 16> spawnOffsets{{
        {0, -6}, {6, 0}, {0, 6}, {-6, 0},
        {5, -5}, {5, 5}, {-5, 5}, {-5, -5},
        {3, -9}, {9, 3}, {-3, 9}, {-9, -3},
        {-3, -9}, {9, -3}, {3, 9}, {-9, 3},
    }};
    constexpr std::array<Mob, 8> roster{{
        Mob::Spider, Mob::Exploder, Mob::Vomiter, Mob::Spider,
        Mob::Exploder, Mob::Giant, Mob::Vomiter, Mob::Spider,
    }};
    int spawned = 0;
    const unsigned start = waves++ * 3;
    for (std::size_t i = 0; i < spawnOffsets.size() && spawned < count; ++i) {
        const Point p = center + spawnOffsets[(start + i) % spawnOffsets.size()];
        const Vec at = middle(p);
        const Mob kind = roster[(start + spawned) % roster.size()];
        if (!map().fits(at, enemyRadius(kind)) || length(at - position) < 5.f) continue;
        const bool occupied = std::any_of(enemies.begin(), enemies.end(), [&](const Enemy& enemy) {
            return length(enemy.position - at) < enemyRadius(enemy.kind) + enemyRadius(kind) + .25f;
        });
        if (occupied) continue;
        Enemy minion = makeEnemy(p, kind);
        minion.alert = true;
        enemies.push_back(minion);
        ++spawned;
    }
}

void Game::updateEnemies(float dt) {
    auto& enemies = floor().enemies;
    for (Enemy& enemy : enemies) {
        if (enemy.hp <= 0) continue;
        const Vec offset = position - enemy.position;
        const float gap = length(offset);
        const float sight = enemy.kind == Mob::Boss ? bossSight : enemySight;
        enemy.moving = false;
        enemy.strike -= dt;
        enemy.flash -= dt;
        if (!enemy.alert && gap < sight && map().clearLine(cellAt(enemy.position), cellAt(position))) {
            enemy.alert = true;
        }
        if (!enemy.alert) continue;
        // Once alerted, movement keeps using the route to the player. A clear
        // line is needed again only when a monster is close enough to attack.
        const bool line = gap < 8.f && map().clearLine(cellAt(enemy.position), cellAt(position));
        enemy.cooldown -= dt;
        if (enemy.kind == Mob::Boss) {
            bossAction(enemy, dt);
        } else if (enemy.kind == Mob::Exploder && (enemy.fuse >= 0.f || (gap < 2.2f && line))) {
            if (enemy.fuse < 0.f) {
                enemy.fuse = .7f;
                enemy.faceLeft = offset.x < 0.f;
            }
            enemy.fuse -= dt;
            if (enemy.fuse <= 0.f) {
                if (gap < 3.f && line) takeDamage(6, L"ВЗРЫВ");
                effects.push_back({enemy.position, burstDuration, true});
                fallen.push_back({enemy, deathDuration});
                enemy.hp = 0;
            }
        } else if (ranged(enemy.kind) && line && gap < 8.f) {
            if (enemy.cooldown <= 0.f) {
                shots.push_back({enemy.position, directionOf(offset) * 10.f, Shot::Acid, 1.15f});
                enemy.cooldown = 1.7f;
                enemy.strike = enemyAttackDuration;
                enemy.faceLeft = offset.x < 0.f;
            }
        } else if (gap < playerRadius + enemyRadius(enemy.kind) + .16f && line) {
            if (takeDamage(enemy.kind == Mob::Giant ? 5 : 2, name(enemy.kind))) {
                enemy.strike = enemyAttackDuration;
                enemy.faceLeft = offset.x < 0.f;
            }
        } else {
            moveEnemy(enemy, enemySpeed(enemy.kind), dt);
        }
        if (result != Outcome::Playing) break;
    }
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(),
                                 [](const Enemy& enemy) { return enemy.hp <= 0; }), enemies.end());
    if (level == B2 && result == Outcome::Playing) summonBossWave();
}

const wchar_t* Game::objective() const {
    if (armed) return L"ДОБЕРИТЕСЬ ДО ПОЖАРНОГО ВЫХОДА НА 3 ЭТАЖЕ";
    if (exitKey) return L"УСТАНОВИТЕ ЗАРЯД НА РЕАКТОРЕ";
    if (bomb) return L"СПУСТИТЕСЬ НА -2 И УНИЧТОЖЬТЕ МАССУ";
    if (power) return L"ПОГОВОРИТЕ С ВЫЖИВШИМ НА 3 ЭТАЖЕ";
    if (basementKey) return L"СПУСТИТЕСЬ С 1 ЭТАЖА И ВКЛЮЧИТЕ ЩИТОК";
    if (grateKey) return L"НАЙДИТЕ КЛЮЧ ОТ ПОДВАЛА НА 3 ЭТАЖЕ";
    if (!pipe) return L"ПОДБЕРИТЕ ЖЕЛЕЗНУЮ ТРУБУ";
    if (level == F1) return L"НАЙДИТЕ УГЛОВУЮ ЛЕСТНИЦУ НА 2 ЭТАЖ";
    return L"НАЙДИТЕ КЛЮЧ ОТ РЕШЁТКИ";
}

const wchar_t* Game::prompt() const {
    switch (nearby()) {
    case Interaction::Up:
        if (level == F1 && !pipe) return L"ЛЕСТНИЦА  /  СНАЧАЛА ПОДБЕРИТЕ ТРУБУ";
        if (level == F2 && !grateKey) return L"РЕШЁТКА  /  НУЖЕН КЛЮЧ";
        return L"E  /  ПОДНЯТЬСЯ";
    case Interaction::Down:
        if (level == F1 && !basementKey) return L"ЛЕСТНИЦА В ПОДВАЛ  /  НУЖЕН КЛЮЧ";
        if (level == B1 && !bomb) return L"РЕАКТОРНЫЙ ЗАЛ ЗАПЕРТ";
        return L"E  /  СПУСТИТЬСЯ";
    case Interaction::Panel: return power ? L"" : L"E  ВКЛЮЧИТЬ СВЕТ";
    case Interaction::Survivor: return bomb ? L"" : L"E  ПОГОВОРИТЬ";
    case Interaction::Reactor:
        if (!exitKey) return L"РЕАКТОР  /  СНАЧАЛА УНИЧТОЖЬТЕ МАССУ";
        return armed ? L"" : L"E  /  УСТАНОВИТЬ ЗАРЯД";
    case Interaction::Exit: return armed ? L"E  /  ОТКРЫТЬ ВЫХОД" : L"ПОЖАРНЫЙ ВЫХОД ЗАПЕРТ";
    case Interaction::None: break;
    }
    for (Point machine : map().machines) {
        if (map().tile(machine) != Tile::Machine || length(middle(machine) - position) >= 4.3f) continue;
        for (Point step : directions) {
            if (visible(machine + step)) return L"СТАНОК  /  РАЗБЕЙТЕ ТРУБОЙ";
        }
    }
    const Point cell = cellAt(position);
    for (int y = cell.y - 3; y <= cell.y + 3; ++y) {
        for (int x = cell.x - 3; x <= cell.x + 3; ++x) {
            const Point p{x, y};
            if (!visible(p) || length(middle(p) - position) > 3.1f) continue;
            switch (map().items[Floor::index(p)]) {
            case Item::Pipe: return L"ЖЕЛЕЗНАЯ ТРУБА  /  ПОДОЙДИТЕ, ЧТОБЫ ПОДОБРАТЬ";
            case Item::Nailgun: return L"ГВОЗДЕМЁТ  /  ПОДОЙДИТЕ, ЧТОБЫ ПОДОБРАТЬ";
            case Item::Medkit: return hp == maxHealth ? L"АПТЕЧКА  /  ЗДОРОВЬЕ ПОЛНОЕ" : L"АПТЕЧКА";
            case Item::GrateKey:
            case Item::BasementKey: return L"КЛЮЧ  /  ПОДОЙДИТЕ, ЧТОБЫ ПОДОБРАТЬ";
            default: break;
            }
        }
    }
    return L"";
}

} // namespace foundry
