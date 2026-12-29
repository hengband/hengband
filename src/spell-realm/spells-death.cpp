/*!
 * @file spells-death.cpp
 * @brief 暗黒領域の時限効果と呪文の威力、呪文の処理の実装
 */

#include "spell-realm/spells-death.h"
#include "monster-floor/monster-summon.h"
#include "monster-floor/place-monster-types.h"
#include "spell-kind/spells-detection.h"
#include "spell-kind/spells-floor.h"
#include "spell/spells-util.h"
#include "status/bad-status-setter.h"
#include "status/element-resistance.h"
#include "status/sight-setter.h"
#include "status/temporary-resistance.h"
#include "status/timed-effect-setter.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/player-type-definition.h"
#include "term/z-rand.h"
#include "view/display-messages.h"
#include <algorithm>
#include <array>
#include <limits>

namespace {
//! 死神の手の特効が強まるレベル (破邪の悪魔祓いと同じ)
constexpr auto REAPER_HAND_STRONG_LEVEL = 45;

//! 死の言魂が、モンスターの失ったHPを回復へ換えるときの除数
constexpr auto NETHER_WAVE_HEAL_DIVISOR = 666;

//! 不死者の精神に、エルドリッチホラーへの耐性が加わるレベル
constexpr auto HORROR_RESISTANCE_LEVEL = 25;

//! 不死者の目に、透明視認が加わるレベル
constexpr auto SEE_INVISIBLE_LEVEL = 20;

//! 不死者の衣に、毒への耐性が加わるレベル
constexpr auto POISON_RESISTANCE_LEVEL = 25;

//! 不死者の衣に、地獄への耐性が加わるレベル
constexpr auto NETHER_RESISTANCE_LEVEL = 30;

//! 抹殺の系統の威力が 2 倍になる、得意さの段階の下限 (メイジの段階)
constexpr auto GENOCIDE_SPECIALIST_APTITUDE = 0;

//! 骨の召喚で現れるスケルトン。群れを作らない下級のものに限る
constexpr std::array BONE_MONRACES{ MonraceId::SKELETON_KOBOLD, MonraceId::SKELETON_ORC, MonraceId::SKELETON_HUMAN };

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

/*!
 * @brief 暗黒の霧のダメージを求める
 * @param level プレイヤーのレベル
 * @return ダメージ
 */
int DeathSpellPower::get_dark_mist_damage(int level)
{
    return 10 + level / 2;
}

/*!
 * @brief 骨の召喚で呼ぶスケルトンの数を求める
 * @param level プレイヤーのレベル
 * @return スケルトンの数
 * @details 階の深さでは変わらない
 */
int DeathSpellPower::get_bone_count(int level)
{
    return 3 + level / 10;
}

/*!
 * @brief 闇の掌握のダメージを求める
 * @param level プレイヤーのレベル
 * @return ダメージ
 */
int DeathSpellPower::get_dark_grasp_damage(int level)
{
    return level * 5;
}

/*!
 * @brief 霊魂焼却のダメージを求める
 * @param level プレイヤーのレベル
 * @return ダメージ
 * @details 破邪の太陽降下と同じ式である
 */
int DeathSpellPower::get_soul_incineration_damage(int level)
{
    return 100 + level * 2;
}

/*!
 * @brief 死の息吹のダメージを求める
 * @param current_hp プレイヤーの現在のHP
 * @return ダメージ
 * @details 不滅モードでは現在のHPが負になるので、0 を下限にする
 */
int DeathSpellPower::get_death_breath_damage(int current_hp)
{
    return std::max(current_hp, 0);
}

/*!
 * @brief モンスター消滅・抹殺・周辺抹殺の威力を求める
 * @param level プレイヤーのレベル
 * @param aptitude 職業の、暗黒領域の得意さの段階。段階の無い職業は値なし
 * @return 威力。モンスターのレベルがこの値未満の乱数を上回ると抵抗される
 * @details 段階がメイジ以上の職業は威力が 2 倍になる。モンスターのレベルが 2 倍にする前の威力以下なら、レベルで抵抗される確率は半分になる
 */
int DeathSpellPower::get_genocide_power(int level, tl::optional<int> aptitude)
{
    const auto power = level + 50;
    const auto is_specialist = aptitude && (*aptitude >= GENOCIDE_SPECIALIST_APTITUDE);
    return is_specialist ? power * 2 : power;
}

/*!
 * @brief 不死者の精神が、エルドリッチホラーへの耐性も与えるかを返す
 * @param level プレイヤーのレベル
 * @return 与えるなら true
 */
bool DeathSpellExtraEffect::has_horror_resistance(int level)
{
    return level >= HORROR_RESISTANCE_LEVEL;
}

/*!
 * @brief 不死者の目が、透明視認も与えるかを返す
 * @param level プレイヤーのレベル
 * @return 与えるなら true
 */
bool DeathSpellExtraEffect::has_see_invisible(int level)
{
    return level >= SEE_INVISIBLE_LEVEL;
}

/*!
 * @brief 不死者の衣が、毒への耐性も与えるかを返す
 * @param level プレイヤーのレベル
 * @return 与えるなら true
 */
bool DeathSpellExtraEffect::has_poison_resistance(int level)
{
    return level >= POISON_RESISTANCE_LEVEL;
}

/*!
 * @brief 不死者の衣が、地獄への耐性も与えるかを返す
 * @param level プレイヤーのレベル
 * @return 与えるなら true
 */
bool DeathSpellExtraEffect::has_nether_resistance(int level)
{
    return level >= NETHER_RESISTANCE_LEVEL;
}

/*!
 * @brief 不死者の精神を唱える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param duration 継続時間
 * @details 恐怖を取り除き、恐怖への耐性を得る。レベルが足りていれば、同じ長さでエルドリッチホラーへの耐性も得る
 */
void DeathSpellCaster::cast_undead_mind(PlayerType *player_ptr, int duration)
{
    (void)BadStatusSetter(player_ptr).set_fear(0);
    (void)set_tim_res_fear(player_ptr, to_duration(duration), false);
    if (DeathSpellExtraEffect::has_horror_resistance(PlayerLevel::get_instance().current())) {
        (void)DeathRealmEffect::set_horror_resistance(player_ptr, duration, false);
    }
}

/*!
 * @brief 不死者の目を唱える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param duration 継続時間
 * @details 暗視を得る。レベルが足りていれば、同じ長さで透明視認も得る
 */
void DeathSpellCaster::cast_undead_eyes(PlayerType *player_ptr, int duration)
{
    (void)DeathRealmEffect::set_night_sight(player_ptr, duration, false);
    if (DeathSpellExtraEffect::has_see_invisible(PlayerLevel::get_instance().current())) {
        (void)set_tim_invis(player_ptr, to_duration(duration), false);
    }
}

/*!
 * @brief 不死者の衣を唱える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param duration 継続時間
 * @details 冷気への耐性を得る。レベルが足りていれば、同じ長さで毒と地獄への耐性も得る
 */
void DeathSpellCaster::cast_undead_shroud(PlayerType *player_ptr, int duration)
{
    (void)set_oppose_cold(player_ptr, to_duration(duration), false);
    const auto player_level = PlayerLevel::get_instance().current();
    if (DeathSpellExtraEffect::has_poison_resistance(player_level)) {
        (void)set_oppose_pois(player_ptr, to_duration(duration), false);
    }

    if (DeathSpellExtraEffect::has_nether_resistance(player_level)) {
        (void)set_tim_res_nether(player_ptr, to_duration(duration), false);
    }
}

/*!
 * @brief 骨の召喚を唱える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 下級のスケルトンは群れを作らないので、1 体ずつ種類を選んで配下として置く
 */
void DeathSpellCaster::summon_bones(PlayerType *player_ptr)
{
    const auto count = DeathSpellPower::get_bone_count(PlayerLevel::get_instance().current());
    auto has_summoned = false;
    for (auto i = 0; i < count; i++) {
        const auto monrace_id = rand_choice(BONE_MONRACES);
        if (summon_named_creature(player_ptr, 0, player_ptr->y, player_ptr->x, monrace_id, PM_FORCE_PET)) {
            has_summoned = true;
        }
    }

    if (has_summoned) {
        msg_print(_("骨があなたに仕えるため土から甦った！", "Bones rise from the ground to serve you!"));
        return;
    }

    msg_print(_("スケルトンは現れなかった。", "No skeletons arrive."));
}

/*!
 * @brief 無生物感知を唱える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 周辺の地形と、全感知から生命のあるモンスターを除いたものを感知する
 */
void DeathSpellCaster::detect_nonliving(PlayerType *player_ptr)
{
    map_area(player_ptr, DETECT_RAD_MAP);
    (void)detect_traps(player_ptr, DETECT_RAD_DEFAULT, true);
    (void)detect_doors(player_ptr, DETECT_RAD_DEFAULT);
    (void)detect_stairs(player_ptr, DETECT_RAD_DEFAULT);
    (void)detect_objects_gold(player_ptr, DETECT_RAD_DEFAULT);
    (void)detect_objects_normal(player_ptr, DETECT_RAD_DEFAULT);
    (void)detect_monsters_nonliving(player_ptr, DETECT_RAD_DEFAULT);
}
