#include "map.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <queue>

namespace foundry {

int distance(Point a, Point b) {
    return std::abs(a.x - b.x) + std::abs(a.y - b.y);
}

float length(Vec v) { return std::sqrt(dot(v, v)); }

Vec directionOf(Vec v) {
    const float size = length(v);
    return size > .0001f ? v * (1.f / size) : Vec{};
}

Point cellAt(Vec v) {
    return {static_cast<int>(std::floor(v.x)), static_cast<int>(std::floor(v.y))};
}

bool Floor::contains(Point p) {
    return p.x >= 0 && p.y >= 0 && p.x < width && p.y < height;
}

Tile Floor::tile(Point p) const {
    return contains(p) ? tiles[index(p)] : Tile::Wall;
}

bool Floor::walkable(Point p) const {
    const Tile type = tile(p);
    return type != Tile::Wall && type != Tile::Gate && type != Tile::Machine;
}

bool Floor::fits(Vec p, float radius) const {
    const Point first = cellAt(p - Vec{radius, radius});
    const Point last = cellAt(p + Vec{radius, radius});
    for (int y = first.y; y <= last.y; ++y) {
        for (int x = first.x; x <= last.x; ++x) {
            if (!walkable({x, y})) return false;
        }
    }
    return true;
}

Vec Floor::slide(Vec p, Vec movement, float radius) const {
    if (fits(p + Vec{movement.x, 0.f}, radius)) p.x += movement.x;
    if (fits(p + Vec{0.f, movement.y}, radius)) p.y += movement.y;
    return p;
}

bool Floor::clearLine(Point from, Point to) const {
    // Bresenham's line: the target itself can be a visible wall.
    const int dx = std::abs(to.x - from.x);
    const int dy = -std::abs(to.y - from.y);
    const int sx = from.x < to.x ? 1 : -1;
    const int sy = from.y < to.y ? 1 : -1;
    int error = dx + dy;
    while (from != to) {
        const Point previous = from;
        const int doubled = 2 * error;
        if (doubled >= dy) {
            error += dy;
            from.x += sx;
        }
        if (doubled <= dx) {
            error += dx;
            from.y += sy;
        }
        if (from.x != previous.x && from.y != previous.y &&
            !walkable({from.x, previous.y}) && !walkable({previous.x, from.y})) {
            return false;
        }
        if (from != to && !walkable(from)) return false;
    }
    return true;
}

Floor::Distances Floor::distancesFrom(Point start, float clearance) const {
    Distances result;
    result.fill(-1);
    if (!walkable(start)) return result;
    std::queue<Point> queue;
    queue.push(start);
    result[index(start)] = 0;
    while (!queue.empty()) {
        const Point p = queue.front();
        queue.pop();
        for (Point step : directions) {
            const Point next = p + step;
            if (!walkable(next) || result[index(next)] >= 0 ||
                (clearance > 0.f && !fits(middle(next), clearance))) continue;
            result[index(next)] = result[index(p)] + 1;
            queue.push(next);
        }
    }
    return result;
}

int enemyHealth(Mob kind) {
    switch (kind) {
    case Mob::Exploder: return 12;
    case Mob::Crawler: return 15;
    case Mob::Screamer: return 18;
    case Mob::Vomiter: return 22;
    case Mob::Fused: return 30;
    case Mob::Giant: return 48;
    case Mob::Boss: return 600;
    default: return 14;
    }
}

Enemy makeEnemy(Point position, Mob kind) {
    return {middle(position), kind, enemyHealth(kind)};
}

namespace {

constexpr int sectors = 16;
constexpr int firstStart = 1;
constexpr int firstBasement = 5;

Point center(int sector) {
    return {18 + (sector % 4) * 30, 16 + (sector / 4) * 25};
}

std::vector<int> neighbors(int sector) {
    std::vector<int> result;
    const Point at{sector % 4, sector / 4};
    for (Point step : directions) {
        const Point p = at + step;
        if (p.x >= 0 && p.y >= 0 && p.x < 4 && p.y < 4) result.push_back(p.y * 4 + p.x);
    }
    return result;
}

// The tree is regenerated for every floor and seed. Mandatory doors work
// because a tree has exactly one route between any two rooms.
struct RoomTree {
    std::array<std::vector<int>, sectors> links;

    void link(int a, int b) {
        links[a].push_back(b);
        links[b].push_back(a);
    }

