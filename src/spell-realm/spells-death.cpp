/*!
 * @file spells-death.cpp
 * @brief 暗黒領域の時限効果と呪文の威力の実装
 */

#include "spell-realm/spells-death.h"
#include "status/timed-effect-setter.h"
#include "system/player-type-definition.h"
#include <algorithm>
#include <limits>

namespace {
//! 死神の手の特効が強まるレベル (破邪の悪魔祓いと同じ)
constexpr auto REAPER_HAND_STRONG_LEVEL = 45;

//! 死の言魂が、モンスターの失ったHPを回復へ換えるときの除数
constexpr auto NETHER_WAVE_HEAL_DIVISOR = 666;

/*!
 * @brief 継続時間を、時限効果のフィールドの型に収める
 * @param v 継続時間
 * @return フィールドの型に収めた継続時間
 */
short to_duration(int v)
{
    constexpr int max_duration = std::numeric_limits<short>::max();
    return static_cast<short>(std::clamp(v, 0, max_duration));
}
}

/*!
 * @brief 時限の暗視の継続時間をセットする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param v 継続時間
 * @param do_dec 効果が続いているときに、今より短い継続時間でも上書きするか
 * @return 効果が始まったか終わったことを伝えたら true
 * @details 視界の計算し直しは、能力の再計算で暗視の有無が変わったときに求める
 */
bool DeathRealmEffect::set_night_sight(PlayerType *player_ptr, int v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("暗闇を見通せるようになった。", "You can see in the dark."),
        .end_message = _("暗闇を見通せなくなった。", "You can no longer see in the dark."),
    };
    return set_timed_effect(player_ptr, player_ptr->tim_night_sight, to_duration(v), do_dec, setting);
}

/*!
 * @brief 時限のエルドリッチホラーへの耐性の継続時間をセットする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param v 継続時間
 * @param do_dec 効果が続いているときに、今より短い継続時間でも上書きするか
 * @return 効果が始まったか終わったことを伝えたら true
 */
bool DeathRealmEffect::set_horror_resistance(PlayerType *player_ptr, int v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("精神が死者のように静まった。", "Your mind becomes as calm as the dead."),
        .end_message = _("精神の静けさが失われた。", "Your mind is no longer as calm as the dead."),
    };
    return set_timed_effect(player_ptr, player_ptr->tim_res_horror, to_duration(v), do_dec, setting);
}

/*!
 * @brief 時限の暗黒のオーラの継続時間をセットする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param v 継続時間
 * @param do_dec 効果が続いているときに、今より短い継続時間でも上書きするか
 * @return 効果が始まったか終わったことを伝えたら true
 */
bool DeathRealmEffect::set_dark_aura(PlayerType *player_ptr, int v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("体が暗黒のオーラで覆われた。", "You are enveloped by a dark aura!"),
        .end_message = _("暗黒のオーラが消えた。", "The dark aura disappeared."),
    };
    return set_timed_effect(player_ptr, player_ptr->tim_sh_dark, to_duration(v), do_dec, setting);
}

/*!
 * @brief 時限の死神の手の継続時間をセットする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param v 継続時間
 * @param do_dec 効果が続いているときに、今より短い継続時間でも上書きするか
 * @return 効果が始まったか終わったことを伝えたら true
 */
bool DeathRealmEffect::set_reaper_hand(PlayerType *player_ptr, int v, bool do_dec)
{
    static constexpr TimedEffectSetting setting{
        .start_message = _("手に死神の力が宿った。", "The power of the Reaper fills your hands!"),
        .end_message = _("死神の力が消えた。", "The power of the Reaper has left your hands."),
    };
    return set_timed_effect(player_ptr, player_ptr->tim_reaper_hand, to_duration(v), do_dec, setting);
}

/*!
 * @brief 暗黒のオーラが打撃 1 回につき返すダメージのダイスを返す
 * @param level プレイヤーのレベル
 * @return ダイス。10 レベルごとに 1 個増える
 */
Dice DeathRealmEffect::get_dark_aura_dice(int level)
{
    return Dice(2 + level / 10, 6);
}

/*!
 * @brief 死神の手が生命のあるモンスターへ与える特効の倍率を返す
 * @param level プレイヤーのレベル
 * @return 倍率(/10倍)
 */
short DeathRealmEffect::get_reaper_hand_multiplier(int level)
{
    return level < REAPER_HAND_STRONG_LEVEL ? short{ 15 } : short{ 20 };
}

/*!
 * @brief 暗黒の矢のダメージのダイスを求める
 * @param level プレイヤーのレベル
 * @return ダメージのダイス
 */
Dice DeathSpellPower::get_dark_bolt_dice(int level)
{
    return Dice(8 + (level - 5) / 4, 8);
}

/*!
 * @brief 吸血の矢のダメージを求める
 * @param level プレイヤーのレベル
 * @return ダメージ
 */
int DeathSpellPower::get_vampiric_bolt_damage(int level)
{
    return level * 2;
}

/*!
 * @brief 死の言魂のダメージのダイスを求める
 * @param level プレイヤーのレベル
 * @return ダメージのダイス
 */
Dice DeathSpellPower::get_nether_wave_dice(int level)
{
    return Dice(1, level * 6);
}

/*!
 * @brief 死の言魂で回復するHPを求める
 * @param lost_hp 視界内のモンスターが失ったHPの合計
 * @param level プレイヤーのレベル
 * @return 回復するHP
 */
int DeathSpellPower::calc_nether_wave_heal(int lost_hp, int level)
{
    return lost_hp * level / NETHER_WAVE_HEAL_DIVISOR;
}

/*!
 * @brief 暗黒の嵐のダメージの固定値を求める
 * @param level プレイヤーのレベル
 * @return ダメージの固定値
 * @details 青魔法の暗黒の嵐と同じ式で、モンスターのレベルの代わりにプレイヤーのレベルの2倍を使う
 */
int DeathSpellPower::get_darkness_storm_base(int level)
{
    return 50 + level * 8;
}

/*!
 * @brief 暗黒の嵐のダメージのダイスを求める
 * @return ダメージのダイス
 */
Dice DeathSpellPower::get_darkness_storm_dice()
{
    return Dice(10, 10);
}
