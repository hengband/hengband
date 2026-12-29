#pragma once

class FloorType;
class PlayerType;
void wipe_generate_random_floor_flags(FloorType &floor);
void apply_terrain_generation_changes(FloorType &floor);
void clear_cave(FloorType &floor);
void generate_floor(PlayerType *player_ptr);
