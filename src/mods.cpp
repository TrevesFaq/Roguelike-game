#include "mods.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <codecvt>
#include <fstream>
#include <locale>
#include <map>
#include <stdexcept>
#include <string_view>

namespace foundry {
namespace {

namespace fs = std::filesystem;
using Json = nlohmann::json;
constexpr std::size_t maxEntries = 64;

struct Pack {
    std::string id;
    std::vector<std::string> requires;
    ModContent content;
    fs::path manifest;
};

void require(bool valid, const std::string& reason) {
    if (!valid) throw std::runtime_error(reason);
}

bool validId(const std::string& id) {
    return !id.empty() && id.size() <= 48 && id.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos;
}

std::string read(const fs::path& path) {
    std::error_code error;
    require(fs::is_regular_file(fs::symlink_status(path, error)), "missing or linked file: " + path.filename().u8string());
    const auto size = fs::file_size(path, error);
    require(!error && size <= 128 * 1024, "file exceeds 128 KiB: " + path.filename().u8string());
    std::ifstream input(path, std::ios::binary);
    std::string text(static_cast<std::size_t>(size), '\0');
    require(static_cast<bool>(input.read(text.data(), text.size())), "cannot read " + path.filename().u8string());
    if (text.compare(0, 3, "\xef\xbb\xbf") == 0) text.erase(0, 3);
    return text;
}

fs::path localFile(const fs::path& dir, const std::string& name, const char* extension) {
    const fs::path file = fs::u8path(name);
    require(file == file.filename() && file.extension() == extension &&
            name.find_first_of("/\\:") == std::string::npos, "expected a local " + std::string(extension) + " filename");
    const auto path = dir / file;
    std::error_code error;
    const auto status = fs::symlink_status(path, error);
    require(!fs::is_symlink(status), "linked files are not allowed: " + name);
    return path;
}

int integer(const Json& row, const char* key, int fallback, int low, int high) {
    if (!row.contains(key)) return fallback;
    const auto& value = row.at(key);
    require(value.is_number_integer() && value >= low && value <= high, std::string(key) +
            " must be an integer in [" + std::to_string(low) + ", " + std::to_string(high) + "]");
    return value.get<int>();
}

float number(const Json& row, const char* key, float fallback, float low, float high) {
    if (!row.contains(key)) return fallback;
    const auto& value = row.at(key);
    require(value.is_number() && value >= low && value <= high, std::string(key) +
            " must be a number in [" + std::to_string(low) + ", " + std::to_string(high) + "]");
    return value.get<float>();
}

void fields(const Json& row, std::initializer_list<std::string_view> allowed) {
    require(row.is_object(), "expected an object");
    for (auto it = row.begin(); it != row.end(); ++it) {
        require(std::find(allowed.begin(), allowed.end(), it.key()) != allowed.end(), "unknown field: " + it.key());
    }
}

void entry(ModEntry& result, const Json& row, const fs::path& dir) {
    result.id = row.at("id").get<std::string>();
    require(validId(result.id), "id must contain 1–48 lowercase Latin letters, digits, '-' or '_'");
    const auto utf8 = row.at("name").get<std::string>();
    result.name = std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>{}.from_bytes(utf8);
    require(!result.name.empty() && result.name.size() <= 21 &&
            result.name.find_first_of(L"\n\r\t") == std::wstring::npos, "name must have 1–21 characters");
    const int level = integer(row, "floor", 1, -2, 3);
    require(level != 0, "floor must be -2, -1, 1, 2 or 3");
    result.floor = static_cast<FloorId>(level < 0 ? level + 2 : level + 1);
    const auto color = row.value("color", "#FFFFFF");
    require(color.size() == 7 && color.front() == '#' && color.find_first_not_of("0123456789abcdefABCDEF", 1) ==
            std::string::npos, "color must look like #AABBCC");
    result.color = std::stoul(color.substr(1), nullptr, 16);
    if (row.contains("sprite")) result.sprite = localFile(dir, row.at("sprite").get<std::string>(), ".png");
    if (row.contains("projectile_sprite")) {
        result.projectileSprite = localFile(dir, row.at("projectile_sprite").get<std::string>(), ".png");
    }
}

ModMob mob(const Json& row, const fs::path& dir) {
    fields(row, {"id","name","floor","sprite","color","behavior","hp","damage","speed","count",
                 "animation","projectile_sprite","burst"});
    ModMob result;
    entry(result, row, dir);
    static const std::map<std::string, Mob> behaviors{
        {"melee", Mob::Worker}, {"acid", Mob::Spitter}, {"vomit", Mob::Vomiter}, {"explode", Mob::Exploder}
    };
    const auto behavior = behaviors.find(row.value("behavior", "melee"));
    require(behavior != behaviors.end(), "behavior must be melee, acid, vomit or explode");
    result.behavior = behavior->second;
    result.health = integer(row, "hp", 20, 1, 1000);
    result.damage = integer(row, "damage", 3, 1, 52);
    result.speed = number(row, "speed", 5.f, .5f, 16.f);
    result.count = integer(row, "count", 2, 1, 8);
    result.burst = integer(row, "burst", 1, 1, 3);
    require(result.burst == 1 || result.behavior == Mob::Spitter, "burst requires acid behavior");
    if (row.contains("animation")) result.animation = localFile(dir, row.at("animation").get<std::string>(), ".png");
    return result;
}

ModWeapon weapon(const Json& row, const fs::path& dir) {
    fields(row, {"id","name","floor","sprite","color","attack","ammo","damage","range","cooldown",
                 "attack_sprite","projectile_sprite","grip_x","grip_y","chain_range"});
    ModWeapon result;
    entry(result, row, dir);
    const auto attack = row.value("attack", "melee");
    require(attack == "melee" || attack == "ranged", "attack must be melee or ranged");
    result.attack = attack == "melee" ? AttackMode::Melee : AttackMode::Ranged;
    const auto ammo = row.value("ammo", "none");
    require(ammo == "none" || ammo == "gears" || ammo == "nails", "ammo must be none, gears or nails");
    require(result.attack == AttackMode::Ranged || ammo == "none", "only ranged weapons use ammo");
    result.ammo = ammo == "gears" ? Ammo::Gears : ammo == "nails" ? Ammo::Nails : Ammo::None;
    result.damage = integer(row, "damage", 8, 1, 300);
    const bool ranged = result.attack == AttackMode::Ranged;
    result.range = number(row, "range", ranged ? 12.f : 3.f, 1.f, ranged ? 32.f : 8.f);
    result.cooldown = number(row, "cooldown", .6f, .12f, 5.f);
    result.gripX = number(row, "grip_x", .22f, 0.f, 1.f);
    result.gripY = number(row, "grip_y", .72f, 0.f, 1.f);
    result.chainRange = number(row, "chain_range", 0.f, 0.f, 5.f);
    require(ranged || result.chainRange == 0.f, "chain_range requires ranged attack");
    if (row.contains("attack_sprite")) {
        result.attackSprite = localFile(dir, row.at("attack_sprite").get<std::string>(), ".png");
    }
    return result;
}

std::vector<std::string> csvCells(const std::string& line) {
    std::vector<std::string> cells(1);
    bool quoted = false;
    bool closed = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];
        if (quoted && ch == '"' && i + 1 < line.size() && line[i + 1] == '"') {
            cells.back() += ch;
            ++i;
        } else if (quoted && ch == '"') {
            quoted = false;
            closed = true;
        } else if (!quoted && ch == ',') {
            cells.emplace_back();
            closed = false;
        } else if (!closed && !quoted && cells.back().empty() && ch == '"') {
            quoted = true;
        } else {
            require(!closed && (quoted || ch != '"'), "invalid CSV quoting");
            cells.back() += ch;
        }
    }
    require(!quoted, "unclosed CSV quote");
    return cells;
}

