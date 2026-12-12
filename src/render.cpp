#include "render.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace foundry {
namespace {

const sf::Color background(22, 18, 17);
const sf::Color panel(41, 35, 32);
const sf::Color ink(227, 216, 201);
const sf::Color muted(165, 149, 131);
const sf::Color amber(229, 174, 105);
const sf::Color cyan(192, 184, 155);
const sf::Color red(233, 100, 91);
const sf::Color green(149, 215, 143);
constexpr float sideX = 792.f;

void box(sf::RenderTarget& target, float x, float y, float w, float h, sf::Color color) {
    sf::RectangleShape shape({w, h});
    shape.setPosition(x, y);
    shape.setFillColor(color);
    target.draw(shape);
}

void disk(sf::RenderTarget& target, float x, float y, float radius, sf::Color color, unsigned sides = 24) {
    sf::CircleShape shape(radius, sides);
    shape.setOrigin(radius, radius);
    shape.setPosition(x, y);
    shape.setFillColor(color);
    target.draw(shape);
}

// Five pixels per row. Embedding the glyphs keeps the Russian UI asset-free.
constexpr unsigned char cyrillic[][7] = {
    {14,17,17,31,17,17,17}, {31,16,16,30,17,17,30}, {30,17,17,30,17,17,30}, // А Б В
    {31,16,16,16,16,16,16}, {7,5,5,9,9,31,17}, {31,16,16,30,16,16,31}, // Г Д Е
    {21,21,14,4,14,21,21}, {30,1,1,14,1,1,30}, {17,17,19,21,25,17,17}, // Ж З И
    {10,4,17,19,21,25,17}, {17,18,20,24,20,18,17}, {7,9,9,9,9,9,17}, // Й К Л
    {17,27,21,21,17,17,17}, {17,17,17,31,17,17,17}, {14,17,17,17,17,17,14}, // М Н О
    {31,17,17,17,17,17,17}, {30,17,17,30,16,16,16}, {14,17,16,16,16,17,14}, // П Р С
    {31,4,4,4,4,4,4}, {17,17,17,15,1,1,14}, {4,14,21,21,21,14,4}, // Т У Ф
    {17,17,10,4,10,17,17}, {18,18,18,18,18,31,1}, {17,17,17,15,1,1,1}, // Х Ц Ч
    {21,21,21,21,21,21,31}, {21,21,21,21,21,31,1}, {24,8,8,14,9,9,14}, // Ш Щ Ъ
    {17,17,17,25,21,21,25}, {16,16,16,30,17,17,30}, {14,17,1,7,1,17,14}, // Ы Ь Э
    {18,21,21,29,21,21,18}, {15,17,17,15,5,9,17}, // Ю Я
};
constexpr unsigned char latin[][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
    {7,2,2,2,2,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
};
constexpr unsigned char digits[][7] = {
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14},
};

int glyphRow(wchar_t ch, int row) {
    if (ch >= L'а' && ch <= L'я') ch = L'А' + (ch - L'а');
    if (ch >= L'a' && ch <= L'z') ch = L'A' + (ch - L'a');
    if (ch == L'ё') ch = L'Ё';
    if (ch >= L'А' && ch <= L'Я') return cyrillic[ch - L'А'][row];
    if (ch >= L'A' && ch <= L'Z') return latin[ch - L'A'][row];
    if (ch >= L'0' && ch <= L'9') return digits[ch - L'0'][row];
    switch (ch) {
    case L'Ё': {
        constexpr unsigned char rows[]{10, 31, 16, 30, 16, 16, 31};
        return rows[row];
    }
    case L'.': return row >= 5 ? 4 : 0;
    case L',': return row == 5 ? 4 : (row == 6 ? 8 : 0);
    case L':': return row == 2 || row == 5 ? 4 : 0;
    case L'/': return 1 << (row * 4 / 6);
    case L'-': return row == 3 ? 14 : 0;
    case L'+': return row == 3 ? 31 : (row >= 1 && row <= 5 ? 4 : 0);
    case L'!': return row < 5 || row == 6 ? 4 : 0;
    default: return 0;
    }
}

void label(sf::RenderTarget& target, const std::wstring& text, float x, float y,
           float scale, sf::Color color, std::size_t wrap = 0) {
    sf::VertexArray pixels(sf::Quads);
    const float left = x;
    const auto drawWord = [&](const std::wstring& word) {
        for (wchar_t ch : word) {
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if (!(glyphRow(ch, row) & (16 >> col))) continue;
                    const float px = x + col * scale;
                    const float py = y + row * scale;
                    pixels.append({{px, py}, color});
                    pixels.append({{px + scale, py}, color});
                    pixels.append({{px + scale, py + scale}, color});
                    pixels.append({{px, py + scale}, color});
                }
            }
            x += 6 * scale;
        }
    };
    if (!wrap) drawWord(text);
    else {
        std::wistringstream words(text);
        std::wstring word;
        std::size_t columns = 0;
        while (words >> word) {
            if (columns && columns + 1 + word.size() > wrap) {
                y += 11 * scale;
                x = left;
                columns = 0;
            }
            if (columns) {
                x += 6 * scale;
                ++columns;
            }
            drawWord(word);
            columns += word.size();
        }
    }
    target.draw(pixels);
}

