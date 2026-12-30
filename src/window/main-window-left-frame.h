#pragma once

class FloorType;

#include <string>

class PlayerType;
void print_title(PlayerType *player_ptr);
std::string get_player_title(PlayerType *player_ptr);
std::string get_displayed_race_title(PlayerType *player_ptr);
void print_level();
void print_exp(PlayerType *player_ptr);
void print_ac(PlayerType *player_ptr);
void print_hp(PlayerType *player_ptr);
void print_sp(PlayerType *player_ptr);
void print_gold(PlayerType *player_ptr);
void print_depth(const FloorType &floor);
void print_frame_basic(PlayerType *player_ptr);
void print_health(PlayerType *player_ptr, bool riding);