    RoomTree(int root, std::mt19937& random, int reserved = -1, int forcedNeighbor = -1) {
        std::array<bool, sectors> visited{};
        visited[root] = true;
        std::vector<int> frontier{root};
        if (reserved >= 0) visited[reserved] = true;
        if (forcedNeighbor >= 0) {
            visited[forcedNeighbor] = true;
            link(root, forcedNeighbor);
            frontier.push_back(forcedNeighbor);
        }
        while (!frontier.empty()) {
            const auto slot = std::uniform_int_distribution<std::size_t>(0, frontier.size() - 1)(random);
            const int parent = frontier[slot];
            auto choices = neighbors(parent);
            choices.erase(std::remove_if(choices.begin(), choices.end(), [&](int s) { return visited[s]; }),
                          choices.end());
            if (choices.empty()) {
                frontier.erase(frontier.begin() + slot);
                continue;
            }
            const int next = choices[std::uniform_int_distribution<std::size_t>(0, choices.size() - 1)(random)];
            visited[next] = true;
            link(parent, next);
            frontier.push_back(next);
        }
    }

    std::array<int, sectors> distances(int from, bool byCells = false) const {
        std::array<int, sectors> depth;
        depth.fill(-1);
        std::queue<int> queue;
        depth[from] = 0;
        queue.push(from);
        while (!queue.empty()) {
            const int parent = queue.front();
            queue.pop();
            for (int child : links[parent]) {
                if (depth[child] >= 0) continue;
                depth[child] = depth[parent] + (byCells ? distance(center(parent), center(child)) : 1);
                queue.push(child);
            }
        }
        return depth;
    }
};

struct Layout {
    Floor floor;
    std::mt19937& random;

    int roll(int min, int max) {
        return std::uniform_int_distribution<int>(min, max)(random);
    }

    void tile(Point p, Tile type) { floor.tiles[Floor::index(p)] = type; }
    void item(Point p, Item type) { floor.items[Floor::index(p)] = type; }

    void rectangle(Point a, Point b, Tile type = Tile::Floor) {
        for (int y = a.y; y <= b.y; ++y) {
            for (int x = a.x; x <= b.x; ++x) tile({x, y}, type);
        }
    }

    void room(int sector, bool fixed = false) {
        const Point p = center(sector);
        const int halfX = fixed ? 10 : roll(8, 12);
        const int halfY = fixed ? 9 : roll(8, 10);
        rectangle({p.x - halfX, p.y - halfY}, {p.x + halfX, p.y + halfY});
    }

    void hall(Point a, Point b, Tile type, bool gated = false, int halfWidth = 2) {
        const bool horizontal = a.y == b.y;
        const int first = horizontal ? std::min(a.x, b.x) : std::min(a.y, b.y);
        const int last = horizontal ? std::max(a.x, b.x) : std::max(a.y, b.y);
        for (int along = first; along <= last; ++along) {
            for (int cross = -halfWidth; cross <= halfWidth; ++cross) {
                const Point p = horizontal ? Point{along, a.y + cross} : Point{a.x + cross, along};
                if (gated && along == (first + last) / 2) {
                    floor.gate.push_back(p);
                    tile(p, Tile::Gate);
                } else if (floor.tile(p) == Tile::Wall) {
                    tile(p, type);
                }
            }
        }
    }

    void corridors(const RoomTree& tree, Tile type, int lockedRoom = -1) {
        for (int a = 0; a < sectors; ++a) {
            for (int b : tree.links[a]) {
                if (a < b) hall(center(a), center(b), type, a == lockedRoom || b == lockedRoom);
            }
            if (tree.links[a].empty()) continue;
            // A bare corridor junction needs the full width of both halls.
            // Otherwise a large creature cannot fit around the inside corner.
            const Point joint = center(a);
            for (int y = -2; y <= 2; ++y) {
                for (int x = -2; x <= 2; ++x) {
                    const Point p = joint + Point{x, y};
                    if (floor.tile(p) == Tile::Wall) tile(p, type);
                }
            }
        }
    }

    void machine(int sector) {
        const Point p = center(sector) + Point{5, 5};
        rectangle(p + Point{-1, -1}, p + Point{1, 1}, Tile::Machine);
        floor.machines.push_back(p);
    }

    void enemies(int sector, const std::array<Mob, 4>& kinds, int count) {
        std::array<Point, 4> corners{{{-5, -5}, {5, -5}, {-5, 5}, {4, 1}}};
        std::shuffle(corners.begin(), corners.end(), random);
        for (int i = 0; i < count; ++i) {
            const Point p = center(sector) + corners[i];
            if (floor.fits(middle(p), 1.1f)) {
                floor.enemies.push_back(makeEnemy(p, kinds[roll(0, 3)]));
            }
        }
    }