std::string_view trim(std::string_view value) {
    const auto start = value.find_first_not_of(" \t\r");
    if (start == std::string_view::npos) return {};
    return value.substr(start, value.find_last_not_of(" \t\r") - start + 1);
}

Json csvRows(const fs::path& file) {
    const auto text = read(file);
    std::vector<std::string> headers;
    Json rows = Json::array();
    std::size_t at = 0;
    int lineNumber = 0;
    while (at < text.size()) {
        const auto end = text.find('\n', at);
        const auto line = trim(std::string_view(text).substr(at, end - at));
        at = end == std::string::npos ? text.size() : end + 1;
        ++lineNumber;
        if (line.empty()) continue;
        try {
            auto cells = csvCells(std::string(line));
            if (headers.empty()) {
                for (const auto& cell : cells) {
                    const std::string header(trim(cell));
                    require(!header.empty() && std::find(headers.begin(), headers.end(), header) == headers.end(),
                            "empty or duplicate CSV column");
                    headers.push_back(header);
                }
                continue;
            }
            require(cells.size() == headers.size(), "wrong number of CSV columns");
            Json row = Json::object();
            for (std::size_t col = 0; col < cells.size(); ++col) {
                const auto value = trim(cells[col]);
                if (value.empty()) continue;
                const auto& key = headers[col];
                const bool numeric = key == "hp" || key == "damage" || key == "speed" || key == "floor" ||
                                     key == "count" || key == "range" || key == "cooldown" || key == "burst" ||
                                     key == "grip_x" || key == "grip_y" || key == "chain_range";
                row[key] = numeric ? Json::parse(value) : Json(value);
            }
            rows.push_back({lineNumber, std::move(row)});
            require(rows.size() <= maxEntries, "too many entries");
        } catch (const std::exception& error) {
            throw std::runtime_error(file.filename().u8string() + ":" + std::to_string(lineNumber) + ": " + error.what());
        }
    }
    require(!headers.empty(), "missing CSV header in " + file.filename().u8string());
    return rows;
}

