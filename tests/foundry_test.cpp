#include "game.h"
#include "checkpoints.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>

using namespace foundry;

namespace {

void check(bool passed, const char* message) {
    if (passed) return;
    std::cerr << message << '\n';
    std::exit(1);
}

Point findItem(const Floor& floor, Item item) {
    for (int y = 0; y < Floor::height; ++y) {
        for (int x = 0; x < Floor::width; ++x) {
            if (floor.items[Floor::index({x, y})] == item) return {x, y};
        }
    }
    return nowhere;
}

// Drive the same movement and aiming interface used by the window.
void tick(Game& game, Vec destination, float dt, bool defend = true) {
    PlayerInput input;
    input.movement = destination - game.player();
    Weapon weapon = Weapon::Pipe;
    const Enemy* target = nullptr;
    if (defend) {
        for (const Enemy& enemy : game.map().enemies) {
            const float gap = length(enemy.position - game.player());
            const float meleeRange = 2.75f + enemyRadius(enemy.kind);
            const bool canShoot = game.hasNailgun() && game.nailCount() > 0;
            const bool canThrow = !canShoot && game.gearCount() > 0;
            const float range = canShoot ? 16.f : (canThrow ? 9.f : meleeRange);
            if (gap > range || !game.map().clearLine(cellAt(game.player()), cellAt(enemy.position))) continue;
            if (target && gap >= length(target->position - game.player())) continue;
            target = &enemy;
            const bool useGears = canThrow && (gap > meleeRange || game.pipeReadiness() < .95f);
            weapon = canShoot ? Weapon::Nailgun : (useGears ? Weapon::Gear : Weapon::Pipe);
        }
    }
    if (target && game.hasPipe()) {
        game.select(weapon);
        input.aim = target->position;
        input.attacking = true;
        const Vec away = game.player() - target->position;
        if (weapon == Weapon::Pipe && game.pipeReadiness() < .95f &&
            length(away) < 1.65f + enemyRadius(target->kind)) input.movement = away;
    } else if (defend && game.hasPipe() && game.gearCount() < 8) {
        for (Point machine : game.map().machines) {
            if (game.map().tile(machine) != Tile::Machine || length(middle(machine) - game.player()) > 3.5f) continue;
            game.select(Weapon::Pipe);
            input.aim = middle(machine);
            input.attacking = true;
            break;
        }
    }
    game.update(dt, input);
}

void approach(Game& game, Point goal, bool defend = true) {
    check(Floor::contains(goal) && game.map().walkable(goal), "Invalid navigation goal");
    const auto distances = game.map().distancesFrom(goal, .92f);
    Point waypoint = cellAt(game.player());
    for (int frame = 0; frame < 3600; ++frame) {
        if (length(middle(waypoint) - game.player()) < .06f) {
            if (waypoint == goal) return;
            const int here = distances[Floor::index(waypoint)];
            check(here > 0, "Goal is unreachable");
            for (Point step : directions) {
                const Point next = waypoint + step;
                if (game.map().walkable(next) && distances[Floor::index(next)] == here - 1) {
                    waypoint = next;
                    break;
                }
            }
        }
        const float gap = length(middle(waypoint) - game.player());
        tick(game, middle(waypoint), std::min(.045f, gap / Game::playerSpeed), defend);
        if (game.outcome() != Outcome::Playing) {
            std::cerr << "Floor " << game.currentFloor() << " at " << game.player().x << ',' << game.player().y
                      << " toward " << goal.x << ',' << goal.y << '\n';
            check(false, "Run ended while navigating");
        }
    }
    check(false, "Player got stuck");
}

void use(Game& game, Point point, FloorId expected) {
    approach(game, point);
    game.interact();
    check(game.currentFloor() == expected, "Unexpected floor after interaction");
}

void heal(Game& game) {
    if (game.health() == Game::maxHealth) return;
    const auto distances = game.map().distancesFrom(cellAt(game.player()), .92f);
    int nearest = Floor::width * Floor::height;
    Point medkit = nowhere;
    for (int y = 0; y < Floor::height; ++y) {
        for (int x = 0; x < Floor::width; ++x) {
            const Point cell{x, y};
            const int index = Floor::index(cell);
            if (game.map().items[index] != Item::Medkit || distances[index] < 0 || distances[index] >= nearest) continue;
            nearest = distances[index];
            medkit = cell;
        }
    }
    if (medkit != nowhere) approach(game, medkit);
}

void checkLayouts() {
    std::set<unsigned> layouts;
    for (unsigned seed = 0; seed < 100; ++seed) {
        std::mt19937 random(seed);
        const Floor first = makeFloor(F1, random);
        const auto firstDistances = first.distancesFrom(first.entry);
        int corridorSpawns = 0;
        for (const Enemy& enemy : first.enemies) {
            const Point cell = cellAt(enemy.position);
            const bool betweenRooms = (cell.x - 18) % 30 == 15 || (cell.y - 16) % 25 == 12;
            if (betweenRooms) {
                check(firstDistances[Floor::index(cell)] > 0, "Corridor enemy is outside the accessible map");
                ++corridorSpawns;
            }
        }
        check(corridorSpawns >= 5, "Generated corridors have too few enemies");
        unsigned layout = 0;
        // The middle of each gap tells us if two adjacent sectors share a corridor.
        for (int row = 0; row < 4; ++row) {
            for (int col = 0; col < 4; ++col) {
                const Point center{18 + col * 30, 16 + row * 25};
                if (col < 3) layout = (layout << 1) | static_cast<unsigned>(first.walkable(center + Point{15, 0}));
                if (row < 3) layout = (layout << 1) | static_cast<unsigned>(first.walkable(center + Point{0, 12}));
            }
        }
        layouts.insert(layout);
        check(firstDistances[Floor::index(first.down)] > firstDistances[Floor::index(first.up)],
              "The corner stairs should be nearer than the basement stairs");
        check(firstDistances[Floor::index(first.up)] > 0, "The corner stairs must be reachable");
        const Floor third = makeFloor(F3, random);
        const auto dark = third.distancesFrom(third.down);
        check(dark[Floor::index(third.survivor)] < 0, "The survivor door can be bypassed");
        check(dark[Floor::index(findItem(third, Item::BasementKey))] > 0, "The basement key is unreachable");
        const auto monsterRoute = third.distancesFrom(third.down, 2.2f);
        check(monsterRoute[Floor::index(findItem(third, Item::BasementKey))] > 0,
              "Large enemy route is broken at a corridor turn");
        const Floor basement = makeFloor(B1, random);
        const auto underground = basement.distancesFrom(basement.up);
        check(underground[Floor::index(basement.panel)] > 0, "The breaker is unreachable");
        check(underground[Floor::index(findItem(basement, Item::Nailgun))] > 0, "The nailgun is unreachable");
    }
    check(layouts.size() >= 80, "Different seeds still produce the same corridor layout");
}

void checkRealTime() {
    Game game(42);
    const Vec from = game.player();
    Game diagonal = game;
    game.update(.25f, {{1, 0}});
    diagonal.update(.25f, {{1, 1}});
    check(length(game.player() - from) > 2.45f && length(game.player() - from) < 2.6f,
          "Player did not move smoothly at the expected speed");
    check(game.walking() && game.stride() > 2.45f, "Walking did not advance the sprite animation");
    check(length(game.player() - from) - length(diagonal.player() - from) < .01f &&
          length(diagonal.player() - from) - length(game.player() - from) < .01f,
          "Diagonal movement changed speed");
    game.update(1.5f, {{0, -1}});
    check(game.player().y >= 7.9f && game.player().y < 8.f, "Player walked through a wall");
    Game paused = game;
    paused.setPaused(true);
    paused.update(2.f, {{1, 0}});
    check(length(paused.player() - game.player()) < .0001f &&
          paused.animationTime() == game.animationTime() &&
          length(paused.map().enemies.front().position - game.map().enemies.front().position) < .0001f,
          "Game moved during pause");
}

void checkPipeCooldown() {
    Game game(42);
    approach(game, findItem(game.map(), Item::Pipe));
    const PlayerInput attack{{}, game.player() + Vec{1.f, 0.f}, true};
    game.update(.02f, attack);
    check(game.swing() > 0.f, "Pipe did not swing");
    game.update(.38f);
    game.select(Weapon::Gear);
    game.select(Weapon::Pipe);
    game.update(.05f, attack);
    check(game.swing() <= 0.f, "Pipe can swing during cooldown");
    game.update(.25f);
    game.update(.02f, attack);
    check(game.swing() > 0.f, "Pipe did not recover after cooldown");
}

void checkEnemyPursuit() {
    Game game(42);
    const Vec start = game.player();
    const auto& enemies = game.map().enemies;
    const auto guard = std::min_element(enemies.begin(), enemies.end(), [&](const Enemy& a, const Enemy& b) {
        return length(a.position - start) < length(b.position - start);
    });
    check(guard != enemies.end(), "No corridor enemy for the pursuit check");
    const Vec spawn = guard->position;
    const Vec toward = directionOf(spawn - start);

    game.update(.23f, {toward});
    check(!game.visible(cellAt(guard->position)) && guard->alert && length(guard->position - spawn) > .3f,
          "Enemy did not notice and pursue the player outside the flashlight");

    const Vec beforeRetreat = guard->position;
    game.update(.85f, {toward * -1.f});
    check(guard->alert && length(guard->position - beforeRetreat) > 2.f,
          "Enemy stopped following the retreating player");
    check(game.map().fits(guard->position, enemyRadius(guard->kind)), "Pursuer clipped through a wall");
}

void finishBoss(Game& game) {
    std::size_t secondPhasePeak = 0;
    bool sawShot = false;
    bool sawHit = false;
    for (int frame = 0; frame < 1200; ++frame) {
        const auto& enemies = game.map().enemies;
        const auto boss = std::find_if(enemies.begin(), enemies.end(),
                                       [](const Enemy& enemy) { return enemy.kind == Mob::Boss; });
        if (boss == enemies.end()) {
            check(secondPhasePeak >= 8, "The second phase never fielded a full wave");
            check(sawShot && sawHit && !game.fallenEnemies().empty(),
                  "Boss combat did not produce shooting, hit and death animations");
            return;
        }
        if (boss->hp <= enemyHealth(Mob::Boss) / 2) {
            secondPhasePeak = std::max(secondPhasePeak, enemies.size() - 1);
        }
        const Vec p = game.player();
        const Vec toBoss = boss->position - p;
        Vec movement{};
        if (game.blastTime() > 0.f && length(p - game.blastPosition()) < Game::explosionRadius + .85f) {
            movement = length(p - game.blastPosition()) < .1f ? directionOf(toBoss) * -1.f : p - game.blastPosition();
        } else if (length(toBoss) > 13.f) movement = toBoss;
        else if (length(toBoss) < 5.f) movement = toBoss * -1.f;
        tick(game, p + movement, .05f);
        sawShot = sawShot || game.firing() > 0.f;
        sawHit = sawHit || std::any_of(enemies.begin(), enemies.end(), [](const Enemy& enemy) {
            return enemy.flash > 0.f;
        });
        check(game.outcome() == Outcome::Playing, "Player died in boss fight");
    }
    check(false, "Boss could not be defeated");
}

void playCampaign(unsigned seed, const std::filesystem::path* checkpoints = nullptr) {
    Game game(seed);
    check(!game.visible(game.map().down), "Flashlight illuminates distant rooms");
    approach(game, findItem(game.map(), Item::Pipe));
    const Point machine = game.map().machines.front();
    approach(game, machine + Point{0, -3});
    game.select(Weapon::Pipe);
    game.update(.67f, {{}, middle(machine), true});
    check(game.gearCount() > 0 && game.map().tile(machine) == Tile::Floor, "Machine did not drop gears");
    heal(game);
    use(game, game.map().down, F1);
    use(game, game.map().up, F2);
    use(game, game.map().up, F2);
    heal(game);
    approach(game, findItem(game.map(), Item::GrateKey));
    heal(game);
    use(game, game.map().up, F3);
    heal(game);
    approach(game, findItem(game.map(), Item::BasementKey));
    heal(game);
    use(game, game.map().down, F2);
    use(game, game.map().down, F1);
    use(game, game.map().down, B1);
    use(game, game.map().down, B1);
    heal(game);
    approach(game, findItem(game.map(), Item::Nailgun));
    check(game.hasNailgun() && game.nailCount() > 0, "Nailgun pickup failed");
    heal(game);
    approach(game, game.map().panel);
    if (checkpoints) {
        const auto slot = Checkpoint::BeforePower;
        check(writeTestCheckpoint(game, checkpointPath(*checkpoints, slot), slot), "Could not write power checkpoint");
    }
    game.interact();
    check(game.visible(game.map().up), "Power did not light the floor");
    use(game, game.map().up, F1);
    use(game, game.map().up, F2);
    use(game, game.map().up, F3);
    use(game, game.map().survivor, F3);
    check(game.talking() && game.dialogueText().empty(), "Survivor dialogue did not start");
    const Vec talkPosition = game.player();
    game.update(.3f, {{1, 0}});
    check(!game.dialogueText().empty() && game.dialogueText().size() < 30 &&
          length(talkPosition - game.player()) < .001f, "Dialogue did not reveal gradually or froze incorrectly");
    const auto firstWords = game.dialogueText();
    game.interact();
    check(game.dialogueText().size() > firstWords.size(), "Dialogue could not reveal the rest of the line");
    for (int line = 0; line < 6 && game.talking(); ++line) {
        game.update(3.f);
        game.interact();
    }
    check(!game.talking(), "Dialogue did not finish");
    heal(game);
    use(game, game.map().down, F2);
    use(game, game.map().down, F1);
    use(game, game.map().down, B1);
    use(game, game.map().down, B2);
    check(game.map().enemies.front().hp == 600, "The reactor boss starts with the wrong health");
    if (checkpoints) {
        const auto slot = Checkpoint::BeforeBoss;
        check(writeTestCheckpoint(game, checkpointPath(*checkpoints, slot), slot), "Could not write boss checkpoint");
    }
    heal(game);
    approach(game, findItem(game.map(), Item::Nails));
    finishBoss(game);
    use(game, game.map().reactor, B2);
    check(game.alarmActive() && game.timeLeft() == Game::escapeTime, "Charge did not start the timer");
    Game late = game;
    late.setPaused(true);
    late.update(92.f);
    check(late.outcome() == Outcome::Playing && late.timeLeft() == Game::escapeTime, "Timer advanced during pause");
    late.setPaused(false);
    late.update(92.f);
    check(late.outcome() == Outcome::Explosion, "Timer expiry did not end the run");
    use(game, game.map().up, B1);
    use(game, game.map().up, F1);
    use(game, game.map().up, F2);
    use(game, game.map().up, F3);
    use(game, game.map().exit, F3);
    check(game.outcome() == Outcome::Escaped, "Fire exit did not complete the run");
}

void verifyCheckpoints(const std::filesystem::path& directory) {
    const auto powerSlot = Checkpoint::BeforePower;
    const auto bossSlot = Checkpoint::BeforeBoss;
    auto power = loadCheckpoint(checkpointPath(directory, powerSlot), powerSlot);
    check(power && power->currentFloor() == B1 && !power->lightsOn() && power->health() == Game::maxHealth,
          "Power checkpoint did not load at the panel with lights off");
    power->interact();
    check(power->lightsOn() && !power->alarmActive(), "The power panel cannot be used directly after loading");

    auto boss = loadCheckpoint(checkpointPath(directory, bossSlot), bossSlot);
    check(boss && boss->currentFloor() == B2 && boss->lightsOn() && boss->hasNailgun() &&
          boss->nailCount() >= 96 && boss->health() == Game::maxHealth,
          "Boss checkpoint did not load at full health with a nailgun");
    check(cellAt(boss->player()) == boss->map().up && !boss->alarmActive(), "Boss checkpoint did not start at the stairs");
    finishBoss(*boss);
    check(!loadCheckpoint(checkpointPath(directory, powerSlot), bossSlot), "Wrong checkpoint accepted for the boss slot");
    std::cout << "Both checkpoints loaded. Power restored and boss defeated after loading.\n";
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--write-checkpoints") {
        const std::filesystem::path directory = argv[2];
        std::filesystem::create_directories(directory);
        playCampaign(42, &directory);
        return 0;
    }
    if (argc == 3 && std::string(argv[1]) == "--verify-checkpoints") {
        verifyCheckpoints(argv[2]);
        return 0;
    }
    checkLayouts();
    checkRealTime();
    checkPipeCooldown();
    checkEnemyPursuit();
    for (unsigned seed : {1u, 42u, 77u}) {
        std::cout << "Playing campaign with seed " << seed << std::endl;
        playCampaign(seed);
    }
    std::cout << "Layout checks, real-time behavior, pause and three complete campaigns passed\n";
}
