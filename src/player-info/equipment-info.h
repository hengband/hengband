/*!
 * @file equipment-info.h
 * @date 2026/12/11
 * @author Habu
 * @brief 装備の状態 (武器の有無・両手持ち・防具の重さなど) の判定
 */

#pragma once

#include "system/angband.h"

class PlayerType;
bool has_melee_weapon(PlayerType *player_ptr, int i);
BIT_FLAGS16 empty_hands(PlayerType *player_ptr, bool riding_control);
bool can_two_hands_wielding(PlayerType *player_ptr);
int calc_armor_weight(PlayerType *player_ptr);
bool heavy_armor(PlayerType *player_ptr);