    void corridorEnemies(const RoomTree& tree, int count, int arrival, int otherSafeSector = -1,
                         bool guardArrival = false) {
        std::vector<Point> spots;
        std::vector<Point> arrivalSpots;
        for (int a = 0; a < sectors; ++a) {
            for (int b : tree.links[a]) {
                if (a >= b || a == otherSafeSector || b == otherSafeSector) continue;
                const Point from = center(a);
                const Point to = center(b);
                const Point middleOfHall{(from.x + to.x) / 2, (from.y + to.y) / 2};
                if (!floor.fits(middle(middleOfHall), 1.64f)) continue;
                if (a == arrival || b == arrival) {
                    if (guardArrival) arrivalSpots.push_back(middleOfHall);
                } else {
                    spots.push_back(middleOfHall);
                }
            }
        }
        if (!arrivalSpots.empty() && count > 0) {
            const Point guard = arrivalSpots[roll(0, static_cast<int>(arrivalSpots.size()) - 1)];
            floor.enemies.push_back(makeEnemy(guard, Mob::Crawler));
            --count;
        }
        std::shuffle(spots.begin(), spots.end(), random);
        count = std::min(count, static_cast<int>(spots.size()));
        for (int i = 0; i < count; ++i) {
            const Mob kind = roll(0, 1) == 0 ? Mob::Crawler : Mob::Worker;
            floor.enemies.push_back(makeEnemy(spots[i], kind));
        }
    }

    void evacuationPassage() {
        const Point a = floor.down;
        const Point b = floor.up;
        for (int x = std::min(a.x, b.x); x <= std::max(a.x, b.x); ++x) {
            for (int offset = -2; offset <= 2; ++offset) floor.servicePassage.push_back({x, a.y + offset});
        }
        for (int y = std::min(a.y, b.y); y <= std::max(a.y, b.y); ++y) {
            for (int offset = -2; offset <= 2; ++offset) floor.servicePassage.push_back({b.x + offset, y});
        }
        for (int y = -2; y <= 2; ++y) {
            for (int x = -2; x <= 2; ++x) floor.servicePassage.push_back({b.x + x, a.y + y});
        }
    }
};

std::vector<int> farthestFirst(const RoomTree& tree, int start) {
    const auto distances = tree.distances(start);
    std::vector<int> order;
    for (int s = 0; s < sectors; ++s) {
        if (distances[s] > 0) order.push_back(s);
    }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return distances[a] > distances[b]; });
    return order;
}

void firstFloor(Layout& map) {
    RoomTree tree(firstStart, map.random, firstBasement, 0);
    const auto depth = tree.distances(firstStart, true);
    auto adjacent = neighbors(firstBasement);
    const auto basementPath = [&](int through) {
        return depth[through] + distance(center(through), center(firstBasement));
    };
    const auto far = std::max_element(adjacent.begin(), adjacent.end(), [&](int a, int b) {
        return basementPath(a) < basementPath(b);
    });
    tree.link(firstBasement, *far);
    const int basementDistance = basementPath(*far);
    std::vector<int> corners;
    for (int s : {0, 3, 12, 15}) {
        if (depth[s] < basementDistance) corners.push_back(s);
    }
    const int upstairs = corners[map.roll(0, static_cast<int>(corners.size()) - 1)];
    for (int s = 0; s < sectors; ++s) {
        if (s == firstStart || s == firstBasement || s == upstairs || tree.links[s].size() > 1 || map.roll(0, 1)) {
            map.room(s, s == firstStart);
        }
    }
    map.corridors(tree, Tile::Floor);
    Floor& floor = map.floor;
    floor.entry = center(firstStart);
    floor.up = center(upstairs);
    floor.down = center(firstBasement);
    floor.reinforcement = center(firstBasement) + Point{-5, 4};
    map.item(floor.entry + Point{3, 0}, Item::Pipe);
    map.item(center(firstBasement) + Point{0, 4}, Item::Medkit);
    const auto order = farthestFirst(tree, firstStart);
    int populated = 0;
    for (int s : order) {
        if (s == firstBasement || s == upstairs || tree.links[s].size() < 2) continue;
        map.machine(s);
        map.enemies(s, {Mob::Worker, Mob::Crawler, Mob::Crawler, Mob::Worker}, populated % 2 == 0 ? 3 : 2);
        if (++populated >= 7) break;
    }
    map.corridorEnemies(tree, 6, firstStart, -1, true);
    map.evacuationPassage();
}

