#include "render.h"
#include "checkpoints.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <optional>
#include <random>
#include <string>

namespace {

using Keyboard = sf::Keyboard::Scan;
using namespace foundry;

Vec movementKeys() {
    const auto pressed = [](sf::Keyboard::Scancode key, sf::Keyboard::Scancode arrow) {
        return sf::Keyboard::isKeyPressed(key) || sf::Keyboard::isKeyPressed(arrow) ? 1.f : 0.f;
    };
    return {pressed(Keyboard::D, Keyboard::Right) - pressed(Keyboard::A, Keyboard::Left),
            pressed(Keyboard::S, Keyboard::Down) - pressed(Keyboard::W, Keyboard::Up)};
}

void fitView(sf::RenderWindow& window, unsigned width, unsigned height) {
    if (width == 0 || height == 0) return;
    sf::View view(sf::FloatRect(0, 0, screenWidth, screenHeight));
    const float scale = std::min(static_cast<float>(width) / screenWidth,
                                 static_cast<float>(height) / screenHeight);
    const float w = screenWidth * scale / width;
    const float h = screenHeight * scale / height;
    view.setViewport({(1.f - w) / 2.f, (1.f - h) / 2.f, w, h});
    window.setView(view);
}

int dependencyCheck() {
    const auto config = nlohmann::json::parse(R"({"tile_size":32})");
    sf::Clock clock;
    if (config.at("tile_size").get<int>() != 32 || clock.getElapsedTime().asMicroseconds() < 0) return 1;
    std::cout << "JSON parsing and SFML system initialization passed\n";
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "--self-test") return dependencyCheck();
    const auto assets = assetDirectory(argv[0]);
    const auto directory = mode == "--validate-mods" && argc > 2
        ? std::filesystem::u8path(argv[2]) : assets.parent_path() / "mods";
    auto loadedMods = loadMods(directory);
    if (mode == "--validate-mods" && argc > 2 && !std::filesystem::exists(directory)) {
        loadedMods.errors.push_back(directory.u8string() + ": directory not found");
    }
    for (const auto& error : loadedMods.errors) std::cerr << error << '\n';
    if (mode == "--validate-mods") {
        std::cout << "Monsters: " << loadedMods.content.mobs.size() << ", weapons: "
                  << loadedMods.content.weapons.size() << ", errors: " << loadedMods.errors.size() << '\n';
        return loadedMods.errors.empty() ? 0 : 1;
    }
    const auto logFile = assets.parent_path() / "mods.log";
    std::error_code logError;
    const auto logStatus = std::filesystem::symlink_status(logFile, logError);
    if (!std::filesystem::is_symlink(logStatus) &&
        (!loadedMods.errors.empty() || std::filesystem::is_regular_file(logStatus))) {
        std::ofstream log(logFile, std::ios::binary);
        for (const auto& error : loadedMods.errors) log << error << '\n';
    }
    const auto mods = std::make_shared<const ModContent>(std::move(loadedMods.content));
    const bool checkpointSmoke = mode == "--smoke-checkpoints";
    const bool smoke = mode == "--smoke-window" || checkpointSmoke;

    std::random_device seed;
    std::optional<Game> game;
    Screen screen = Screen::Title;
    Vec camera;
    std::size_t selected = 0;
    bool mouseAttack = false;
    std::wstring menuError;
    const sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
    const unsigned width = std::min<unsigned>(desktop.width * 95 / 100, screenWidth);
    const unsigned height = std::min<unsigned>(desktop.height * 90 / 100, screenHeight);
    sf::RenderWindow window(sf::VideoMode(width, height), sf::String(L"Литейный завод"));
    if (!window.isOpen()) return 1;
    const Sprites sprites(assets, *mods);
    if (smoke) {
        std::cout << "PNG textures loaded: " << sprites.loaded() << '/' << Sprites::count << '\n';
        std::cout << "Mod monsters: " << mods->mobs.size() << ", mod weapons: " << mods->weapons.size() << '\n';
    }
    fitView(window, width, height);
    window.setFramerateLimit(60);
    window.setKeyRepeatEnabled(false);

    const auto show = [&](Screen next) {
        screen = next;
        selected = 0;
        mouseAttack = false;
        menuError.clear();
        if (game) game->setPaused(screen != Screen::Playing);
        window.setMouseCursorVisible(screen != Screen::Playing);
    };
    const auto start = [&] {
        game.emplace(seed());
        game->addMods(mods);
        camera = cameraTarget(game->player());
        show(Screen::Playing);
    };
    const auto load = [&](Checkpoint slot) {
        auto saved = loadCheckpoint(checkpointPath(assets / "checkpoints", slot), slot);
        if (!saved) {
            menuError = L"НЕ УДАЛОСЬ ОТКРЫТЬ СОХРАНЕНИЕ.";
            return;
        }
        game = std::move(saved);
        game->addMods(mods);
        camera = cameraTarget(game->player());
        show(Screen::Playing);
    };
    const auto activate = [&](Action action) {
        switch (action) {
        case Action::NewGame:
            if (game && game->outcome() == Outcome::Playing) show(Screen::ConfirmNew);
            else start();
            break;
        case Action::Restart: start(); break;
        case Action::Continue: show(Screen::Playing); break;
        case Action::Checkpoints: show(Screen::Checkpoints); break;
        case Action::BeforePower: load(Checkpoint::BeforePower); break;
        case Action::BeforeBoss: load(Checkpoint::BeforeBoss); break;
        case Action::Menu: show(Screen::Title); break;
        case Action::Quit: window.close(); break;
        }
    };

