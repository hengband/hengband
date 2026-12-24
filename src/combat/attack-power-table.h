/*!
 * @file attack-power-table.h
 * @brief 打撃回数と修行僧のダメージのテーブル
 */

#pragma once

#include "system/angband.h"
#include "system/player/player-level.h"

constexpr auto MAX_ADJ_STR = 38;
constexpr auto MAX_ADJ_DEX = 39;

extern const int monk_ave_damage[PLAYER_MAX_MAX_LEVEL + 1][3];
extern const byte adj_str_blow[MAX_ADJ_STR];
extern const byte adj_dex_blow[MAX_ADJ_DEX];
extern const byte blows_table[12][12];
