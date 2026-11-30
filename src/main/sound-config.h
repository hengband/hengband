/*!
 * @file sound-config.h
 * @brief 効果音の設定 (sound.cfg) の読み込みと、鳴らすファイルの選択 (Unix 系と Windows で共有する)
 */

#pragma once

#include "main/cfg-reader.h"
#include <filesystem>
#include <tl/optional.hpp>

CfgData read_sound_cfg(const std::filesystem::path &sound_dir);
tl::optional<std::filesystem::path> choose_sound_file(const tl::optional<CfgData> &cfg_data, const std::filesystem::path &sound_dir, int val);
