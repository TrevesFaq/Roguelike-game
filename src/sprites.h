#pragma once

#include "map.h"

#include <SFML/Graphics.hpp>

#include <array>
#include <filesystem>

namespace foundry {

enum class Art {
    Floor, Wall, Bridge, Stairs, Player,
    Worker, Screamer, Crawler, Spitter, Spider, Giant, Exploder, Vomiter, Boss,
    Projectiles, Effects, Count
};

inline constexpr int framePixels = 64;
inline constexpr int framesPerRow = 4;

class Sprites {
public:
    static constexpr std::size_t count = static_cast<std::size_t>(Art::Count);

    explicit Sprites(const std::filesystem::path& directory);
    const sf::Texture* get(Art id) const;
    std::size_t loaded() const;

private:
    std::array<sf::Texture, count> textures;
    std::array<bool, count> available{};
};

Art mobArt(Mob kind);
std::filesystem::path assetDirectory(const char* executable);

} // namespace foundry