void upperFloor(Layout& map, FloorId id) {
    constexpr int start = 12;
    const int exit = map.roll(0, 1) ? 8 : 13;
    RoomTree tree(start, map.random, -1, id == F3 ? exit : -1);
    auto ordered = farthestFirst(tree, start);
    int survivor = -1;
    if (id == F3) {
        for (int s : ordered) {
            if (s != exit && tree.links[s].size() == 1) {
                survivor = s;
                break;
            }
        }
        ordered.erase(std::remove(ordered.begin(), ordered.end(), survivor), ordered.end());
        ordered.erase(std::remove(ordered.begin(), ordered.end(), exit), ordered.end());
    }
    const int key = ordered.front();
    map.room(start, true);
    if (id == F3) {
        map.room(exit);
        map.room(survivor);
    }
    // Corridors run through the sectors that were not chosen as rooms.
    ordered.resize(id == F2 ? 6 : 5);
    for (int s : ordered) map.room(s);
    map.corridors(tree, Tile::Bridge, survivor);
    Floor& floor = map.floor;
    floor.down = center(start);
    if (id == F2) floor.up = center(start) + Point{6, 0};
    else {
        floor.exit = center(exit);
        floor.survivor = center(survivor);
        map.tile(floor.exit, Tile::Exit);
    }
    floor.reinforcement = center(key) + Point{-5, 3};
    map.item(center(key), id == F2 ? Item::GrateKey : Item::BasementKey);
    map.item(center(start) + Point{-4, 0}, Item::Medkit);
    if (id == F2) {
        map.item(center(start) + Point{2, 0}, Item::Gear);
        map.item(center(start) + Point{4, 0}, Item::Gear);
        const auto fromStairs = tree.distances(start);
        const auto toKey = tree.distances(key);
        const int half = fromStairs[key] / 2;
        // Put the second medkit on the route through the contested wing.
        for (int s = 0; s < sectors; ++s) {
            if (fromStairs[s] == half && fromStairs[s] + toKey[s] == fromStairs[key]) {
                map.item(center(s), Item::Medkit);
                break;
            }
        }
    } else {
        map.item(center(ordered[2]) + Point{0, 4}, Item::Medkit);
    }
    for (std::size_t i = 0; i < ordered.size(); ++i) {
        const int s = ordered[i];
        if (i % 2 == 0) map.machine(s);
        map.enemies(s, {Mob::Spitter, Mob::Worker, Mob::Crawler, Mob::Screamer}, i % 2 == 0 ? 3 : 2);
    }
    map.corridorEnemies(tree, 5, start, id == F3 ? exit : -1);
}

void basement(Layout& map) {
    constexpr int start = 5;
    constexpr int stairs = 6;
    RoomTree tree(start, map.random, -1, stairs);
    const auto order = farthestFirst(tree, start);
    const int panel = order.front();
    const int gun = order[order.size() / 2];
    map.room(start, true);
    map.room(stairs, true);
    for (int s : order) {
        if (s != stairs && (s == gun || s == panel || map.roll(0, 3) != 0)) map.room(s);
    }
    map.corridors(tree, Tile::Floor);
    Floor& floor = map.floor;
    floor.up = center(start);
    floor.down = center(stairs);
    floor.panel = center(panel);
    map.tile(floor.panel, Tile::Panel);
    map.item(center(gun), Item::Nailgun);
    map.item(center(start) + Point{-4, 0}, Item::Medkit);
    map.item(center(gun) + Point{0, -4}, Item::Medkit);
    if (map.roll(0, 1)) {
        // Two wider connected sections form either a long gallery or an L.
        for (int sector : order) {
            if (sector == stairs || tree.links[sector].size() != 2) continue;
            for (int end : tree.links[sector]) map.hall(center(sector), center(end), Tile::Floor, false, 5);
            break;
        }
    }
    for (int s : order) {
        if (s == stairs || floor.tile(center(s) + Point{5, 5}) != Tile::Floor) continue;
        if (map.roll(0, 1)) map.machine(s);
        if (map.roll(0, 3) != 0) map.enemies(s, {Mob::Worker, Mob::Screamer, Mob::Crawler, Mob::Spitter}, 2);
    }
    map.corridorEnemies(tree, 6, start, stairs);
}

void arena(Layout& map) {
    map.rectangle({30, 25}, {101, 84});
    Floor& floor = map.floor;
    floor.up = {88, 34};
    floor.reactor = {66, 54};
    map.tile(floor.reactor, Tile::Reactor);
    map.item({84, 36}, Item::Medkit);
    map.item({77, 42}, Item::Nails);
    map.item({84, 57}, Item::Nails);
    map.item({56, 61}, Item::Nails);
    floor.enemies.push_back(makeEnemy({66, 49}, Mob::Boss));
}

} // namespace

Floor makeFloor(FloorId id, std::mt19937& random) {
    Layout map{{}, random};
    switch (id) {
    case F1: firstFloor(map); break;
    case F2:
    case F3: upperFloor(map, id); break;
    case B1: basement(map); break;
    case B2: arena(map); break;
    default: break;
    }
    if (map.floor.up != nowhere) map.tile(map.floor.up, Tile::Up);
    if (map.floor.down != nowhere) map.tile(map.floor.down, Tile::Down);
    return map.floor;
}

} // namespace foundry
