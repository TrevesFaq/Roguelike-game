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
constexpr std::size_t remainsLimit = 96;
constexpr std::array<const wchar_t*, 6> survivorLines{{
    L"СТОЙ. Я СВОЙ. ОНИ МЕНЯ ПОКУСАЛИ. Я ЕЛЕ ДЫШУ.",
    L"СВЕТ ВКЛЮЧИЛ СТАНКИ. ИЗ НИХ ПОЛЕЗЛО ТО, ЧТО ОСТАЛОСЬ ОТ СМЕНЫ.",
    L"ВСЁ ЭТО ТЯНЕТСЯ К РЕАКТОРУ. ТАМ УЖЕ ЦЕЛАЯ ГОРА ПЛОТИ.",
    L"ДЕРЖИ КЛЮЧ И ЗАРЯД. СНАЧАЛА УБЕЙ МАССУ, ПОТОМ ЗАМИНИРУЙ РЕАКТОР.",
    L"СРАБОТАЕТ АВАРИЙНЫЙ ПРОХОД НА ПЕРВОМ. ДАЛЬШЕ БЕГИ К ПОЖАРНОМУ ВЫХОДУ НА ТРЕТЬЕМ.",
    L"У ТЕБЯ БУДЕТ ПОЛТОРЫ МИНУТЫ. ИДИ. Я ПРИКРОЮ ДВЕРЬ."
}};

const wchar_t* name(Mob kind) {
    switch (kind) {
    case Mob::Worker: return L"РАБОЧИЙ";
    case Mob::Screamer: return L"ОРУЩИЙ";
    case Mob::Crawler: return L"РЫГАТЕЛЬ";
    case Mob::Spitter: return L"КИСЛОТОПЛЮЙ";
    case Mob::Fused: return L"СРОСШИЕСЯ";
    case Mob::Giant: return L"ГОЛЕМ";
    case Mob::Exploder: return L"ВЗРЫВНОЙ";
    case Mob::Vomiter: return L"БЛЕВУН";
    case Mob::Boss: return L"МАССА РЕАКТОРА";
    }
    return L"МОНСТР";
}

