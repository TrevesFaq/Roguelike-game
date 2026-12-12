#include "checkpoints.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace foundry {
namespace {

using Json = nlohmann::json;
constexpr int formatVersion = 1;
constexpr std::uintmax_t maxFileSize = 1024 * 1024;
constexpr std::size_t cells = Floor::width * Floor::height;

const char* slotName(Checkpoint slot) {
    return slot == Checkpoint::BeforePower ? "before-power" : "before-boss";
}

void require(bool valid) {
    if (!valid) throw std::invalid_argument("Invalid checkpoint");
}

Json point(Point p) { return Json::array({p.x, p.y}); }
Json position(Vec p) { return Json::array({p.x, p.y}); }

Point readPoint(const Json& value) {
    require(value.is_array() && value.size() == 2);
    const Point p{value.at(0).get<int>(), value.at(1).get<int>()};
    require(p == nowhere || Floor::contains(p));
    return p;
}

Vec readPosition(const Json& value) {
    require(value.is_array() && value.size() == 2);
    const Vec p{value.at(0).get<float>(), value.at(1).get<float>()};
    require(std::isfinite(p.x) && std::isfinite(p.y) && p.x >= 0.f && p.y >= 0.f &&
            p.x < Floor::width && p.y < Floor::height);
    return p;
}

Json points(const std::vector<Point>& points) {
    Json list = Json::array();
    for (Point p : points) list.push_back(point(p));
    return list;
}

std::vector<Point> readPoints(const Json& list) {
    require(list.is_array() && list.size() <= cells);
    std::vector<Point> result;
    for (const auto& value : list) {
        const Point p = readPoint(value);
        require(Floor::contains(p));
        result.push_back(p);
    }
    return result;
}

// Each pair stores a value and how many neighboring cells contain it.
template <typename T>
Json packGrid(const std::array<T, cells>& grid) {
    Json runs = Json::array();
    for (std::size_t first = 0; first < grid.size();) {
        std::size_t end = first + 1;
        while (end < grid.size() && grid[end] == grid[first]) ++end;
        runs.push_back(Json::array({static_cast<int>(grid[first]), end - first}));
        first = end;
    }
    return runs;
}

template <typename T>
void readGrid(const Json& runs, std::array<T, cells>& grid, int maxValue) {
    require(runs.is_array() && runs.size() <= cells);
    std::size_t offset = 0;
    for (const auto& run : runs) {
        require(run.is_array() && run.size() == 2);
        const int value = run.at(0).get<int>();
        const int count = run.at(1).get<int>();
        require(value >= 0 && value <= maxValue && count > 0 &&
                static_cast<std::size_t>(count) <= cells - offset);
        std::fill_n(grid.begin() + offset, count, static_cast<T>(value));
        offset += count;
    }
    require(offset == cells);
}

Json saveFloor(const Floor& floor) {
    Json enemies = Json::array();
    for (const auto& enemy : floor.enemies) {
        enemies.push_back({
            {"position", position(enemy.position)}, {"kind", static_cast<int>(enemy.kind)}, {"hp", enemy.hp},
            {"alert", enemy.alert}, {"waypoint", point(enemy.waypoint)}, {"cooldown", enemy.cooldown},
            {"fuse", enemy.fuse},
        });
    }
    Json remains = Json::array();
    for (const auto& trace : floor.remains) {
        remains.push_back({{"position", position(trace.position)}, {"kind", static_cast<int>(trace.kind)}});
    }
    return {
        {"tiles", packGrid(floor.tiles)}, {"items", packGrid(floor.items)}, {"seen", packGrid(floor.seen)},
        {"enemies", std::move(enemies)}, {"remains", std::move(remains)},
        {"machines", points(floor.machines)}, {"gate", points(floor.gate)},
        {"service_passage", points(floor.servicePassage)}, {"reinforcement", point(floor.reinforcement)},
        {"entry", point(floor.entry)}, {"up", point(floor.up)}, {"down", point(floor.down)},
        {"panel", point(floor.panel)}, {"survivor", point(floor.survivor)}, {"reactor", point(floor.reactor)},
        {"exit", point(floor.exit)},
    };
}

Floor loadFloor(const Json& data) {
    Floor floor;
    readGrid(data.at("tiles"), floor.tiles, static_cast<int>(Tile::Exit));
    readGrid(data.at("items"), floor.items, static_cast<int>(Item::BasementKey));
    readGrid(data.at("seen"), floor.seen, 1);
    floor.machines = readPoints(data.at("machines"));
    // Machine code reads a one-cell margin around each center.
    for (Point p : floor.machines) {
        require(Floor::contains(p + Point{-1, -1}) && Floor::contains(p + Point{1, 1}));
    }
    floor.gate = readPoints(data.at("gate"));
    floor.servicePassage = readPoints(data.at("service_passage"));
    floor.reinforcement = readPoint(data.at("reinforcement"));
    floor.entry = readPoint(data.at("entry"));
    floor.up = readPoint(data.at("up"));
    floor.down = readPoint(data.at("down"));
    floor.panel = readPoint(data.at("panel"));
    floor.survivor = readPoint(data.at("survivor"));
    floor.reactor = readPoint(data.at("reactor"));
    floor.exit = readPoint(data.at("exit"));

    const auto& enemies = data.at("enemies");
    require(enemies.is_array() && enemies.size() <= 128);
    for (const auto& value : enemies) {
        const int kind = value.at("kind").get<int>();
        require(kind >= 0 && kind <= static_cast<int>(Mob::Boss));
        Enemy enemy{};
        enemy.position = readPosition(value.at("position"));
        enemy.kind = static_cast<Mob>(kind);
        enemy.hp = value.at("hp").get<int>();
        require(enemy.hp > 0 && enemy.hp <= enemyHealth(enemy.kind) && floor.walkable(cellAt(enemy.position)));
        enemy.alert = value.at("alert").get<bool>();
        enemy.waypoint = readPoint(value.at("waypoint"));
        enemy.cooldown = value.at("cooldown").get<float>();
        enemy.fuse = value.at("fuse").get<float>();
        require(std::isfinite(enemy.cooldown) && std::isfinite(enemy.fuse));
        floor.enemies.push_back(enemy);
    }
    if (data.contains("remains")) {
        const auto& remains = data.at("remains");
        require(remains.is_array() && remains.size() <= 128);
        for (const auto& trace : remains) {
            const int kind = trace.at("kind").get<int>();
            require(kind >= 0 && kind <= static_cast<int>(Mob::Boss));
            floor.remains.push_back({readPosition(trace.at("position")), static_cast<Mob>(kind)});
        }
    }
    return floor;
}

void validateFloorLinks(const std::vector<Floor>& floors) {
    for (int id = 0; id < FloorCount; ++id) {
        const Floor& floor = floors[id];
        require(id == F3 ? floor.up == nowhere : floor.tile(floor.up) == Tile::Up);
        require(id == B2 ? floor.down == nowhere : floor.tile(floor.down) == Tile::Down);
    }
    require(floors[B1].tile(floors[B1].panel) == Tile::Panel);
    require(floors[B2].tile(floors[B2].reactor) == Tile::Reactor);
    require(floors[F3].tile(floors[F3].exit) == Tile::Exit && floors[F3].walkable(floors[F3].survivor));
}

} // namespace

