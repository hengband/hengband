/*!
 * @file player-view.h
 * @brief プレイヤーの視界の更新と、見えているかの判定
 */

#pragma once

#include "util/point-2d.h"

class PlayerType;
class MonsterEntity;
void update_view(PlayerType *player_ptr);
bool player_can_see_bold(PlayerType *player_ptr, const Pos2D &pos);
bool is_seen(PlayerType *player_ptr, const MonsterEntity &monster);