void drawPanel(sf::RenderTarget& target, const Game& game) {
    box(target, sideX, field.top, 312, field.height, panel);
    box(target, sideX, field.top, 312, 3, amber);
    const float x = sideX + 16.f;
    constexpr int levels[] = {-2, -1, 1, 2, 3};
    label(target, L"ЭТАЖ " + std::to_wstring(levels[game.currentFloor()]), x, 88, 3, ink);
    label(target, L"ЗДОРОВЬЕ " + std::to_wstring(game.health()) + L"/" + std::to_wstring(Game::maxHealth),
          x, 125, 2, ink);
    box(target, x, 146, 280, 8, background);
    box(target, x, 146, 280.f * game.health() / Game::maxHealth, 8, game.health() <= 10 ? red : cyan);

    if (game.alarmActive()) {
        label(target, L"ДО ВЗРЫВА " + std::to_wstring(static_cast<int>(std::ceil(game.timeLeft()))) + L" С",
              x, 178, 2, red);
    } else label(target, L"ЗАДАЧА", x, 178, 2, muted);
    label(target, game.objective(), x, 202, 2, amber, 23);
    box(target, x, 293, 280, 1, muted);
    label(target, game.hasPipe() ? L"1  ТРУБА" : L"1  ТРУБА НЕ НАЙДЕНА", x, 316, 2,
          game.weapon() == Weapon::Pipe ? amber : ink);
    if (game.hasPipe() && game.weapon() == Weapon::Pipe) {
        box(target, x + 172, 321, 108, 4, background);
        box(target, x + 172, 321, 108 * game.pipeReadiness(), 4, amber);
    }
    label(target, L"2  ШЕСТЕРЁНКИ  " + std::to_wstring(game.gearCount()), x, 342, 2,
          game.weapon() == Weapon::Gear ? amber : ink);
    label(target, game.hasNailgun() ? L"3  ГВОЗДЕМЁТ  " + std::to_wstring(game.nailCount()) : L"3  ГВОЗДЕМЁТ ЗАПЕРТ",
          x, 368, 2, game.weapon() == Weapon::Nailgun ? amber : muted);
    if (const auto* mod = game.activeModWeapon()) {
        label(target, L"4 " + mod->name, x, 385, 1.6f, amber);
        box(target, x, 398, 280 * game.modWeaponReadiness(), 2, amber);
    } else if (game.hasModWeapon()) {
        label(target, L"4  МОД-ОРУЖИЕ", x, 385, 1.6f, muted);
    }
    box(target, x, 401, 280, 1, muted);
    label(target, L"КАРТА ЭТАЖА", x, 419, 1.5f, muted);
    const float miniY = 443.f;
    constexpr float pixel = 2.15f;
    box(target, x, miniY, Floor::width * pixel, Floor::height * pixel, background);
    sf::VertexArray minimap(sf::Quads);
    for (int y = 0; y < Floor::height; ++y) {
        for (int col = 0; col < Floor::width; ++col) {
            const Point p{col, y};
            const Tile tile = game.map().tile(p);
            if (!game.map().seen[Floor::index(p)] || tile == Tile::Wall) continue;
            const sf::Color color = tile == Tile::Bridge ? sf::Color(107, 78, 56) : sf::Color(85, 72, 64);
            const float px = x + col * pixel;
            const float py = miniY + y * pixel;
            minimap.append({{px, py}, color});
            minimap.append({{px + pixel, py}, color});
            minimap.append({{px + pixel, py + pixel}, color});
            minimap.append({{px, py + pixel}, color});
        }
    }
    target.draw(minimap);
    const Floor& floor = game.map();
    for (Point marker : {floor.up, floor.down, floor.exit, floor.panel, floor.reactor, floor.survivor}) {
        if (marker == nowhere || !floor.seen[Floor::index(marker)]) continue;
        const sf::Color color = marker == floor.exit ? green : (marker == floor.reactor ? red : cyan);
        const Vec at = middle(marker);
        box(target, x + at.x * pixel - 2.5f, miniY + at.y * pixel - 2.5f, 5, 5, color);
    }
    const Vec p = game.player();
    disk(target, x + p.x * pixel, miniY + p.y * pixel, 3.2f, amber);
}