std::filesystem::path checkpointPath(const std::filesystem::path& directory, Checkpoint slot) {
    return directory / (std::string(slotName(slot)) + ".json");
}

bool writeTestCheckpoint(const Game& game, const std::filesystem::path& file, Checkpoint slot) {
    if (game.mods) return false; // The bundled fixtures contain only base campaign data.
    const bool beforePower = slot == Checkpoint::BeforePower;
    const bool correctStage = beforePower
        ? game.level == B1 && !game.power && game.nearby() == Game::Interaction::Panel
        : game.level == B2 && game.power && game.bomb && !game.exitKey;
    if (!correctStage || !game.nailgun || game.result != Outcome::Playing) return false;

    Json maps = Json::array();
    for (const Floor& floor : game.floors) maps.push_back(saveFloor(floor));
    const Json data{
        {"version", formatVersion}, {"checkpoint", slotName(slot)}, {"floor", static_cast<int>(game.level)},
        {"position", position(game.position)}, {"hp", Game::maxHealth}, {"gears", std::max(8, game.gears)},
        {"nails", std::max(beforePower ? 32 : 96, game.nails)}, {"grate_key", game.grateKey},
        {"basement_key", game.basementKey}, {"power", game.power}, {"bomb", game.bomb},
        {"maps", std::move(maps)},
    };
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << data.dump() << '\n';
    out.close();
    return static_cast<bool>(out);
}

std::optional<Game> loadCheckpoint(const std::filesystem::path& file, Checkpoint slot) {
    std::error_code error;
    const auto size = std::filesystem::file_size(file, error);
    if (error || size == 0 || size > maxFileSize) return std::nullopt;
    std::ifstream input(file, std::ios::binary);
    if (!input) return std::nullopt;

    try {
        const Json data = Json::parse(input);
        require(data.at("version").get<int>() == formatVersion && data.at("checkpoint").get<std::string>() == slotName(slot));
        const bool beforePower = slot == Checkpoint::BeforePower;
        const FloorId level = beforePower ? B1 : B2;
        require(data.at("floor").get<int>() == level);
        const auto& maps = data.at("maps");
        require(maps.is_array() && maps.size() == FloorCount);

        Game game;
        for (int id = 0; id < FloorCount; ++id) game.floors[id] = loadFloor(maps.at(id));
        validateFloorLinks(game.floors);
        game.level = level;
        game.position = readPosition(data.at("position"));
        require(game.map().walkable(cellAt(game.position)));
        game.hp = data.at("hp").get<int>();
        game.gears = data.at("gears").get<int>();
        game.nails = data.at("nails").get<int>();
        require(game.hp > 0 && game.hp <= Game::maxHealth && game.gears >= 0 && game.gears <= 10000 &&
                game.nails >= 0 && game.nails <= 10000);
        game.pipe = true;
        game.nailgun = true;
        game.selected = Weapon::Nailgun;
        game.grateKey = data.at("grate_key").get<bool>();
        game.basementKey = data.at("basement_key").get<bool>();
        game.power = data.at("power").get<bool>();
        game.bomb = data.at("bomb").get<bool>();
        require(game.grateKey && game.basementKey && game.power == !beforePower && game.bomb == !beforePower);
        if (beforePower) {
            require(game.nearby() == Game::Interaction::Panel);
        } else {
            const auto boss = std::find_if(game.map().enemies.begin(), game.map().enemies.end(), [](const Enemy& enemy) {
                return enemy.kind == Mob::Boss && !enemy.alert && enemy.hp == enemyHealth(Mob::Boss);
            });
            require(boss != game.map().enemies.end());
        }
        game.setNote(beforePower ? L"СОХРАНЕНИЕ У ЩИТКА ЗАГРУЖЕНО."
                                 : L"СОХРАНЕНИЕ ПЕРЕД БОССОМ ЗАГРУЖЕНО.");
        game.refreshMap();
        return game;
    } catch (const Json::exception&) {
        return std::nullopt;
    } catch (const std::invalid_argument&) {
        return std::nullopt;
    }
}

} // namespace foundry