float enemySpeed(Mob kind) {
    switch (kind) {
    case Mob::Giant: return 4.4f;
    case Mob::Crawler: return 5.1f;
    case Mob::Fused:
    case Mob::Screamer: return 6.6f;
    case Mob::Exploder: return 7.3f;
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

bool vomits(Mob mob) {
    return mob == Mob::Crawler || mob == Mob::Vomiter;
}

float VomitJet::front() const {
    return reach * std::clamp(age / expansionTime, 0.f, 1.f);
}

float enemyRadius(Mob mob) {
    switch (mob) {
    case Mob::Boss: return 2.2f;
    case Mob::Giant: return 1.63f;
    case Mob::Fused: return 1.25f;
    case Mob::Crawler: return .69f;
    case Mob::Exploder: return .65f;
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

void Game::addMods(std::shared_ptr<const ModContent> content) {
    if (mods || !content || (content->mobs.empty() && content->weapons.empty())) return;
    mods = std::move(content);
    for (int id = 0; id < FloorCount; ++id) {
        Floor& area = floors[id];
        const Point entrance = id == F1 ? area.entry : (id > F1 ? area.down : area.up);
        const Point start = id == level ? cellAt(position) : entrance;
        const auto distances = area.distancesFrom(start, playerRadius);
        const auto place = [&](float radius, int preferred, int minimum) {
            Point best = nowhere;
            int bestScore = Floor::width * Floor::height;
            for (int y = 0; y < Floor::height; ++y) {
                for (int x = 0; x < Floor::width; ++x) {
                    const Point cell{x, y};
                    const int at = Floor::index(cell);
                    if (distances[at] < minimum || area.tile(cell) != Tile::Floor ||
                        area.items[at] != Item::None || cell == area.survivor ||
                        !area.fits(middle(cell), radius)) continue;
                    const int score = std::abs(distances[at] - preferred);
                    if (score >= bestScore) continue;
                    const bool weaponHere = std::any_of(area.modWeapons.begin(), area.modWeapons.end(),
                        [cell](const WeaponPickup& pickup) { return pickup.cell == cell; });
                    const bool nearEnemy = std::any_of(area.enemies.begin(), area.enemies.end(),
                        [cell, radius](const Enemy& enemy) {
                            return length(middle(cell) - enemy.position) < 3.f + radius;
                        });
                    if (weaponHere || nearEnemy) continue;
                    best = cell;
                    bestScore = score;
                }
            }
            return best;
        };
        for (std::size_t i = 0; i < mods->weapons.size(); ++i) {
            if (mods->weapons[i].floor != id) continue;
            const Point cell = place(playerRadius, 4, 3);
            if (cell != nowhere) area.modWeapons.push_back({cell, static_cast<int>(i)});
        }
        for (std::size_t i = 0; i < mods->mobs.size(); ++i) {
            const auto& spec = mods->mobs[i];
            if (spec.floor != id) continue;
            for (int count = 0; count < spec.count; ++count) {
                const Point cell = place(enemyRadius(spec.behavior), 20 + count * 5, 15);
                if (cell == nowhere) break;
                auto enemy = makeEnemy(cell, spec.behavior);
                enemy.hp = spec.health;
                enemy.mod = static_cast<int>(i);
                area.enemies.push_back(enemy);
            }
        }
    }
    refreshMap();
}

const ModMob* Game::modMob(const Enemy& enemy) const {
    return mods && enemy.mod >= 0 ? &mods->mobs[enemy.mod] : nullptr;
}

const ModWeapon* Game::activeModWeapon() const {
    return selected == Weapon::Mod ? &modWeapon(ownedWeapons[modSlot]) : nullptr;
}

const ModWeapon* Game::swingModWeapon() const {
    return swingTime > 0.f && swingMod >= 0 ? &modWeapon(swingMod) : nullptr;
}

const ModWeapon* Game::fireModWeapon() const {
    return fireTime > 0.f && fireMod >= 0 ? &modWeapon(fireMod) : nullptr;
}

float Game::modWeaponReadiness() const {
    const auto* weapon = activeModWeapon();
    return weapon ? 1.f - std::clamp(modCooldown / weapon->cooldown, 0.f, 1.f) : 0.f;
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
    const Point cell = cellAt(position);
    auto& weapons = floor().modWeapons;
    const auto pickup = std::find_if(weapons.begin(), weapons.end(),
                                     [cell](const WeaponPickup& item) { return item.cell == cell; });
    if (pickup != weapons.end()) {
        ownedWeapons.push_back(pickup->mod);
        modSlot = ownedWeapons.size() - 1;
        selected = Weapon::Mod;
        const auto note = modWeapon(pickup->mod).name + L" ПОДОБРАНО / 4 СМЕНА МОД-ОРУЖИЯ";
        setNote(note.c_str());
        weapons.erase(pickup);
    }
    Item& item = floor().items[Floor::index(cell)];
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
    jets.clear();
    fallen.clear();
    effects.clear();
    hazards.clear();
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
            if (enemy.mod >= 0) continue;
            Mob next = Mob::Fused;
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
            const int previousMax = enemyHealth(enemy.kind);
            const int newMax = enemyHealth(next);
            enemy.hp = (enemy.hp * newMax + previousMax - 1) / previousMax;
            enemy.kind = next;
        }
    }
    for (int id = B1; id <= F3; ++id) {
        Floor& destination = floors[id];
        const Mob kind = id == F3 ? Mob::Exploder : (id == B1 ? Mob::Fused : Mob::Giant);
        const auto trySpawn = [&](Point spawn) {
            if (!destination.fits(middle(spawn), enemyRadius(kind)) ||
                (id == level && length(position - middle(spawn)) < 5.f)) return false;
            const bool occupied = std::any_of(destination.enemies.begin(), destination.enemies.end(),
                [spawn](const Enemy& enemy) { return length(enemy.position - middle(spawn)) < 3.f; });
            if (occupied) return false;
            destination.enemies.push_back(makeEnemy(spawn, kind));
            destination.remains.push_back({middle(spawn), kind});
            return true;
        };
        bool emerged = false;
        for (Point machine : destination.machines) {
            if (destination.tile(machine) != Tile::Machine) continue;
            for (Point step : directions) {
                if (trySpawn(machine + Point{step.x * 4, step.y * 4})) {
                    emerged = true;
                    break;
                }
            }
            if (emerged) break;
        }
        if (!emerged && destination.reinforcement != nowhere) {
            for (Point step : directions) {
                if (trySpawn(destination.reinforcement + step)) break;
            }
        }
    }
    setNote(L"СВЕТ ВКЛЮЧЁН. ИЗ СТАНКОВ ПОЛЕЗЛА ПЛОТЬ.");
    refreshMap();
}

void Game::select(Weapon weapon) {
    if (paused || talking() || result != Outcome::Playing) return;
    if (weapon == Weapon::Mod) {
        selectModWeapon();
        return;
    }
    if (weapon == Weapon::Nailgun && !nailgun) setNote(L"ГВОЗДЕМЁТ НАХОДИТСЯ В ПОДВАЛЕ.");
    else selected = weapon;
}

void Game::selectModWeapon() {
    if (ownedWeapons.empty()) {
        setNote(L"МОД-ОРУЖИЕ НЕ НАЙДЕНО.");
        return;
    }
    if (selected == Weapon::Mod) modSlot = (modSlot + 1) % ownedWeapons.size();
    selected = Weapon::Mod;
}

float Game::pipeReadiness() const {
    return 1.f - std::clamp(pipeCooldown / pipeRecovery, 0.f, 1.f);
}

void Game::strikeMelee(int damage, float reach, int mod) {
    swingMod = mod;
    swingTime = swingDuration;
    swingAim = aim;
    meleeReach = reach;
    const Point cell = cellAt(position);
    for (Enemy& enemy : floor().enemies) {
        const Vec offset = enemy.position - position;
        if (enemy.hp > 0 && length(offset) <= reach + enemyRadius(enemy.kind) &&
            dot(directionOf(offset), aim) > .3f && map().clearLine(cell, cellAt(enemy.position))) {
            hurtEnemy(enemy, damage);
        }
    }
}

void Game::strikeWithPipe() {
    strikeMelee(pipeDamage, pipeReach);
    const Point cell = cellAt(position);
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
    if (selected == Weapon::Mod) {
        attackWithModWeapon();
        return;
    }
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
    fireMod = -1;
    fireTime = fireDuration;
    fireAim = aim;
    firedShot = usingNails ? Shot::Nail : Shot::Gear;
    shots.push_back({position, aim * (usingNails ? 26.f : 17.f), firedShot, usingNails ? .68f : .75f});
}

void Game::attackWithModWeapon() {
    if (modCooldown > 0.f) return;
    const auto& spec = *activeModWeapon();
    modCooldown = spec.cooldown;
    if (spec.attack == AttackMode::Melee) {
        strikeMelee(spec.damage, spec.range, ownedWeapons[modSlot]);
        return;
    }
    if (spec.ammo != Ammo::None) {
        int& ammo = spec.ammo == Ammo::Gears ? gears : nails;
        if (ammo == 0) {
            setNote(L"БОЕПРИПАСЫ КОНЧИЛИСЬ. СМЕНИТЕ ОРУЖИЕ.");
            return;
        }
        --ammo;
    }
    constexpr float speed = 26.f;
    fireMod = ownedWeapons[modSlot];
    fireTime = fireDuration;
    fireAim = aim;
    firedShot = spec.ammo == Ammo::Gears ? Shot::Gear : Shot::Nail;
    const Vec muzzle = position + aim * .9f;
    const bool clear = map().walkable(cellAt(muzzle)) && map().clearLine(cellAt(position), cellAt(muzzle));
    const bool blockedByEnemy = std::any_of(map().enemies.begin(), map().enemies.end(), [&](const Enemy& enemy) {
        return enemy.hp > 0 && length(muzzle - enemy.position) < enemyRadius(enemy.kind) + .16f;
    });
    const float offset = clear && !blockedByEnemy ? .9f : 0.f;
    shots.push_back({position + aim * offset, aim * speed, firedShot, (spec.range - offset) / speed,
                     spec.damage, nullptr, &spec.projectileSprite, spec.chainRange});
}

void Game::hurtEnemy(Enemy& enemy, int damage) {
    const int armor = enemy.kind == Mob::Boss || enemy.kind == Mob::Giant ? 1 : 0;
    const int previousHealth = enemy.hp;
    enemy.hp -= std::max(1, damage - armor);
    enemy.alert = true;
    enemy.flash = enemyHurtDuration;
    effects.push_back({enemy.position, sparkDuration, false});
    if (enemy.hp <= 0) leaveRemains(enemy);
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
        hazards.clear();
        setNote(L"МАССА УНИЧТОЖЕНА. КЛЮЧ ОТ ПОЖАРНОГО ВЫХОДА У ВАС.");
    } else if (enemy.hp <= 0 && nailgun) {
        nails += 4;
    }
}

void Game::leaveRemains(const Enemy& enemy) {
    fallen.push_back({enemy, deathDuration});
    auto& remains = floor().remains;
    if (remains.size() >= remainsLimit) remains.erase(remains.begin());
    remains.push_back({enemy.position, enemy.kind});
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
    modCooldown -= dt;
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
    if (result == Outcome::Playing) updateVomit(dt);
    if (result == Outcome::Playing) updateBossHazards(dt, previousPosition);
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
                takeDamage(shot.damage > 0 ? shot.damage : 3, shot.cause ? shot.cause : L"КИСЛОТА");
                shot.lifetime = 0.f;
            }
        } else {
            for (Enemy& enemy : floor().enemies) {
                if (enemy.hp > 0 && length(shot.position - enemy.position) < enemyRadius(enemy.kind) + .16f) {
                    hurtEnemy(enemy, shot.damage > 0 ? shot.damage : (shot.type == Shot::Nail ? 14 : 9));
                    if (shot.chainRange > 0.f) chainSpark(enemy, std::max(1, shot.damage / 2), shot.chainRange);
                    shot.lifetime = 0.f;
                    break;
                }
            }
        }
    }
    shots.erase(std::remove_if(shots.begin(), shots.end(),
                               [](const Projectile& shot) { return shot.lifetime <= 0.f; }), shots.end());
}

