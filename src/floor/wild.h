/*!
 * @file wild.h
 * @brief 荒野マップの生成とルール管理定義
 */

#pragma once

class PlayerType;
void wilderness_gen(PlayerType *player_ptr);
void wilderness_gen_small(PlayerType *player_ptr);
void init_wilderness_terrains();
bool change_wild_mode(PlayerType *player_ptr, bool encount);
