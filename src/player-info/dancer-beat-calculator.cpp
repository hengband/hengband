#include "player-info/dancer-beat-calculator.h"
#include <algorithm>

namespace dancer_beat {
/*!
 * @brief 舞台の広さから拍の上限を求める
 * @param floor_count 周囲の通れる床の数 (自分のマスを除く 5×5 の範囲)
 * @param has_heavy_armor 重い鎧を着ているか
 * @return 拍の上限
 */
int calc_stage_cap(int floor_count, bool has_heavy_armor)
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
int calc_move_gain(const Pos2DVec &last_move, const Pos2DVec &move)
{
    const auto has_last_move = (last_move.y != 0) || (last_move.x != 0);
    const auto is_return = (move.y == -last_move.y) && (move.x == -last_move.x);
    const auto is_step = has_last_move && (move != last_move) && !is_return;
    return is_step ? 2 : 1;
}

/*!
 * @brief 観客による回避の上乗せの割合を求める
 * @param audience 観客 (自分を見ている敵対モンスター) の数
 * @return 上乗せの割合 (%)
 */
int calc_audience_bonus_percent(int audience)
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
int calc_ac_bonus(int beat, int audience, int level)
{
    const auto base = beat * (level + 10) / 10;
    return base * (100 + calc_audience_bonus_percent(audience)) / 100;
}

/*!
 * @brief 見切りで軽減した後の範囲攻撃のダメージを求める
 * @param beat 拍
 * @param damage 軽減する前のダメージ
 * @return 軽減した後のダメージ
 */
int calc_evaded_damage(int beat, int damage)
{
    const auto percent = std::clamp(beat, 0, MAX_BEAT) * EVASION_PERCENT_PER_BEAT;
    return damage * (100 - percent) / 100;
}

/*!
 * @brief モンスターを残像に惑わせる確率を求める
 * @param beat 拍
 * @param monster_level モンスターのレベル
 * @param is_unique ユニークか
 * @return 確率 (%)
 * @details レベルの高いモンスターほど見破りやすく、ユニークはほぼ見破る
 */
int calc_afterimage_chance(int beat, int monster_level, bool is_unique)
{
    const auto chance = std::max(std::clamp(beat, 0, MAX_BEAT) * AFTERIMAGE_PERCENT_PER_BEAT - monster_level / 3, 0);
    return is_unique ? chance / 4 : chance;
}

/*!
 * @brief スポットライトによる光源の半径の上乗せを求める
 * @param beat 拍
 * @return 光源の半径の上乗せ
 */
int calc_light_bonus(int beat)
{
    if (beat >= MAX_BEAT) {
        return 2;
    }

    return beat >= LIGHT_STEP_BEAT ? 1 : 0;
}
}
