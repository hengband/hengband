/*!
 * @file cmd-attack.h
 * @brief 攻撃コマンド処理
 */

#pragma once

#include "combat/combat-options-type.h"
#include "system/angband.h"
#include "util/point-2d.h"
#include <tl/optional.hpp>

class MonsterEntity;
class PlayerType;
bool cannot_attack_in_melee(PlayerType *player_ptr);
bool is_attack_refused_by_zantetsu(PlayerType *player_ptr, const MonsterEntity &monster);
tl::optional<bool> try_cmd_attack(PlayerType *player_ptr, POSITION y, POSITION x, combat_options mode);
bool do_cmd_attack(PlayerType *player_ptr, POSITION y, POSITION x, combat_options mode);
void attack_blocking_monster(PlayerType *player_ptr, const Pos2D &pos);
