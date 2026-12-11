/*!
 * @file monster-status-setter.h
 * @date 2026/12/08
 * @author Hourier
 * @brief ペット化、敵対化、時間停止をモンスターへ設定する宣言
 */

#pragma once

#include "system/angband.h"

class MonsterEntity;
class PlayerType;
void set_pet(PlayerType *player_ptr, MonsterEntity &monster);
void anger_monster(PlayerType *player_ptr, MonsterEntity &monster);
bool set_monster_timewalk(PlayerType *player_ptr, MONSTER_IDX m_idx, int num, bool vs_player);
