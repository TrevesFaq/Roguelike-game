#pragma once

#include "mods.h"

#include <SFML/Graphics.hpp>

#include <array>
#include <filesystem>
#include <map>

namespace foundry {

enum class Art {
    Floor, Wall, Bridge, Stairs, Player,
    Worker, Screamer, Crawler, Spitter, Fused, Giant, Exploder, Vomiter, Boss,
    Projectiles, Effects, Encounter, ModPlayer, Count
};

inline constexpr int framePixels = 64;
inline constexpr int framesPerRow = 4;

class Sprites {
public:
    static constexpr std::size_t count = static_cast<std::size_t>(Art::Count);

    explicit Sprites(const std::filesystem::path& directory, const ModContent& mods = {});
    const sf::Texture* get(Art id) const;
    const sf::Texture* get(const ModEntry& entry) const;
    const sf::Texture* get(const std::filesystem::path& file) const;
    std::size_t loaded() const;

private:
    std::array<sf::Texture, count> textures;
    std::array<bool, count> available{};
    std::map<std::filesystem::path, sf::Texture> modTextures;
};

Art mobArt(Mob kind);
std::filesystem::path assetDirectory(const char* executable);

} // namespace foundry
