/*!
 * @file mspell-damage-calculator.h
 * @brief モンスターの使う呪文の威力の計算の宣言
 */

#pragma once

#include "system/angband.h"
#include <string>

enum spell_flag_type {
    DAM_ROLL = 1,
    DAM_MAX = 2,
    DAM_MIN = 3,
    DICE_NUM = 4,
    DICE_SIDE = 5,
    DICE_MULT = 6,
    DICE_DIV = 7,
    BASE_DAM = 8,
};

enum class MonsterAbilityType;
enum class MonraceId : short;
class Dice;
class PlayerType;
int monspell_damage_base(
    int player_hp, MonsterAbilityType ms_type, int hp, int rlev, bool powerful, const Dice &shoot_dice, int shoot_base, int TYPE);
int monspell_damage(PlayerType *player_ptr, MonsterAbilityType ms_type, MONSTER_IDX m_idx, int TYPE);
int monspell_race_damage(PlayerType *player_ptr, MonsterAbilityType ms_type, MonraceId monrace_id, int type);
int monspell_bluemage_damage(PlayerType *player_ptr, MonsterAbilityType ms_type, PLAYER_LEVEL plev, int type);
std::string describe_monspell_race_damage(PlayerType *player_ptr, MonsterAbilityType ms_type, MonraceId monrace_id);
std::string describe_monspell_bluemage_damage(PlayerType *player_ptr, MonsterAbilityType ms_type, PLAYER_LEVEL plev);
