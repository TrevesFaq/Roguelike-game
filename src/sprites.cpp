#include "sprites.h"

#include <algorithm>
#include <fstream>
#include <iterator>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace foundry {
namespace {

struct ImageSpec {
    const char* file;
    unsigned width;
    unsigned height;
    bool repeat = false;
};

constexpr unsigned sheetWidth = framePixels * framesPerRow;
constexpr unsigned mobHeight = framePixels * 5;
constexpr std::array<ImageSpec, Sprites::count> images{{
    {"floor.png", 96, 96, true}, {"wall.png", 48, 48, true}, {"bridge.png", 48, 48, true},
    {"stairs.png", 64, 64}, {"player.png", sheetWidth, framePixels * 7},
    {"worker.png", sheetWidth, mobHeight}, {"screamer.png", sheetWidth, mobHeight},
    {"crawler.png", sheetWidth, mobHeight}, {"spitter.png", sheetWidth, mobHeight},
    {"fused.png", sheetWidth, mobHeight}, {"giant.png", sheetWidth, mobHeight},
    {"exploder.png", sheetWidth, mobHeight}, {"vomiter.png", sheetWidth, mobHeight},
    {"boss.png", sheetWidth, mobHeight}, {"projectiles.png", sheetWidth, framePixels * 3},
    {"effects.png", sheetWidth, framePixels * 6}, {"encounter.png", sheetWidth, framePixels * 5},
    {"player_mod.png", sheetWidth, framePixels * 7},
}};

} // namespace

Sprites::Sprites(const std::filesystem::path& directory, const ModContent& mods) {
    for (std::size_t i = 0; i < images.size(); ++i) {
        const auto& spec = images[i];
        std::ifstream input(directory / spec.file, std::ios::binary);
        if (!input) continue;
        const std::vector<char> bytes{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
        sf::Image image;
        if (bytes.empty() || !image.loadFromMemory(bytes.data(), bytes.size()) ||
            image.getSize() != sf::Vector2u(spec.width, spec.height)) continue;
        if (!textures[i].loadFromImage(image)) continue;
        textures[i].setSmooth(false);
        textures[i].setRepeated(spec.repeat);
        available[i] = true;
    }
    const auto load = [&](const std::filesystem::path& file) {
        if (file.empty() || modTextures.count(file)) return;
        std::error_code error;
        const auto status = std::filesystem::symlink_status(file, error);
        if (error || !std::filesystem::is_regular_file(status)) return;
        const auto size = std::filesystem::file_size(file, error);
        if (error || size < 24 || size > 1024 * 1024) return;
        std::ifstream input(file, std::ios::binary);
        std::vector<unsigned char> png(static_cast<std::size_t>(size));
        if (!input.read(reinterpret_cast<char*>(png.data()), png.size())) return;
        constexpr unsigned char header[]{137,80,78,71,13,10,26,10,0,0,0,13,'I','H','D','R'};
        if (!std::equal(std::begin(header), std::end(header), png.begin())) return;
        // Check the IHDR dimensions before handing the image to SFML.
        const auto dimension = [&](int start) {
            std::uint32_t value = 0;
            for (int i = start; i < start + 4; ++i) value = value * 256 + png[i];
            return value;
        };
        if (dimension(16) == 0 || dimension(16) > 512 || dimension(20) == 0 || dimension(20) > 512) return;
        auto& texture = modTextures[file];
        if (!texture.loadFromMemory(png.data(), png.size())) modTextures.erase(file);
    };
    for (const auto& enemy : mods.mobs) {
        load(enemy.sprite);
        load(enemy.animation);
        load(enemy.projectileSprite);
    }
    for (const auto& weapon : mods.weapons) {
        load(weapon.sprite);
        load(weapon.attackSprite);
        load(weapon.projectileSprite);
    }
}

const sf::Texture* Sprites::get(Art id) const {
    const auto i = static_cast<std::size_t>(id);
    return available[i] ? &textures[i] : nullptr;
}

const sf::Texture* Sprites::get(const ModEntry& entry) const {
    return get(entry.sprite);
}

const sf::Texture* Sprites::get(const std::filesystem::path& file) const {
    const auto it = modTextures.find(file);
    return it == modTextures.end() ? nullptr : &it->second;
}

std::size_t Sprites::loaded() const {
    return std::count(available.begin(), available.end(), true);
}

Art mobArt(Mob kind) {
    switch (kind) {
    case Mob::Worker: return Art::Worker;
    case Mob::Screamer: return Art::Screamer;
    case Mob::Crawler: return Art::Crawler;
    case Mob::Spitter: return Art::Spitter;
    case Mob::Fused: return Art::Fused;
    case Mob::Giant: return Art::Giant;
    case Mob::Exploder: return Art::Exploder;
    case Mob::Vomiter: return Art::Vomiter;
    case Mob::Boss: return Art::Boss;
    }
    return Art::Worker;
}

std::filesystem::path assetDirectory(const char* executable) {
#ifdef _WIN32
    // The full Unicode path works even when launched from another directory.
    std::wstring path(32768, L'\0');
    const auto size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (size > 0 && size < path.size()) {
        path.resize(size);
        return std::filesystem::path(path).parent_path() / "assets";
    }
#elif defined(__linux__)
    std::error_code error;
    const auto path = std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error) return path.parent_path() / "assets";
#endif
    return std::filesystem::absolute(executable).parent_path() / "assets";
}

} // namespace foundry
