#include "render.h"

#include <algorithm>
#include <cmath>

namespace foundry {
namespace {

const sf::Color black(16, 13, 12);
const sf::Color shadow(37, 32, 30);
const sf::Color stone(68, 61, 55);
const sf::Color brass(177, 127, 72);
const sf::Color pale(205, 194, 179);
const sf::Color rust(114, 59, 38);
constexpr float tau = 6.2831853f;

void rect(sf::RenderTarget& target, Vec p, float width, float height, sf::Color color) {
    sf::RectangleShape shape({width, height});
    shape.setPosition(p.x, p.y);
    shape.setFillColor(color);
    target.draw(shape);
}

void disk(sf::RenderTarget& target, Vec p, float radius, sf::Color color, unsigned sides = 26) {
    sf::CircleShape shape(radius, sides);
    shape.setOrigin(radius, radius);
    shape.setPosition(p.x, p.y);
    shape.setFillColor(color);
    target.draw(shape);
}

void bar(sf::RenderTarget& target, Vec from, Vec to, float thickness, sf::Color color) {
    const Vec delta = to - from;
    sf::RectangleShape shape({length(delta), thickness});
    shape.setOrigin(0.f, thickness / 2);
    shape.setPosition(from.x, from.y);
    shape.setRotation(std::atan2(delta.y, delta.x) * 57.29578f);
    shape.setFillColor(color);
    target.draw(shape);
}

sf::Color dim(sf::Color color) {
    return sf::Color(color.r * 36 / 100, color.g * 33 / 100, color.b * 31 / 100, color.a);
}

// Sprites and geometry use the same world coordinates. Missing art is
// reported to the caller so it can draw the original shapes.
bool sheetFrame(sf::RenderTarget& target, const Sprites& sprites, Art art, int row, int frame,
                Vec position, float size, bool flip = false, float degrees = 0.f) {
    const auto* texture = sprites.get(art);
    if (!texture) return false;
    sf::Sprite sprite(*texture, sf::IntRect(frame * framePixels, row * framePixels, framePixels, framePixels));
    const bool actor = art == Art::Player || (art >= Art::Worker && art <= Art::Boss);
    sprite.setOrigin(framePixels / 2.f, actor ? 37.f : framePixels / 2.f);
    sprite.setPosition(position.x, position.y);
    const float scale = size / framePixels;
    sprite.setScale(flip ? -scale : scale, scale);
    sprite.setRotation(degrees);
    target.draw(sprite);
    return true;
}

bool surface(sf::RenderTarget& target, const sf::Texture* texture, Vec xy,
             float width, float height, bool lit) {
    if (!texture) return false;
    constexpr float pixelsPerCell = 16.f;
    const int texWidth = std::max(1, static_cast<int>(std::round(pixelsPerCell * width)));
    const int texHeight = std::max(1, static_cast<int>(std::round(pixelsPerCell * height)));
    sf::Sprite sprite(*texture, {static_cast<int>(xy.x * pixelsPerCell), static_cast<int>(xy.y * pixelsPerCell),
                                 texWidth, texHeight});
    sprite.setPosition(xy.x, xy.y);
    sprite.setScale(width / texWidth, height / texHeight);
    if (!lit) sprite.setColor(dim(sf::Color::White));
    target.draw(sprite);
    return true;
}

int cycleFrame(float progress, float framesPerUnit) {
    return static_cast<int>(progress * framesPerUnit) % framesPerRow;
}

int effectFrame(float remaining, float duration) {
    const int at = static_cast<int>((1.f - remaining / duration) * framesPerRow);
    return std::clamp(at, 0, framesPerRow - 1);
}

float angleOf(Vec direction) {
    return std::atan2(direction.y, direction.x) * (360.f / tau);
}

void slab(sf::RenderTarget& target, Vec tile, sf::Color base) {
    sf::Vertex quad[4];
    const Vec corners[]{{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (std::size_t i = 0; i < 4; ++i) {
        const Vec p = tile + corners[i];
        const int tint = static_cast<int>(5.f * std::sin(.63f * p.x + .39f * p.y) +
                                         3.f * std::cos(.47f * p.y - .24f * p.x));
        quad[i] = {{p.x, p.y}, sf::Color(base.r + tint, base.g + tint, base.b + tint, base.a)};
    }
    target.draw(quad, 4, sf::Quads);
}

void terrain(sf::RenderTarget& target, const Sprites& sprites, const Game& game, Point p) {
    const Floor& floor = game.map();
    // Let the fading edge of the light meet continuous geometry. Exploration
    // and enemy visibility still use the narrower range defined by the game.
    const bool lit = game.visible(p) || (!game.lightsOn() &&
        length(middle(p) - game.player()) < Game::flashlightRadius + 1.5f &&
        floor.clearLine(cellAt(game.player()), p));
    if (!lit && !floor.seen[Floor::index(p)]) return;
    const Tile tile = floor.tile(p);
    const auto color = [lit](sf::Color base) { return lit ? base : dim(base); };
    const Vec xy{static_cast<float>(p.x), static_cast<float>(p.y)};
    if (tile == Tile::Wall) {
        const sf::Color face = color(sf::Color(84, 76, 69));
        const sf::Color lip = color(sf::Color(109, 94, 78));
        const auto edge = [&](Vec at, float width, float height) {
            if (!surface(target, sprites.get(Art::Wall), at, width, height, lit)) rect(target, at, width, height, face);
        };
        if (floor.tile(p + Point{0, 1}) != Tile::Wall) {
            edge(xy + Vec{0, .34f}, 1, .66f);
            rect(target, xy + Vec{0, .90f}, 1, .10f, lip);
        }
        if (floor.tile(p + Point{0, -1}) != Tile::Wall) edge(xy, 1, .20f);
        if (floor.tile(p + Point{1, 0}) != Tile::Wall) edge(xy + Vec{.77f, 0}, .23f, 1);
        if (floor.tile(p + Point{-1, 0}) != Tile::Wall) edge(xy, .23f, 1);
        return;
    }

    const Art art = tile == Tile::Bridge ? Art::Bridge : Art::Floor;
    const sf::Color base = tile == Tile::Bridge ? sf::Color(78, 64, 51) : stone;
    const bool textured = surface(target, sprites.get(art), xy, 1, 1, lit);
    if (!textured) slab(target, xy, color(base));
    if (tile == Tile::Bridge) {
        const sf::Color rail = color(sf::Color(143, 111, 77));
        if (floor.tile(p + Point{0, 1}) == Tile::Wall) rect(target, xy + Vec{0, .89f}, 1, .11f, rail);
        if (floor.tile(p + Point{0, -1}) == Tile::Wall) rect(target, xy, 1, .11f, rail);
        if (floor.tile(p + Point{1, 0}) == Tile::Wall) rect(target, xy + Vec{.89f, 0}, .11f, 1, rail);
        if (floor.tile(p + Point{-1, 0}) == Tile::Wall) rect(target, xy, .11f, 1, rail);
    }
    if (tile == Tile::Gate) {
        rect(target, xy + Vec{.03f, .03f}, .94f, .94f, color(shadow));
        bar(target, xy + Vec{.13f, .81f}, xy + Vec{.81f, .13f}, .1f, color(brass));
    }
    // Scattered stains, scratches and cracks interrupt the continuous slab.
    if (textured) return;
    const int grain = (p.x * 47 + p.y * 83 + p.x * p.y * 7) % 37;
    if (grain == 3 && tile == Tile::Floor) {
        disk(target, xy + Vec{.21f, .37f}, .17f, color(sf::Color(61, 49, 39)), 7);
        bar(target, xy + Vec{.17f, .43f}, xy + Vec{.58f, .17f}, .04f, color(sf::Color(108, 86, 65)));
    }
    if (grain == 11) {
        const auto scratch = color(sf::Color(47, 42, 37));
        bar(target, xy + Vec{.02f, .29f}, xy + Vec{.43f, .48f}, .028f, scratch);
        bar(target, xy + Vec{.43f, .48f}, xy + Vec{.71f, .38f}, .035f, scratch);
    }
}

bool onScreen(Vec p, Vec camera, float margin) {
    return p.x >= camera.x - margin && p.y >= camera.y - margin &&
           p.x <= camera.x + field.width / tilePixels + margin &&
           p.y <= camera.y + field.height / tilePixels + margin;
}

void drawMachine(sf::RenderTarget& target, Vec p, bool lit) {
    const auto shade = [lit](sf::Color c) { return lit ? c : dim(c); };
    rect(target, p - Vec{1.5f, 1.29f}, 3.f, 2.98f, shade(black));
    rect(target, p - Vec{1.38f, 1.43f}, 2.76f, 2.68f, shade(sf::Color(97, 76, 57)));
    rect(target, p - Vec{1.26f, 1.24f}, 2.54f, .27f, shade(brass));
    disk(target, p + Vec{-.2f, .12f}, .83f, shade(shadow), 12);
    disk(target, p + Vec{-.2f, .12f}, .61f, shade(sf::Color(112, 95, 78)), 12);
    disk(target, p + Vec{-.2f, .12f}, .31f, shade(black), 10);
    rect(target, p + Vec{.74f, -.55f}, .27f, 1.22f, shade(rust));
}

void fixtures(sf::RenderTarget& target, const Sprites& sprites, const Game& game, Vec camera) {
    const Floor& map = game.map();
    for (Point center : map.machines) {
        if (map.tile(center) != Tile::Machine || !onScreen(middle(center), camera, 1.6f)) continue;
        const bool seen = map.seen[Floor::index(center)] ||
                          map.seen[Floor::index(center + Point{0, 1})] ||
                          map.seen[Floor::index(center + Point{0, -1})] ||
                          map.seen[Floor::index(center + Point{1, 0})] ||
                          map.seen[Floor::index(center + Point{-1, 0})];
        if (seen) drawMachine(target, middle(center), length(game.player() - middle(center)) < Game::flashlightRadius || game.lightsOn());
    }
    for (Point p : {map.up, map.down, map.exit, map.panel, map.reactor, map.survivor}) {
        if (p == nowhere || !onScreen(middle(p), camera, 3.f) || !map.seen[Floor::index(p)]) continue;
        const bool lit = game.visible(p);
        const auto shade = [lit](sf::Color c) { return lit ? c : dim(c); };
        const Vec at = middle(p);
        if (p == map.up || p == map.down || p == map.exit) {
            if (const auto* texture = sprites.get(Art::Stairs)) {
                sf::Sprite sprite(*texture);
                sprite.setOrigin(32.f, 32.f);
                sprite.setPosition(at.x, at.y);
                sprite.setScale(3.35f / framePixels, 3.05f / framePixels);
                if (p == map.up) sprite.setRotation(180.f);
                sprite.setColor(shade(sf::Color::White));
                target.draw(sprite);
                if (p == map.exit) rect(target, at - Vec{.98f, 1.68f}, 1.96f, .27f, shade(sf::Color(139, 179, 110)));
                continue;
            }
            rect(target, at - Vec{1.62f, 1.36f}, 3.24f, 2.72f, shade(brass));
            rect(target, at - Vec{1.49f, 1.24f}, 2.98f, 2.48f, shade(black));
            for (int step = 0; step < 5; ++step) {
                const int brightness = 58 + (p == map.down ? 4 - step : step) * 13;
                rect(target, at + Vec{-1.27f, -1.02f + step * .43f}, 2.54f, .22f,
                     shade(sf::Color(brightness, brightness - 9, brightness - 15)));
            }
            if (p == map.exit) rect(target, at - Vec{.98f, 1.68f}, 1.96f, .27f, shade(sf::Color(139, 179, 110)));
        } else if (p == map.reactor) {
            disk(target, at + Vec{0, .4f}, 2.46f, shade(black));
            disk(target, at, 2.25f, shade(rust), 14);
            disk(target, at, 1.94f, shade(sf::Color(93, 79, 67)), 14);
            disk(target, at, 1.48f, shade(shadow));
            disk(target, at, .99f, shade(sf::Color(158, 82, 50)), 12);
            disk(target, at, .53f, shade(brass), 10);
        } else if (p == map.panel) {
            rect(target, at - Vec{1.34f, 1.12f}, 2.68f, 2.25f, shade(black));
            rect(target, at - Vec{1.17f, 1.03f}, 2.34f, 1.96f, shade(sf::Color(122, 102, 75)));
            rect(target, at - Vec{.66f, .48f}, 1.32f, .57f, shade(shadow));
            disk(target, at + Vec{.38f, .35f}, .19f, shade(game.lightsOn() ? sf::Color(142, 175, 107) : rust));
        } else {
            disk(target, at + Vec{0, .5f}, .85f, shade(black));
            rect(target, at - Vec{.52f, .36f}, 1.04f, 1.31f, shade(sf::Color(142, 122, 88)));
            disk(target, at - Vec{0, .57f}, .53f, shade(sf::Color(183, 142, 104)));
        }
    }
}

void itemAt(sf::RenderTarget& target, Item item, Vec p) {
    disk(target, p, .58f, black);
    if (item == Item::Medkit) {
        rect(target, p - Vec{.41f, .33f}, .82f, .66f, pale);
        rect(target, p - Vec{.08f, .23f}, .16f, .46f, rust);
        rect(target, p - Vec{.23f, .08f}, .46f, .16f, rust);
    } else if (item == Item::Pipe || item == Item::Nailgun) {
        bar(target, p - Vec{.54f, 0}, p + Vec{.54f, 0}, item == Item::Pipe ? .19f : .31f, pale);
        if (item == Item::Nailgun) bar(target, p + Vec{-.24f, 0}, p + Vec{-.39f, .35f}, .21f, brass);
    } else if (item == Item::GrateKey || item == Item::BasementKey) {
        disk(target, p + Vec{-.26f, 0}, .22f, brass);
        disk(target, p + Vec{-.26f, 0}, .09f, black);
        bar(target, p - Vec{.16f, 0}, p + Vec{.53f, 0}, .12f, brass);
        bar(target, p + Vec{.34f, 0}, p + Vec{.34f, .21f}, .11f, brass);
    } else {
        disk(target, p, .36f, brass, 8);
        disk(target, p, .16f, shadow, 8);
    }
}

sf::Color mobColor(Mob kind) {
    switch (kind) {
    case Mob::Boss: return sf::Color(146, 68, 51);
    case Mob::Spitter:
    case Mob::Vomiter: return sf::Color(124, 135, 80);
    case Mob::Crawler:
    case Mob::Spider: return sf::Color(119, 88, 83);
    case Mob::Exploder: return sf::Color(177, 112, 68);
    default: return sf::Color(136, 92, 75);
    }
}

void drawEnemy(sf::RenderTarget& target, const Sprites& sprites, const Game& game, const Enemy& enemy) {
    const auto p = enemy.position;
    const float r = enemyRadius(enemy.kind);
    if (enemy.fuse > 0.f) disk(target, p, 3.f, sf::Color(207, 123, 56, 68));
    int row = enemy.moving ? 1 : 0;
    int frame = enemy.moving ? cycleFrame(enemy.stride, 2.1f) : cycleFrame(game.animationTime(), 4.f);
    if (enemy.flash > 0.f) {
        row = 3;
        frame = effectFrame(enemy.flash, Game::enemyHurtDuration);
    } else if (enemy.fuse > 0.f || enemy.strike > 0.f) {
        row = 2;
        frame = enemy.fuse > 0.f ? effectFrame(enemy.fuse, .7f) : effectFrame(enemy.strike, Game::enemyAttackDuration);
    }
    if (!sheetFrame(target, sprites, mobArt(enemy.kind), row, frame, p, r * 2.95f, enemy.faceLeft)) {
        const sf::Color body = enemy.flash > 0.f ? pale : mobColor(enemy.kind);
        disk(target, p + Vec{0, .23f}, r * 1.02f, black, 16);
        if (enemy.kind == Mob::Crawler || enemy.kind == Mob::Spider) {
            for (int i = 0; i < 3; ++i) {
                const float dy = .54f * (i - 1) * r;
                bar(target, p + Vec{-.41f * r, dy}, p + Vec{-1.12f * r, dy + .27f}, .12f, body);
                bar(target, p + Vec{.41f * r, dy}, p + Vec{1.12f * r, dy + .27f}, .12f, body);
            }
        }
        disk(target, p - Vec{0, .07f}, r, body, enemy.kind == Mob::Boss ? 15 : 10);
        disk(target, p + Vec{-.22f * r, -.31f * r}, .42f * r, dim(body), 10);
        disk(target, p + Vec{-.35f * r, -.36f * r}, .11f * r, brass, 8);
        disk(target, p + Vec{.21f * r, -.30f * r}, .11f * r, brass, 8);
    }
    if (enemy.kind != Mob::Boss && enemy.flash > 0.f) {
        rect(target, p + Vec{-r, -r - .35f}, 2 * r, .13f, black);
        rect(target, p + Vec{-r, -r - .35f}, 2 * r * enemy.hp / enemyHealth(enemy.kind), .13f, brass);
    }
}

void playerShape(sf::RenderTarget& target, const Game& game) {
    const Vec p = game.player();
    const Vec facing = game.facing();
    const sf::Color silver = game.hurt() > 0.f ? sf::Color(185, 87, 67) : sf::Color(174, 169, 158);
    disk(target, p + Vec{0, .46f}, .99f, sf::Color(13, 11, 10, 187), 16);
    rect(target, p + Vec{-.69f, .43f}, .53f, .83f, sf::Color(112, 109, 102));
    rect(target, p + Vec{.16f, .43f}, .53f, .83f, sf::Color(112, 109, 102));
    rect(target, p - Vec{.83f, .70f}, 1.66f, 1.49f, silver);
    rect(target, p - Vec{.68f, .11f}, .26f, .79f, sf::Color(108, 104, 96));
    rect(target, p + Vec{.42f, -.11f}, .26f, .79f, sf::Color(108, 104, 96));
    rect(target, p - Vec{.69f, -.37f}, 1.38f, .16f, sf::Color(123, 115, 102));
    rect(target, p + Vec{-.2f, .24f}, .40f, .27f, brass);
    rect(target, p - Vec{.98f, .49f}, .33f, 1.01f, silver);
    rect(target, p + Vec{.65f, -.49f}, .33f, 1.01f, silver);
    disk(target, p - Vec{0, .77f}, .75f, pale, 18);
    disk(target, p - Vec{0, .79f} + facing * .43f, .36f, sf::Color(72, 78, 73), 14);
    const Vec hand = p + facing * .62f;
    if (game.weapon() != Weapon::Gear && game.hasPipe()) {
        bar(target, hand, hand + facing * .93f, game.weapon() == Weapon::Pipe ? .14f : .28f, brass);
    }
}

void drawPlayer(sf::RenderTarget& target, const Sprites& sprites, const Game& game) {
    const Vec p = game.player();
    int row = game.walking() ? 1 : 0;
    int frame = game.walking() ? cycleFrame(game.stride(), 1.7f) : cycleFrame(game.animationTime(), 4.f);
    Vec facing = game.facing();
    if (game.outcome() == Outcome::Dead) {
        row = 6;
        frame = 3;
    } else if (game.hurt() > 0.f) {
        row = 5;
        frame = effectFrame(game.hurt(), Game::hurtDuration);
    } else if (game.swing() > 0.f) {
        row = 2;
        frame = effectFrame(game.swing(), Game::swingDuration);
        facing = game.swingDirection();
    } else if (game.firing() > 0.f) {
        row = game.lastShot() == Shot::Nail ? 4 : 3;
        frame = effectFrame(game.firing(), Game::fireDuration);
        facing = game.fireDirection();
    }
    if (!sheetFrame(target, sprites, Art::Player, row, frame, p, 3.65f, facing.x < 0.f)) {
        playerShape(target, game);
    }
    if (game.outcome() == Outcome::Dead) return;

    if (game.firing() > 0.f) {
        const Vec direction = game.fireDirection();
        const Vec flash = p + direction * 1.07f - Vec{0, .38f};
        const int row = game.lastShot() == Shot::Nail ? 1 : 2;
        const int frame = effectFrame(game.firing(), Game::fireDuration);
        if (!sheetFrame(target, sprites, Art::Effects, row, frame, flash, 2.1f, false, angleOf(direction))) {
            bar(target, flash, flash + direction * .55f, .14f, brass);
        }
    }
    if (game.swing() <= 0.f) return;
    const Vec swing = game.swingDirection();
    const int slashFrame = effectFrame(game.swing(), Game::swingDuration);
    if (sheetFrame(target, sprites, Art::Effects, 0, slashFrame, p, 6.35f, false, angleOf(swing))) return;
    const float angle = std::atan2(swing.y, swing.x);
    const sf::Color color(255, 215, 155, static_cast<sf::Uint8>(240 * game.swing() / Game::swingDuration));
    sf::VertexArray arc(sf::TriangleStrip);
    for (int i = 0; i <= 16; ++i) {
        const float a = angle - 1.24f + i * .155f;
        const Vec ray{std::cos(a), std::sin(a)};
        const Vec inner = p + ray * 2.62f;
        const Vec outer = p + ray * 2.85f;
        arc.append({{inner.x, inner.y}, color});
        arc.append({{outer.x, outer.y}, sf::Color(color.r, color.g, color.b, color.a / 2)});
    }
    target.draw(arc);
}

void flashlight(sf::RenderTarget& target, Vec p) {
    // Concentric gradients give the visible patch a soft edge.
    const float radius = Game::flashlightRadius;
    const float distances[]{0.f, radius * .43f, radius * .72f, radius, 28.f};
    const int darkness[]{0, 15, 105, 247, 247};
    for (int i = 0; i < 4; ++i) {
        sf::VertexArray ring(sf::TriangleStrip);
        for (int n = 0; n <= 56; ++n) {
            const float angle = n * (tau / 56.f);
            const Vec ray{std::cos(angle), std::sin(angle)};
            for (int k : {i, i + 1}) {
                const Vec q = p + ray * distances[k];
                ring.append({{q.x, q.y}, sf::Color(15, 11, 9, darkness[k])});
            }
        }
        target.draw(ring);
    }
}

} // namespace

void drawWorld(sf::RenderTarget& target, const Sprites& sprites, const Game& game,
               Vec camera, sf::Vector2f mouse, bool active) {
    const sf::View base = target.getView();
    const sf::FloatRect screen = base.getViewport();
    sf::View world(sf::FloatRect(camera.x, camera.y, field.width / tilePixels, field.height / tilePixels));
    world.setViewport({screen.left + screen.width * field.left / screenWidth,
                       screen.top + screen.height * field.top / screenHeight,
                       screen.width * field.width / screenWidth, screen.height * field.height / screenHeight});
    target.setView(world);
    const auto view = world.getSize();
    rect(target, camera, view.x, view.y, black);
    const int left = static_cast<int>(camera.x);
    const int top = static_cast<int>(camera.y);
    const int right = std::min(Floor::width, static_cast<int>(camera.x + view.x) + 1);
    const int bottom = std::min(Floor::height, static_cast<int>(camera.y + view.y) + 1);
    for (int y = top; y < bottom; ++y) {
        for (int x = left; x < right; ++x) terrain(target, sprites, game, {x, y});
    }
    fixtures(target, sprites, game, camera);
    for (int y = top; y < bottom; ++y) {
        for (int x = left; x < right; ++x) {
            const Point cell{x, y};
            const auto item = game.map().items[Floor::index(cell)];
            if (item != Item::None && game.visible(cell)) itemAt(target, item, middle(cell));
        }
    }
    if (game.blastTime() > 0.f) {
        disk(target, game.blastPosition(), Game::explosionRadius, sf::Color(184, 86, 45, 136));
        disk(target, game.blastPosition(), Game::explosionRadius * game.blastTime() / 1.35f, sf::Color(104, 49, 36, 166));
    }
    for (const FallenEnemy& corpse : game.fallenEnemies()) {
        const Enemy& enemy = corpse.enemy;
        if (!game.visible(cellAt(enemy.position))) continue;
        const float r = enemyRadius(enemy.kind);
        const int frame = effectFrame(corpse.remaining, Game::deathDuration);
        if (!sheetFrame(target, sprites, mobArt(enemy.kind), 4, frame, enemy.position, r * 2.95f, enemy.faceLeft)) {
            disk(target, enemy.position, r * corpse.remaining / Game::deathDuration, mobColor(enemy.kind));
        }
    }
    for (const Enemy& enemy : game.map().enemies) {
        if (onScreen(enemy.position, camera, enemyRadius(enemy.kind)) && game.visible(cellAt(enemy.position))) {
            drawEnemy(target, sprites, game, enemy);
        }
    }
    for (const Projectile& shot : game.projectiles()) {
        if (!game.visible(cellAt(shot.position))) continue;
        const int frame = cycleFrame(game.animationTime(), shot.type == Shot::Gear ? 18.f : 11.f);
        if (sheetFrame(target, sprites, Art::Projectiles, static_cast<int>(shot.type), frame,
                       shot.position, shot.type == Shot::Nail ? 1.65f : 1.25f, false,
                       shot.type == Shot::Gear ? 0.f : angleOf(shot.velocity))) continue;
        if (shot.type == Shot::Nail) {
            bar(target, shot.position - directionOf(shot.velocity) * .47f, shot.position, .09f, pale);
        } else disk(target, shot.position, .16f, shot.type == Shot::Acid ? sf::Color(166, 183, 93) : brass, 8);
    }
    if (!game.lightsOn()) flashlight(target, game.player());
    drawPlayer(target, sprites, game);
    for (const CombatEffect& effect : game.combatEffects()) {
        if (!game.visible(cellAt(effect.position))) continue;
        const int frame = effectFrame(effect.remaining, effect.burst ? Game::burstDuration : Game::sparkDuration);
        if (!sheetFrame(target, sprites, Art::Effects, effect.burst ? 4 : 3, frame,
                        effect.position, effect.burst ? 6.4f : 2.2f)) {
            disk(target, effect.position, effect.burst ? 1.15f : .23f, brass, 8);
        }
    }
    target.setView(base);
    if (active && !game.talking() && field.contains(mouse)) {
        rect(target, {mouse.x - 7, mouse.y - 1}, 14, 2, pale);
        rect(target, {mouse.x - 1, mouse.y - 7}, 2, 14, pale);
    }
}

} // namespace foundry