template<class Entry>
std::vector<Entry> entries(const Json& manifest, const char* key, const fs::path& dir,
                           Entry (*parse)(const Json&, const fs::path&)) {
    if (!manifest.contains(key)) return {};
    const auto& source = manifest.at(key);
    const bool csv = source.is_string();
    const auto rows = csv ? csvRows(localFile(dir, source.get<std::string>(), ".csv")) : source;
    require(rows.is_array() && rows.size() <= maxEntries, std::string(key) + " must be a list of at most 64 items or a CSV filename");
    std::vector<Entry> result;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        try {
            auto parsed = parse(csv ? rows[i][1] : rows[i], dir);
            require(std::none_of(result.begin(), result.end(), [&](const Entry& item) { return item.id == parsed.id; }),
                    "duplicate id: " + parsed.id);
            result.push_back(std::move(parsed));
        } catch (const std::exception& error) {
            const auto where = csv ? source.get<std::string>() + ":" + rows[i][0].dump()
                                   : std::string(key) + "[" + std::to_string(i + 1) + "]";
            throw std::runtime_error(where + ": " + error.what());
        }
    }
    return result;
}

Pack parsePack(const fs::path& dir) {
    const auto file = dir / "mod.json";
    const auto json = Json::parse(read(file));
    fields(json, {"id","name","version","requires","monsters","weapons"});
    Pack pack;
    pack.manifest = file;
    pack.id = json.at("id").get<std::string>();
    require(validId(pack.id), "invalid mod id");
    if (json.contains("name")) json.at("name").get<std::string>();
    if (json.contains("version")) json.at("version").get<std::string>();
    if (json.contains("requires")) {
        pack.requires = json.at("requires").get<std::vector<std::string>>();
        require(pack.requires.size() <= 100, "too many dependencies");
        for (const auto& id : pack.requires) require(validId(id), "invalid dependency id");
    }
    pack.content.mobs = entries(json, "monsters", dir, mob);
    pack.content.weapons = entries(json, "weapons", dir, weapon);
    return pack;
}

template<class Entry>
void merge(std::vector<Entry>& all, const std::vector<Entry>& incoming) {
    for (const auto& entry : incoming) {
        const auto found = std::find_if(all.begin(), all.end(), [&](const Entry& item) { return item.id == entry.id; });
        if (found == all.end()) all.push_back(entry);
        else *found = entry;
    }
}

} // namespace

ModLoad loadMods(const fs::path& directory) {
    ModLoad result;
    std::vector<fs::path> paths;
    try {
        if (!fs::exists(directory)) return result;
        const auto root = fs::canonical(directory);
        for (const auto& entry : fs::directory_iterator(directory)) {
            if (entry.is_directory() && !entry.is_symlink() && fs::exists(entry.path() / "mod.json") &&
                fs::canonical(entry.path()).parent_path() == root) {
                paths.push_back(entry.path());
            }
        }
    } catch (const fs::filesystem_error& error) {
        result.errors.push_back(directory.u8string() + ": " + error.code().message());
        return result;
    }
    std::sort(paths.begin(), paths.end());
    if (paths.size() > 100) {
        result.errors.push_back(directory.u8string() + ": at most 100 mods are loaded");
        paths.resize(100);
    }
    std::vector<Pack> packs;
    std::map<std::string, bool> loaded;
    for (const auto& path : paths) {
        try {
            auto pack = parsePack(path);
            require(loaded.emplace(pack.id, false).second, "duplicate mod id: " + pack.id);
            packs.push_back(std::move(pack));
        } catch (const std::exception& error) {
            result.errors.push_back((path / "mod.json").u8string() + ": " + error.what());
        }
    }
    bool advanced;
    do {
        advanced = false;
        for (auto& pack : packs) {
            if (pack.id.empty()) continue;
            const auto ready = [&](const std::string& id) {
                const auto found = loaded.find(id);
                return found != loaded.end() && found->second;
            };
            if (!std::all_of(pack.requires.begin(), pack.requires.end(), ready)) continue;
            auto next = result.content;
            merge(next.mobs, pack.content.mobs);
            merge(next.weapons, pack.content.weapons);
            if (next.mobs.size() <= maxEntries && next.weapons.size() <= maxEntries) {
                result.content = std::move(next);
                loaded.at(pack.id) = true;
            } else {
                result.errors.push_back(pack.manifest.u8string() + ": total limit of 64 monsters or weapons exceeded");
            }
            pack.id.clear();
            advanced = true;
            break; // Start again from the earliest eligible folder.
        }
    } while (advanced);

    for (const auto& pack : packs) {
        if (pack.id.empty()) continue;
        const auto unmet = std::find_if(pack.requires.begin(), pack.requires.end(), [&](const std::string& id) {
            const auto found = loaded.find(id);
            return found == loaded.end() || !found->second;
        });
        result.errors.push_back(pack.manifest.u8string() + ": missing, invalid or cyclic dependency: " + *unmet);
    }
    return result;
}

} // namespace foundry
