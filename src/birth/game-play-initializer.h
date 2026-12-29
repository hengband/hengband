#pragma once

class FloorType;

class PlayerType;
void player_wipe_without_name(PlayerType *player_ptr);
void init_dungeon_quests(FloorType &floor);
void init_turn(PlayerType *player_ptr);
