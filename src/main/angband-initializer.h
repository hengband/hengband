#pragma once
/*!
 * @file angband-initializer.h
 * @brief 変愚蛮怒のシステム初期化処理ヘッダファイル
 */

#include <filesystem>

class PlayerType;
void init_angband(PlayerType *player_ptr, bool no_term);
void init_file_paths(const std::filesystem::path &libpath);
