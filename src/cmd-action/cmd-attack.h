#pragma once

#include "combat/combat-options-type.h"
#include "system/angband.h"
#include "util/point-2d.h"

class PlayerType;
bool do_cmd_attack(PlayerType *player_ptr, POSITION y, POSITION x, combat_options mode);
void attack_blocking_monster(PlayerType *player_ptr, const Pos2D &pos);
