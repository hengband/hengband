#pragma once

class FloorType;

class PlayerType;
void handle_stuff(PlayerType *player_ptr);
void handle_stuff_with_inventory_arrangement(PlayerType *player_ptr);
void health_track(const FloorType &floor, short m_idx);
