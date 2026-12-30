#pragma once

class FloorType;

class PlayerType;
void rd_base_info(PlayerType *player_ptr);
void rd_experience(PlayerType *player_ptr);
void rd_skills(PlayerType *player_ptr);
void rd_race(PlayerType *player_ptr);
void rd_bounty_uniques(const FloorType &floor);
void rd_player_info(PlayerType *player_ptr);
