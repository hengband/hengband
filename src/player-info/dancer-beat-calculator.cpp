/*!
 * @file dancer-beat-calculator.cpp
 * @brief 踊り子の拍の計算
 */

#include "player-info/dancer-beat-calculator.h"
#include "system/player/player-level.h"
#include <algorithm>

namespace {
/*!
 * @brief 拍を 0〜DancerBeat::MAX_BEAT に収める
 * @param beat 拍
 * @return 収めた拍
 */
int clamp_beat(int beat)
{
    return std::clamp(beat, 0, DancerBeat::MAX_BEAT);
}
}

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
 * @return AC の上昇量
 */
int DancerBeat::calc_ac_bonus(int beat, int audience)
{
    const auto player_level = PlayerLevel::get_instance().current();
    const auto base = beat * (player_level + 10) / 10;
    return base * (100 + calc_audience_bonus_percent(audience)) / 100;
}

/*!
 * @brief 見切りで軽減した後の範囲攻撃のダメージを求める
 * @param beat 拍
 * @param damage 軽減する前のダメージ
 * @return 軽減した後のダメージ
 */
int DancerBeat::calc_evaded_damage(int beat, int damage)
{
    const auto percent = clamp_beat(beat) * EVASION_PERCENT_PER_BEAT;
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
int DancerBeat::calc_afterimage_chance(int beat, int monster_level, bool is_unique)
{
    const auto chance = std::max(clamp_beat(beat) * AFTERIMAGE_PERCENT_PER_BEAT - monster_level / 3, 0);
    return is_unique ? chance / 4 : chance;
}

/*!
 * @brief スポットライトによる光源の半径の上乗せを求める
 * @param beat 拍
 * @return 光源の半径の上乗せ
 */
int DancerBeat::calc_light_bonus(int beat)
{
    if (beat >= MAX_BEAT) {
        return 2;
    }

    return beat >= LIGHT_STEP_BEAT ? 1 : 0;
}

/*!
 * @brief 足さばきで攻撃する回数を求める
 * @param normal_blows ふだんの攻撃回数
 * @return 攻撃回数 (今のレベルに応じて増えるが、ふだんより少なくする。最低 1 回)
 */
int DancerBeat::calc_footwork_blows(int normal_blows)
{
    const auto player_level = PlayerLevel::get_instance().current();
    return std::max(1, std::min(1 + player_level / FOOTWORK_BLOW_LEVEL_DIVISOR, normal_blows - 1));
}

/*!
 * @brief 誘いの舞でモンスターに呪文・射撃・ブレスをやめさせる確率を求める
 * @param beat 拍
 * @param monster_level モンスターのレベル
 * @param is_unique ユニークか
 * @return 確率 (%)
 */
int DancerBeat::calc_lure_chance(int beat, int monster_level, bool is_unique)
{
    const auto chance = std::max(clamp_beat(beat) * LURE_PERCENT_PER_BEAT - monster_level / 2, 0);
    return is_unique ? chance / 2 : chance;
}

/*!
 * @brief 惑わしの舞の混乱の強さを求める
 * @param beat 拍
 * @return 混乱の強さ (モンスターの抵抗の判定に使う)
 */
int DancerBeat::calc_bewilder_power(int beat)
{
    const auto player_level = PlayerLevel::get_instance().current();
    return player_level + clamp_beat(beat) * BEWILDER_POWER_PER_BEAT;
}

/*!
 * @brief 見切りの舞でモンスターを感知する距離を求める
 * @param beat 拍
 * @return 距離
 */
int DancerBeat::calc_discern_range(int beat)
{
    return clamp_beat(beat) * DISCERN_RANGE_PER_BEAT;
}

/*!
 * @brief 鼓舞の舞による加速を求める
 * @param beat 拍
 * @return 加速
 */
int DancerBeat::calc_inspire_speed(int beat)
{
    return std::min(clamp_beat(beat) / 2, MAX_INSPIRE_SPEED);
}

/*!
 * @brief 扇の一閃のダメージを求める
 * @param beat 使った拍
 * @return ダメージ
 */
int DancerBeat::calc_fan_slash_damage(int beat)
{
    const auto player_level = PlayerLevel::get_instance().current();
    return clamp_beat(beat) * (player_level + 10) / 3;
}

/*!
 * @brief 舞台の下見で地図を描く距離を求める
 * @param beat 使った拍
 * @return 距離
 */
int DancerBeat::calc_survey_range(int beat)
{
    return clamp_beat(beat) * SURVEY_RANGE_PER_BEAT;
}

/*!
 * @brief 跳躍で跳べる距離を求める
 * @param beat 使った拍
 * @return 距離
 */
int DancerBeat::calc_leap_distance(int beat)
{
    return clamp_beat(beat);
}

/*!
 * @brief 影踏みで回り込んだ相手を斬る回数を求める
 * @param beat 使った拍
 * @return 斬る回数 (拍 2 につき 1 回、少なくとも 1 回)
 */
int DancerBeat::calc_shadow_step_blows(int beat)
{
    return std::max(clamp_beat(beat) / 2, 1);
}

/*!
 * @brief 幻惑の舞を舞っているときの、残像に惑わせる確率を求める
 * @param chance 舞っていないときの確率 (%)
 * @return 確率 (%)
 */
int DancerBeat::calc_dazzled_afterimage_chance(int chance)
{
    return std::min(chance * (100 + DAZZLE_AFTERIMAGE_BONUS_PERCENT) / 100, 100);
}

/*!
 * @brief 幻惑の舞でボルト・ビームを逸らす確率を求める
 * @param beat 拍
 * @param monster_level モンスターのレベル
 * @param is_unique ユニークか
 * @return 確率 (%)
 */
int DancerBeat::calc_deflect_chance(int beat, int monster_level, bool is_unique)
{
    const auto chance = std::max(clamp_beat(beat) * DAZZLE_DEFLECT_PERCENT_PER_BEAT - monster_level / 4, 0);
    return is_unique ? chance / 2 : chance;
}

/*!
 * @brief 喝采の朦朧の強さを求める
 * @param beat 使った拍
 * @return 朦朧の強さ
 */
int DancerBeat::calc_applause_stun_power(int beat)
{
    const auto player_level = PlayerLevel::get_instance().current();
    return player_level + clamp_beat(beat) * APPLAUSE_STUN_POWER_PER_BEAT;
}

/*!
 * @brief 喝采で回復する HP を求める
 * @param beat 使った拍
 * @param audience 観客の数
 * @return 回復する HP
 */
int DancerBeat::calc_applause_heal(int beat, int audience)
{
    return clamp_beat(beat) * std::max(audience, 0) * APPLAUSE_HEAL_PER_BEAT;
}

/*!
 * @brief 魅了の成功率を求める
 * @param beat 使った拍
 * @param monster_level モンスターのレベル
 * @return 成功率 (%)
 */
int DancerBeat::calc_charm_chance(int beat, int monster_level)
{
    const auto player_level = PlayerLevel::get_instance().current();
    return std::clamp(clamp_beat(beat) * CHARM_PERCENT_PER_BEAT + player_level - monster_level, 0, MAX_CHARM_PERCENT);
}

/*!
 * @brief 薔薇投げのダメージを求める
 * @param beat 使った拍
 * @return ダメージ
 * @details 1 体にしか当たらないので、扇の一閃より重くする
 */
int DancerBeat::calc_rose_toss_damage(int beat)
{
    const auto player_level = PlayerLevel::get_instance().current();
    return clamp_beat(beat) * (player_level + 10) / 2;
}

/*!
 * @brief 終幕のダメージを求める
 * @param beat 使った拍
 * @return ダメージ
 */
int DancerBeat::calc_finale_damage(int beat)
{
    const auto player_level = PlayerLevel::get_instance().current();
    return clamp_beat(beat) * player_level;
}
