#pragma once

class FloorType;
class PlayerType;
void check_random_quest_auto_failure(const FloorType &floor);
void execute_recall(PlayerType *player_ptr);
void execute_floor_reset(PlayerType *player_ptr);
