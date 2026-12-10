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
    {"spider.png", sheetWidth, mobHeight}, {"giant.png", sheetWidth, mobHeight},
    {"exploder.png", sheetWidth, mobHeight}, {"vomiter.png", sheetWidth, mobHeight},
    {"boss.png", sheetWidth, mobHeight}, {"projectiles.png", sheetWidth, framePixels * 3},
    {"effects.png", sheetWidth, framePixels * 5},
}};

} // namespace

Sprites::Sprites(const std::filesystem::path& directory) {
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
}

const sf::Texture* Sprites::get(Art id) const {
    const auto i = static_cast<std::size_t>(id);
    return available[i] ? &textures[i] : nullptr;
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
    case Mob::Spider: return Art::Spider;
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
