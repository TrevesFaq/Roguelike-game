#pragma once

#include "map.h"

#include <cstdint>
#include <filesystem>
#include <string>

namespace foundry {

struct ModEntry {
    std::string id;
    std::wstring name;
    FloorId floor = F1;
    std::filesystem::path sprite;
    std::filesystem::path projectileSprite;
    std::uint32_t color = 0xffffff;
};

struct ModMob : ModEntry {
    std::filesystem::path animation;
    Mob behavior = Mob::Worker;
    int health = 20;
    int damage = 3;
    float speed = 5.f;
    int count = 2;
    int burst = 1;
};

enum class AttackMode { Melee, Ranged };
enum class Ammo { None, Gears, Nails };

struct ModWeapon : ModEntry {
    std::filesystem::path attackSprite;
    AttackMode attack = AttackMode::Melee;
    Ammo ammo = Ammo::None;
    int damage = 8;
    float range = 3.f;
    float cooldown = .6f;
    float gripX = .22f;
    float gripY = .72f;
    float chainRange = 0.f;
};

struct ModContent {
    std::vector<ModMob> mobs;
    std::vector<ModWeapon> weapons;
};

struct ModLoad {
    ModContent content;
    std::vector<std::string> errors;
};

ModLoad loadMods(const std::filesystem::path& directory);

} // namespace foundry
