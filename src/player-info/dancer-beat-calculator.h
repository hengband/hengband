/*!
 * @file dancer-beat-calculator.h
 * @brief 踊り子の拍の計算 (プレイヤーやフロアに依存しない部分)
 */

#pragma once

#include "util/point-2d.h"

namespace dancer_beat {
constexpr auto MAX_BEAT = 10; //!< 拍の最大値
constexpr auto STAGE_RADIUS = 2; //!< 舞台の広さを数える範囲 (自分から何マスまでか)
constexpr auto STILL_PENALTY = 2; //!< 移動しなかった行動の後に減る拍
constexpr auto HEAVY_HIT_PENALTY = 3; //!< 大きな被弾で減る拍
constexpr auto HEAVY_HIT_DIVISOR = 4; //!< 最大 HP のこの割合を超える被弾を大きな被弾とする
constexpr auto AUDIENCE_BONUS_PERCENT = 10; //!< 観客 1 体あたりの回避の上乗せ (%)
constexpr auto MAX_AUDIENCE_BONUS_PERCENT = 100; //!< 観客による回避の上乗せの上限 (%)

int calc_stage_cap(int floor_count, bool has_heavy_armor);
int calc_move_gain(const Pos2DVec &last_move, const Pos2DVec &move);
int calc_audience_bonus_percent(int audience);
int calc_ac_bonus(int beat, int audience, int level);
}
