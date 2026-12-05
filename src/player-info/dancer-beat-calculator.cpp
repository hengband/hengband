/*!
 * @file dancer-beat-calculator.cpp
 * @date 2026/12/11
 * @author Habu
 * @brief 踊り子の拍の計算 (プレイヤーやフロアに依存しない部分)
 */

#include "player-info/dancer-beat-calculator.h"
#include <algorithm>

/*!
 * @brief 舞台の広さから拍の上限を求める
 * @param floor_count 周囲の通れる床の数 (自分のマスを除く 5×5 の範囲)
 * @param has_heavy_armor 重い鎧を着ているか
 * @return 拍の上限
 */
int DancerBeat::calc_stage_cap(int floor_count, bool has_heavy_armor)
{
    const auto cap = std::clamp(floor_count / 2, 0, MAX_BEAT);
    return has_heavy_armor ? cap / 2 : cap;
}

/*!
 * @brief 移動で溜まる拍を求める
 * @param last_move 直前の移動の向き (直前の行動が移動でなければ 0, 0)
 * @param move 今回の移動の向き
 * @return 溜まる拍
 * @details 直前と違う向きへの移動 (ステップ) はさらに溜まる。ただし直前にいたマスへ戻る移動はステップとしない
 */
int DancerBeat::calc_move_gain(const Pos2DVec &last_move, const Pos2DVec &move)
{
    const auto has_last_move = (last_move != Pos2DVec{ 0, 0 });
    const auto is_return = (move == last_move.inverted());
    const auto is_step = has_last_move && (move != last_move) && !is_return;
    return is_step ? 2 : 1;
}

/*!
 * @brief 観客による回避の上乗せの割合を求める
 * @param audience 観客 (自分を見ている敵対モンスター) の数
 * @return 上乗せの割合 (%)
 */
int DancerBeat::calc_audience_bonus_percent(int audience)
{
    return std::clamp(audience * AUDIENCE_BONUS_PERCENT, 0, MAX_AUDIENCE_BONUS_PERCENT);
}

/*!
 * @brief 拍と観客による AC の上昇量を求める
 * @param beat 拍
 * @param audience 観客の数
 * @param level プレイヤーのレベル
 * @return AC の上昇量
 */
int DancerBeat::calc_ac_bonus(int beat, int audience, int level)
{
    const auto base = beat * (level + 10) / 10;
    return base * (100 + calc_audience_bonus_percent(audience)) / 100;
}
