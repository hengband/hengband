/*!
 * @file monster-knockback.h
 * @brief プレイヤーの攻撃でモンスターを吹き飛ばす処理の定義
 */

#pragma once

#include "util/point-2d.h"

class MonsterEntity;
class PlayerType;
class MonsterKnockback {
public:
    static void push(PlayerType *player_ptr, MonsterEntity &monster, const Pos2DVec &vec);
};