void Game::chainSpark(const Enemy& source, int damage, float range) {
    Enemy* nearest = nullptr;
    for (Enemy& enemy : floor().enemies) {
        if (&enemy == &source || enemy.hp <= 0) continue;
        const float gap = length(enemy.position - source.position);
        if (gap >= range || !map().clearLine(cellAt(source.position), cellAt(enemy.position))) continue;
        range = gap;
        nearest = &enemy;
    }
    if (!nearest) return;
    effects.push_back({source.position, sparkDuration, false, nearest->position});
    hurtEnemy(*nearest, damage);
}

void Game::startVomit(Enemy& enemy, Vec toward, float maxReach) {
    const Vec direction = directionOf(toward);
    const float nose = enemyRadius(enemy.kind) * .55f;
    Vec origin = enemy.position + direction * nose;
    if (!map().walkable(cellAt(origin))) origin = enemy.position;
    float reach = 0.f;
    // Clip the stream at the first wall, door or machine.
    while (reach + .15f <= maxReach && map().walkable(cellAt(origin + direction * (reach + .15f)))) {
        reach += .15f;
    }
    if (reach > 0.f) {
        jets.push_back({origin, direction, reach});
        if (const auto* mod = modMob(enemy)) {
            jets.back().damage = mod->damage;
            jets.back().cause = mod->name.c_str();
        }
    }
    enemy.cooldown = enemy.kind == Mob::Crawler ? 2.8f : 1.7f;
    enemy.strike = VomitJet::duration;
    enemy.faceLeft = toward.x < 0.f;
}

