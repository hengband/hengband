/*!
 * @file dancer-beat-calculator.h
 * @date 2026/12/11
 * @author Habu
 * @brief 踊り子の拍の計算 (プレイヤーやフロアに依存しない部分)
 */

#pragma once

#include "util/point-2d.h"

/*!
 * @brief 踊り子の拍の計算を持つ (プレイヤーやフロアに依存しない)
 */
class DancerBeat {
public:
    static constexpr auto MAX_BEAT = 10; //!< 拍の最大値
    static constexpr auto STAGE_RADIUS = 2; //!< 舞台の広さを数える範囲 (自分から何マスまでか)
    static constexpr auto STILL_PENALTY = 2; //!< 移動しなかった行動の後に減る拍
    static constexpr auto HEAVY_HIT_PENALTY = 3; //!< 大きな被弾で減る拍
    static constexpr auto HEAVY_HIT_DIVISOR = 4; //!< 最大 HP のこの割合を超える被弾を大きな被弾とする
    static constexpr auto AUDIENCE_BONUS_PERCENT = 10; //!< 観客 1 体あたりの回避の上乗せ (%)
    static constexpr auto MAX_AUDIENCE_BONUS_PERCENT = 100; //!< 観客による回避の上乗せの上限 (%)
    static constexpr auto EVASION_PERCENT_PER_BEAT = 4; //!< 見切りで拍 1 あたりに軽減する範囲攻撃のダメージ (%)
    static constexpr auto AFTERIMAGE_PERCENT_PER_BEAT = 5; //!< 拍 1 あたりの残像に惑わせる確率 (%)
    static constexpr auto TRAP_LEAP_PERCENT_PER_BEAT = 8; //!< 拍 1 あたりの罠を跳び越える確率 (%)
    static constexpr auto LIGHT_STEP_BEAT = 5; //!< 軽い足取りが効く拍
    static constexpr auto LIGHT_STEP_ENERGY = 80; //!< 軽い足取りのときの歩く行動力
    static constexpr auto FOOTWORK_BLOW_LEVEL_DIVISOR = 15; //!< 足さばきの攻撃回数がこのレベルごとに 1 回増える
    static constexpr auto LURE_PERCENT_PER_BEAT = 6; //!< 拍 1 あたりの誘いの舞で呪文・射撃・ブレスをやめさせる確率 (%)
    static constexpr auto BEWILDER_PERCENT_PER_BEAT = 3; //!< 拍 1 あたりの惑わしの舞で観客を混乱させようとする確率 (%)
    static constexpr auto BEWILDER_POWER_PER_BEAT = 5; //!< 拍 1 あたりの惑わしの舞の混乱の強さ
    static constexpr auto DISCERN_RANGE_PER_BEAT = 2; //!< 拍 1 あたりの見切りの舞で感知する距離
    static constexpr auto MAX_INSPIRE_SPEED = 5; //!< 鼓舞の舞の加速の上限
    static constexpr auto DAZZLE_AFTERIMAGE_BONUS_PERCENT = 50; //!< 幻惑の舞で残像に惑わせる確率を上乗せする割合 (%)
    static constexpr auto DAZZLE_DEFLECT_PERCENT_PER_BEAT = 4; //!< 拍 1 あたりの幻惑の舞でボルト・ビームを逸らす確率 (%)

    static int calc_stage_cap(int floor_count, bool has_heavy_armor);
    static int calc_move_gain(const Pos2DVec &last_move, const Pos2DVec &move);
    static int calc_audience_bonus_percent(int audience);
    static int calc_ac_bonus(int beat, int audience, int level);
    static int calc_evaded_damage(int beat, int damage);
    static int calc_afterimage_chance(int beat, int monster_level, bool is_unique);
    static int calc_light_bonus(int beat);
    static int calc_footwork_blows(int level, int normal_blows);
    static int calc_lure_chance(int beat, int monster_level, bool is_unique);
    static int calc_bewilder_power(int beat, int level);
    static int calc_discern_range(int beat);
    static int calc_inspire_speed(int beat);
    static int calc_dazzled_afterimage_chance(int chance);
    static int calc_deflect_chance(int beat, int monster_level, bool is_unique);
};
