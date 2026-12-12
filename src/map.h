#pragma once

#include <array>
#include <random>
#include <vector>

namespace foundry {

struct Point {
    int x;
    int y;
};

inline bool operator==(Point a, Point b) { return a.x == b.x && a.y == b.y; }
inline bool operator!=(Point a, Point b) { return !(a == b); }
inline Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
inline constexpr Point nowhere{-1, -1};
inline constexpr std::array<Point, 4> directions{{{0, -1}, {-1, 0}, {0, 1}, {1, 0}}};
int distance(Point a, Point b);

struct Vec {
    float x = 0.f;
    float y = 0.f;
};

inline Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y}; }
inline Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y}; }
inline Vec operator*(Vec v, float scale) { return {v.x * scale, v.y * scale}; }
inline float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
inline Vec middle(Point p) { return {p.x + .5f, p.y + .5f}; }
float length(Vec v);
Vec directionOf(Vec v);
Point cellAt(Vec v);

enum class Tile : unsigned char { Wall, Floor, Bridge, Up, Down, Gate, Machine, Panel, Reactor, Exit };
enum class Item : unsigned char { None, Pipe, Gear, Nailgun, Nails, Medkit, GrateKey, BasementKey };
enum class Mob { Worker, Screamer, Crawler, Spitter, Fused, Giant, Exploder, Vomiter, Boss };

struct Enemy {
    Vec position;
    Mob kind;
    int hp;
    bool alert = false;
    Point waypoint = nowhere;
    float cooldown = .45f;
    float fuse = -1.f;
    float flash = 0.f;
    float strike = 0.f;
    float stride = 0.f;
    bool moving = false;
    bool faceLeft = false;
    int mod = -1;
};

struct WeaponPickup {
    Point cell;
    int mod;
};

struct Remains {
    Vec position;
    Mob kind;
};

enum FloorId { B2, B1, F1, F2, F3, FloorCount };

struct Floor {
    static constexpr int width = 128;
    static constexpr int height = 108;
    using Flags = std::array<bool, width * height>;
    using Distances = std::array<int, width * height>;

    std::array<Tile, width * height> tiles{};
    std::array<Item, width * height> items{};
    Flags seen{};
    std::vector<Enemy> enemies;
    std::vector<Remains> remains;
    std::vector<WeaponPickup> modWeapons;
    std::vector<Point> machines;
    std::vector<Point> gate;
    std::vector<Point> servicePassage;
    Point reinforcement = nowhere;
    Point entry = nowhere;
    Point up = nowhere;
    Point down = nowhere;
    Point panel = nowhere;
    Point survivor = nowhere;
    Point reactor = nowhere;
    Point exit = nowhere;

    static bool contains(Point p);
    static int index(Point p) { return p.y * width + p.x; }
    Tile tile(Point p) const;
    bool walkable(Point p) const;
    bool fits(Vec p, float radius) const;
    Vec slide(Vec p, Vec movement, float radius) const;
    bool clearLine(Point from, Point to) const;
    Distances distancesFrom(Point start, float clearance = 0.f) const;
};

Enemy makeEnemy(Point position, Mob kind);
int enemyHealth(Mob kind);
Floor makeFloor(FloorId id, std::mt19937& random);

} // namespace foundry
