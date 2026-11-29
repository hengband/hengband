/*!
 * @file unix-spawn-player.h
 * @brief BGM・効果音を鳴らす外部のプログラムの起動 (Unix 系)
 */

#pragma once

#include <filesystem>
#include <sys/types.h>
#include <tl/optional.hpp>

tl::optional<pid_t> spawn_player(const std::filesystem::path &player, const std::filesystem::path &file);