void drawBottomMessage(sf::RenderTarget& target, const Game& game) {
    const float x = field.left + 18.f;
    const float width = field.width - 36.f;
    if (game.talking()) {
        box(target, x, 573, width, 97, sf::Color(27, 21, 19, 245));
        box(target, x, 573, width, 2, amber);
        label(target, L"ВЫЖИВШИЙ", x + 17, 586, 1.5f, amber);
        label(target, game.dialogueText(), x + 17, 608, 2, ink, 56);
        label(target, L"E / ПРОБЕЛ  ДАЛЬШЕ", x + width - 190, 653, 1.3f, muted);
        return;
    }
    const wchar_t* text = game.prompt();
    if (!*text) text = game.notice();
    if (!*text) return;
    box(target, x, 627, width, 43, sf::Color(24, 19, 17, 236));
    box(target, x, 627, 3, 43, amber);
    label(target, text, x + 15, 642, 1.6f, ink, 70);
}

void drawBossHealth(sf::RenderTarget& target, const Game& game) {
    if (game.currentFloor() != B2) return;
    const auto& enemies = game.map().enemies;
    const auto boss = std::find_if(enemies.begin(), enemies.end(),
                                   [](const Enemy& enemy) { return enemy.kind == Mob::Boss && enemy.alert; });
    if (boss == enemies.end()) return;

    const int maxHp = enemyHealth(Mob::Boss);
    const float x = field.left + (field.width - 420.f) / 2;
    const sf::Color fill = boss->hp <= maxHp / 2 ? red : amber;
    box(target, x, field.top + 13, 420, 42, sf::Color(24, 19, 17, 235));
    label(target, L"МАССА РЕАКТОРА  " + std::to_wstring(boss->hp) + L"/" + std::to_wstring(maxHp),
          x + 12, field.top + 21, 1.5f, ink);
    box(target, x + 12, field.top + 42, 396, 5, background);
    box(target, x + 12, field.top + 42, 396.f * boss->hp / maxHp, 5, fill);
}

void drawBackdrop(sf::RenderTarget& target) {
    const sf::Color steel(46, 38, 33);
    for (int x = 56; x < screenWidth; x += 115) {
        box(target, static_cast<float>(x), 0, 3, screenHeight, steel);
        box(target, static_cast<float>(x), 72, 30, 460, sf::Color(32, 26, 23));
        box(target, static_cast<float>(x) - 13, 118, 52, 9, steel);
        box(target, static_cast<float>(x) - 13, 548, 52, 9, steel);
    }
    for (int y = 85; y < screenHeight; y += 134) box(target, 0, static_cast<float>(y), screenWidth, 10, steel);
    disk(target, 908, 333, 159, sf::Color(57, 48, 41), 32);
    disk(target, 908, 333, 143, sf::Color(38, 32, 29), 32);
    disk(target, 908, 333, 81, sf::Color(67, 45, 33), 12);
    disk(target, 908, 333, 64, sf::Color(33, 36, 36), 12);
    for (int x = -24; x < screenWidth; x += 48) {
        sf::RectangleShape stripe({22, 38});
        stripe.setPosition(static_cast<float>(x), 660);
        stripe.setRotation(25.f);
        stripe.setFillColor(sf::Color(107, 81, 45));
        target.draw(stripe);
    }
}

