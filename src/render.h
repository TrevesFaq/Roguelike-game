#pragma once

#include "game.h"
#include "sprites.h"

namespace foundry {

inline constexpr int screenWidth = 1120;
inline constexpr int screenHeight = 704;
inline const sf::FloatRect field{16, 68, 760, 620};
inline constexpr float tilePixels = 45.f;

enum class Screen { Title, Playing, Pause, Result, ConfirmNew, Checkpoints };
enum class Action { Continue, NewGame, Restart, Checkpoints, BeforePower, BeforeBoss, Menu, Quit };

struct Button {
    Action action;
    const wchar_t* text;
    bool enabled = true;
};

std::vector<Button> menuButtons(Screen screen, bool canContinue);
sf::FloatRect buttonBounds(std::size_t row);
Vec cameraTarget(Vec player);
Vec aimAt(sf::Vector2f mouse, Vec camera);
void drawWorld(sf::RenderTarget& target, const Sprites& sprites, const Game& game,
               Vec camera, sf::Vector2f mouse, bool active);
void render(sf::RenderTarget& target, const Sprites& sprites, const Game* game, Screen screen, Vec camera,
            sf::Vector2f mouse, std::size_t selectedButton, const std::wstring& menuError);

} // namespace foundry
