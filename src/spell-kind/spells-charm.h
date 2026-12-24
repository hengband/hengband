#pragma once

#include "system/angband.h"

class Direction;
class PlayerType;
bool charm_monster(PlayerType *player_ptr, const Direction &dir, int plev);
bool control_one_undead(PlayerType *player_ptr, const Direction &dir, int plev);
bool control_one_demon(PlayerType *player_ptr, const Direction &dir, int plev);
bool charm_animal(PlayerType *player_ptr, const Direction &dir, int plev);
