#pragma once

class FloorType;

class PlayerType;
void set_hp_old(PlayerType *player_ptr);
void set_mana_old(PlayerType *player_ptr);
void set_exp_frac_old(PlayerType *player_ptr);
void remove_water_cave(FloorType &floor);
