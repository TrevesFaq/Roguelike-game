#pragma once

#include "game.h"

namespace foundry {

enum class Checkpoint { BeforePower, BeforeBoss };

std::filesystem::path checkpointPath(const std::filesystem::path& directory, Checkpoint slot);
bool writeTestCheckpoint(const Game& game, const std::filesystem::path& file, Checkpoint slot);
std::optional<Game> loadCheckpoint(const std::filesystem::path& file, Checkpoint slot);

} // namespace foundry