void drawMenu(sf::RenderTarget& target, const Game* game, Screen screen, sf::Vector2f mouse,
              std::size_t selectedButton, const std::wstring& menuError) {
    if (screen == Screen::Title || screen == Screen::ConfirmNew || screen == Screen::Checkpoints) drawBackdrop(target);
    else box(target, 0, 0, screenWidth, screenHeight, sf::Color(6, 9, 11, 195));

    const wchar_t* title = L"ЛИТЕЙНЫЙ ЗАВОД";
    const wchar_t* subtitle = L"ЭКСПЕДИЦИЯ ПО ЗАЧИСТКЕ";
    if (screen == Screen::Pause) {
        title = L"ПАУЗА";
        subtitle = L"ESC / ПРОДОЛЖИТЬ ПАРТИЮ";
    } else if (screen == Screen::ConfirmNew) {
        title = L"НАЧАТЬ ЗАНОВО?";
        subtitle = L"ТЕКУЩАЯ ПАРТИЯ БУДЕТ ПОТЕРЯНА.";
    } else if (screen == Screen::Checkpoints) {
        title = L"ТЕСТОВЫЕ СОХРАНЕНИЯ";
        subtitle = game && game->outcome() == Outcome::Playing
            ? L"ЗАГРУЗКА ЗАМЕНИТ ТЕКУЩУЮ ПАРТИЮ."
            : L"ВЫБЕРИТЕ, С КАКОГО МЕСТА НАЧАТЬ.";
    } else if (screen == Screen::Result && game) {
        title = game->outcome() == Outcome::Escaped ? L"ВЫ ЭВАКУИРОВАЛИСЬ" : L"ЭКСПЕДИЦИЯ ПОГИБЛА";
        subtitle = game->message().c_str();
    }
    box(target, 296, 136, 528, 432, panel);
    box(target, 296, 136, 528, 4, amber);
    label(target, title, 331, 183, 3.5f, ink);
    label(target, subtitle, 332, 239, 1.5f, muted, 49);
    if (!menuError.empty()) label(target, menuError, 332, 271, 1.5f, red, 49);
    const bool canContinue = game && game->outcome() == Outcome::Playing;
    const auto buttons = menuButtons(screen, canContinue);
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        const Button& button = buttons[i];
        const auto bounds = buttonBounds(i);
        const bool focused = button.enabled && (i == selectedButton || bounds.contains(mouse));
        box(target, bounds.left, bounds.top, bounds.width, bounds.height,
            focused ? sf::Color(59, 52, 39) : background);
        if (focused) box(target, bounds.left, bounds.top, 4, bounds.height, amber);
        label(target, button.text, bounds.left + 18, bounds.top + 16, 2,
              focused ? amber : (button.enabled ? ink : sf::Color(83, 96, 100)));
    }
}

} // namespace

std::vector<Button> menuButtons(Screen screen, bool canContinue) {
    if (screen == Screen::Title) {
        return {{Action::NewGame, L"НОВАЯ ИГРА"}, {Action::Continue, L"ПРОДОЛЖИТЬ", canContinue},
                {Action::Checkpoints, L"ЗАГРУЗИТЬ СОХРАНЕНИЕ"},
                {Action::Quit, L"ВЫХОД"}};
    }
    if (screen == Screen::Pause) {
        return {{Action::Continue, L"ПРОДОЛЖИТЬ"}, {Action::Checkpoints, L"ЗАГРУЗИТЬ СОХРАНЕНИЕ"},
                {Action::Menu, L"ГЛАВНОЕ МЕНЮ"}};
    }
    if (screen == Screen::ConfirmNew) return {{Action::Menu, L"НАЗАД"}, {Action::Restart, L"НАЧАТЬ ЗАНОВО"}};
    if (screen == Screen::Checkpoints) {
        return {{Action::BeforePower, L"ПЕРЕД ВКЛЮЧЕНИЕМ СВЕТА"}, {Action::BeforeBoss, L"ПЕРЕД БОССОМ"},
                {Action::Menu, L"НАЗАД"}};
    }
    return {{Action::NewGame, L"НОВАЯ ИГРА"}, {Action::Checkpoints, L"ЗАГРУЗИТЬ СОХРАНЕНИЕ"},
            {Action::Menu, L"ГЛАВНОЕ МЕНЮ"}};
}

sf::FloatRect buttonBounds(std::size_t row) {
    return {332, 312.f + 62 * static_cast<float>(row), 456, 48};
}

Vec cameraTarget(Vec player) {
    const float w = field.width / tilePixels;
    const float h = field.height / tilePixels;
    return {std::clamp(player.x - w / 2, 0.f, Floor::width - w),
            std::clamp(player.y - h / 2, 0.f, Floor::height - h)};
}

Vec aimAt(sf::Vector2f mouse, Vec camera) {
    return camera + Vec{(mouse.x - field.left) / tilePixels, (mouse.y - field.top) / tilePixels};
}

void render(sf::RenderTarget& target, const Sprites& sprites, const Game* game, Screen screen, Vec camera,
            sf::Vector2f mouse, std::size_t selectedButton, const std::wstring& menuError) {
    box(target, 0, 0, screenWidth, screenHeight, background);
    if (game && (screen == Screen::Playing || screen == Screen::Pause || screen == Screen::Result)) {
        label(target, L"ЛИТЕЙНЫЙ ЗАВОД", field.left, 23, 3, ink);
        label(target, L"ESC  ПАУЗА", sideX + 16, 26, 2, muted);
        box(target, field.left - 1, field.top - 1, field.width + 2, field.height + 2, panel);
        drawWorld(target, sprites, *game, camera, mouse, screen == Screen::Playing);
        drawPanel(target, *game);
        if (screen == Screen::Playing) {
            drawBossHealth(target, *game);
            drawBottomMessage(target, *game);
        }
    }
    if (screen != Screen::Playing) drawMenu(target, game, screen, mouse, selectedButton, menuError);
}

} // namespace foundry