void Game::updateVomit(float dt) {
    for (VomitJet& jet : jets) {
        jet.age += dt;
        if (jet.hit || jet.age >= VomitJet::duration) continue;
        const Vec toPlayer = position - jet.origin;
        const float forward = dot(toPlayer, jet.direction);
        const Vec sideways{-jet.direction.y, jet.direction.x};
        const float width = .20f + std::max(0.f, forward) * .11f;
        if (forward < 0.f || forward > jet.front() + playerRadius * .45f ||
            std::abs(dot(toPlayer, sideways)) > width + playerRadius * .45f ||
            !map().clearLine(cellAt(jet.origin), cellAt(position))) continue;
        jet.hit = true;
        takeDamage(jet.damage, jet.cause);
    }
    jets.erase(std::remove_if(jets.begin(), jets.end(),
                              [](const VomitJet& jet) { return jet.age >= VomitJet::duration; }), jets.end());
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

    bossAttackCooldown -= dt;
    if (bossAttackCooldown <= 0.f && gap < 18.f) {
        const bool slime = nextBossAttack == HazardKind::SlimeWave;
        hazards.push_back({slime ? boss.position : position, nextBossAttack});
        nextBossAttack = slime ? HazardKind::Fumes : HazardKind::SlimeWave;
        bossAttackCooldown = secondPhase ? 3.1f : 4.7f;
        boss.strike = enemyAttackDuration;
        boss.faceLeft = position.x < boss.position.x;
        setNote(slime ? L"ВОЛНА СЛИЗИ! ОТОЙДИТЕ ОТ МАССЫ."
                      : L"ГАЗ ПОД НОГАМИ! ВЫЙДИТЕ ИЗ ОБЛАКА.");
    }
}