    sf::Clock clock;
    unsigned frames = 0;
    while (window.isOpen()) {
        const float dt = clock.restart().asSeconds();
        const bool wasPlaying = screen == Screen::Playing;
        sf::Event event{};
        while (window.isOpen() && window.pollEvent(event)) {
            if (event.type == sf::Event::Closed) window.close();
            if (event.type == sf::Event::Resized) fitView(window, event.size.width, event.size.height);
            if (event.type == sf::Event::LostFocus && screen == Screen::Playing) show(Screen::Pause);
            if (event.type == sf::Event::KeyPressed && event.key.scancode == Keyboard::Escape) {
                if (screen == Screen::Playing) show(Screen::Pause);
                else if (screen == Screen::Pause) show(Screen::Playing);
                else if (screen != Screen::Title) show(Screen::Title);
                continue;
            }
            if (screen == Screen::Playing) {
                if (event.type == sf::Event::KeyPressed) {
                    switch (event.key.scancode) {
                    case Keyboard::E: {
                        const FloorId before = game->currentFloor();
                        game->interact();
                        if (before != game->currentFloor()) camera = cameraTarget(game->player());
                        break;
                    }
                    case Keyboard::Space:
                        if (game->talking()) game->interact();
                        break;
                    case Keyboard::Num1: game->select(Weapon::Pipe); break;
                    case Keyboard::Num2: game->select(Weapon::Gear); break;
                    case Keyboard::Num3: game->select(Weapon::Nailgun); break;
                    case Keyboard::Num4: game->select(Weapon::Mod); break;
                    default: break;
                    }
                }
                if (event.type == sf::Event::MouseButtonPressed && event.mouseButton.button == sf::Mouse::Left) {
                    mouseAttack = true;
                }
                continue;
            }
            const auto buttons = menuButtons(screen, game && game->outcome() == Outcome::Playing);
            if (event.type == sf::Event::KeyPressed) {
                const auto key = event.key.scancode;
                if (key == Keyboard::Up || key == Keyboard::Down) {
                    const std::size_t step = key == Keyboard::Down ? 1 : buttons.size() - 1;
                    do { selected = (selected + step) % buttons.size(); } while (!buttons[selected].enabled);
                }
                if (key == Keyboard::Enter && buttons[selected].enabled) activate(buttons[selected].action);
            }
            if (event.type == sf::Event::MouseMoved) {
                const auto mouse = window.mapPixelToCoords({event.mouseMove.x, event.mouseMove.y});
                for (std::size_t i = 0; i < buttons.size(); ++i) {
                    if (buttons[i].enabled && buttonBounds(i).contains(mouse)) selected = i;
                }
            }
            if (event.type == sf::Event::MouseButtonReleased && event.mouseButton.button == sf::Mouse::Left) {
                const auto mouse = window.mapPixelToCoords({event.mouseButton.x, event.mouseButton.y});
                for (std::size_t i = 0; i < buttons.size(); ++i) {
                    if (buttons[i].enabled && buttonBounds(i).contains(mouse)) {
                        activate(buttons[i].action);
                        break;
                    }
                }
            }
        }
        if (!window.isOpen()) break;
        const auto mouse = window.mapPixelToCoords(sf::Mouse::getPosition(window));
        if (screen == Screen::Playing && wasPlaying) {
            PlayerInput input;
            input.movement = movementKeys();
            if (field.contains(mouse)) {
                input.aim = aimAt(mouse, camera);
                input.attacking = mouseAttack || sf::Mouse::isButtonPressed(sf::Mouse::Left);
            }
            input.attacking = input.attacking || sf::Keyboard::isKeyPressed(Keyboard::Space);
            mouseAttack = false;
            game->update(dt, input);
            camera = camera + (cameraTarget(game->player()) - camera) * (1.f - std::exp(-12.f * dt));
        }
        if (screen == Screen::Playing && game->outcome() != Outcome::Playing) show(Screen::Result);
        window.setMouseCursorVisible(screen != Screen::Playing || !field.contains(mouse));
        window.clear();
        render(window, sprites, game ? &*game : nullptr, screen, camera, mouse, selected, menuError);
        window.display();
        if (checkpointSmoke) {
            ++frames;
            if (frames == 1) activate(Action::Checkpoints);
            if (frames == 2) {
                activate(Action::BeforePower);
                if (!game || game->currentFloor() != B1 || game->lightsOn()) return 1;
            }
            if (frames == 3) activate(Action::Checkpoints);
            if (frames == 4) {
                activate(Action::BeforeBoss);
                if (!game || game->currentFloor() != B2 || !game->lightsOn()) return 1;
            }
            if (frames == 5) {
                std::cout << "Both checkpoints loaded through the game menu\n";
                window.close();
            }
        } else if (smoke) {
            ++frames;
            if (frames == 1) start();
            if (frames == 3) show(Screen::Pause);
            if (frames == 4) show(Screen::Title);
            if (frames == 5) activate(Action::Continue);
            if (frames == 6) window.close();
        }
    }
    return 0;
}
