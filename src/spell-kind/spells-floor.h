#pragma once

class FloorType;

#include "system/angband.h"

class PlayerType;
void wiz_lite(PlayerType *player_ptr, bool ninja);
void wiz_dark(FloorType &floor);
void map_area(PlayerType *player_ptr, POSITION range);
bool destroy_area(PlayerType *player_ptr, const POSITION y1, const POSITION x1, POSITION r, bool in_generate);