float Game::slimeRadius(float age) {
    return 1.8f + 8.4f * std::clamp(age - slimeWarning, 0.f, slimeDuration);
}

void Game::updateBossHazards(float dt, Vec previousPosition) {
    for (BossHazard& hazard : hazards) {
        const float previousAge = hazard.age;
        hazard.age += dt;
        if (hazard.kind == HazardKind::Fumes) {
            if (hazard.age >= fumesWarning && hazard.age < fumesWarning + fumesDuration &&
                length(position - hazard.center) <= fumesRadius) takeDamage(4, L"ЯДОВИТЫЕ ИСПАРЕНИЯ");
            continue;
        }
        if (hazard.hit || hazard.age < slimeWarning || previousAge >= slimeWarning + slimeDuration) continue;
        const float before = length(previousPosition - hazard.center) - slimeRadius(previousAge);
        const float after = length(position - hazard.center) - slimeRadius(hazard.age);
        const float contact = slimeWidth + playerRadius * .65f;
        if (std::min(before, after) <= contact && std::max(before, after) >= -contact) {
            hazard.hit = true;
            takeDamage(8, L"ВОЛНА СЛИЗИ");
        }
    }
    hazards.erase(std::remove_if(hazards.begin(), hazards.end(), [](const BossHazard& hazard) {
        const float lifetime = hazard.kind == HazardKind::SlimeWave ? slimeWarning + slimeDuration
                                                                    : fumesWarning + fumesDuration;
        return hazard.age >= lifetime;
    }), hazards.end());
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
        Mob::Fused, Mob::Exploder, Mob::Vomiter, Mob::Fused,
        Mob::Exploder, Mob::Giant, Mob::Vomiter, Mob::Fused,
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
        const auto* mod = modMob(enemy);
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
        } else if (enemy.kind == Mob::Exploder && (enemy.fuse >= 0.f || (gap < 2.25f && line))) {
            if (enemy.fuse < 0.f) {
                enemy.fuse = exploderFuse;
                enemy.faceLeft = offset.x < 0.f;
            }
            enemy.fuse -= dt;
            if (enemy.fuse <= 0.f) {
                if (gap < exploderRadius && line) takeDamage(mod ? mod->damage : 6, mod ? mod->name.c_str() : L"ВЗРЫВ");
                effects.push_back({enemy.position, burstDuration, true});
                leaveRemains(enemy);
                enemy.hp = 0;
            }
        } else if (vomits(enemy.kind) && enemy.strike > 0.f) {
            continue;
        } else if (vomits(enemy.kind) && line && enemy.cooldown <= 0.f &&
                   gap < (enemy.kind == Mob::Crawler ? 4.9f : 6.4f)) {
            startVomit(enemy, offset, enemy.kind == Mob::Crawler ? 5.2f : 6.75f);
        } else if (enemy.kind == Mob::Spitter && line && gap < 8.f) {
            if (enemy.cooldown <= 0.f) {
                const Vec direct = directionOf(offset);
                const Vec side{-direct.y, direct.x};
                const int burst = mod ? mod->burst : 1;
                for (int i = 0; i < burst; ++i) {
                    const float spread = (i - (burst - 1) * .5f) * .24f;
                    const Vec velocity = directionOf(direct + side * spread) * 10.f;
                    shots.push_back({enemy.position, velocity, Shot::Acid, 1.15f, mod ? mod->damage : 3,
                                     mod ? mod->name.c_str() : L"КИСЛОТА", mod ? &mod->projectileSprite : nullptr});
                }
                enemy.cooldown = 1.7f;
                enemy.strike = enemyAttackDuration;
                enemy.faceLeft = offset.x < 0.f;
            }
        } else if (gap < playerRadius + enemyRadius(enemy.kind) + .16f && line) {
            const int damage = mod ? mod->damage : (enemy.kind == Mob::Giant ? 5 : 2);
            if (takeDamage(damage, mod ? mod->name.c_str() : name(enemy.kind))) {
                enemy.strike = enemyAttackDuration;
                enemy.faceLeft = offset.x < 0.f;
            }
        } else {
            moveEnemy(enemy, mod ? mod->speed : enemySpeed(enemy.kind), dt);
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
    if (bomb) {
        return level == B2 ? L"УНИЧТОЖЬТЕ МАССУ У РЕАКТОРА" : L"СПУСТИТЕСЬ НА -2 И УНИЧТОЖЬТЕ МАССУ";
    }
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
