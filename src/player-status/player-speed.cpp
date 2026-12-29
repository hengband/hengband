/*!
 * @file player-speed.cpp
 * @brief プレイヤーの速度の計算
 */

#include "player-status/player-speed.h"
#include "inventory/inventory-slot-types.h"
#include "monster/monster-status.h"
#include "mutation/mutation-flag-types.h"
#include "object-enchant/tr-types.h"
#include "player-base/player-class.h"
#include "player-base/player-dancer.h"
#include "player-base/player-race.h"
#include "player-info/equipment-info.h"
#include "player-info/monk-data-type.h"
#include "player-info/race-info.h"
#include "player/attack-defense-types.h"
#include "player/digestion-processor.h"
#include "player/player-realm.h"
#include "player/player-skill.h"
#include "player/player-status-flags.h"
#include "player/player-status.h"
#include "realm/realm-hex-numbers.h"
#include "spell-realm/spells-hex.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "timed-effect/timed-effects.h"
#include "util/bit-flags-calculator.h"
#include <algorithm>
#include <limits>

/*!
 * @brief 所持品の重量による速度の増減分を計算する
 * @param weight 所持品の重量
 * @param limit 減速しない重量の上限
 * @return 速度値の増減分 (0以下)
 * @details 上限を超えた重量について、上限の1/5ごとに1減速する。
 * 大量に持つと減速の値が int16_t に収まらず、回り込んで加速になるので、
 * int で計算して int16_t の下限で抑える。
 * limit は5以上であること (呼び出し元は500以上を渡す)。
 */
int16_t calc_speed_bonus_by_weight(int weight, int limit)
{
    if (weight <= limit) {
        return 0;
    }

    const auto slowdown = (weight - limit) / (limit / 5);
    return static_cast<int16_t>(std::max(-slowdown, int{ std::numeric_limits<int16_t>::min() }));
}

PlayerSpeed::PlayerSpeed(PlayerType *player_ptr)
    : PlayerStatusBase(player_ptr)
{
}

/*!
 * @brief 速度 - 初期値、下限、上限
 */
void PlayerSpeed::set_locals()
{
    this->default_value = STANDARD_SPEED;
    this->min_value = STANDARD_SPEED - 99;
    this->max_value = STANDARD_SPEED + 99;
    this->tr_flag = TR_SPEED;
    this->tr_bad_flag = TR_SPEED;
}

/*!
 * @brief 速度計算 - 種族
 * @return 速度値の増減分
 */
int16_t PlayerSpeed::race_bonus()
{
    return PlayerRace(this->player_ptr).speed();
}

/*!
 * @brief 速度計算 - 職業
 * @return 速度値の増減分
 * @details
 * ** 忍者の装備が重ければ減算(-レベル/10)
 * ** 忍者の装備が適正ならば加算(+3)さらにクラッコン、妖精、いかさま以外なら加算(+レベル/10)
 * ** 錬気術師で装備が重くなくクラッコン、妖精、いかさま以外なら加算(+レベル/10)
 * ** 狂戦士なら加算(+3),レベル20/30/40/50ごとに+1
 */
int16_t PlayerSpeed::class_bonus()
{
    const auto player_level = PlayerLevel::get_instance().current();
    int16_t bonus = 0;
    PlayerClass pc(this->player_ptr);
    PlayerRace pr(this->player_ptr);
    auto has_speed = pr.equals(PlayerRaceType::KLACKON);
    has_speed |= pr.equals(PlayerRaceType::SPRITE);
    has_speed |= this->player_ptr->ppersonality == PERSONALITY_MUNCHKIN;
    if (pc.equals(PlayerClassType::NINJA)) {
        if (heavy_armor(this->player_ptr)) {
            bonus -= (player_level) / 10;
        } else if (pc.has_ninja_speed()) {
            bonus += 3;
            if (!has_speed) {
                bonus += (player_level) / 10;
            }
        }
    }

    if ((pc.equals(PlayerClassType::MONK) || pc.equals(PlayerClassType::FORCETRAINER)) && !heavy_armor(this->player_ptr)) {
        if (!has_speed) {
            bonus += (player_level) / 10;
        }
    }

    if (pc.equals(PlayerClassType::BERSERKER)) {
        bonus += 2;
        if (player_level > 29) {
            bonus++;
        }

        if (player_level > 39) {
            bonus++;
        }
        if (player_level > 44) {
            bonus++;
        }

        if (player_level > 49) {
            bonus++;
        }
    }

    bonus += static_cast<int16_t>(PlayerDancer(this->player_ptr).calc_speed_bonus());
    return bonus;
}

/*!
 * @brief 速度計算 - 性格
 * @return 速度値の増減分
 * @details
 * ** いかさまでクラッコン/妖精以外なら加算(+5+レベル/10)
 */
int16_t PlayerSpeed::personality_bonus()
{
    PlayerRace pr(this->player_ptr);
    if (this->player_ptr->ppersonality != PERSONALITY_MUNCHKIN) {
        return 0;
    }

    if (pr.equals(PlayerRaceType::KLACKON) || pr.equals(PlayerRaceType::SPRITE)) {
        return 0;
    }

    return PlayerLevel::get_instance().current() / 10 + 5;
}

/*!
 * @brief 速度計算 - 装備品特殊セット
 * @return 速度値の増減分
 * @details
 * ** 棘セット装備中ならば加算(+7)
 * ** アイシングデス-トゥインクル装備中ならば加算(+5)
 * ** アヌビス-チャリオッツ装備中ならば加算(+5)
 */
int16_t PlayerSpeed::special_weapon_set_value()
{
    int16_t bonus = 0;
    if (!has_melee_weapon(this->player_ptr, INVEN_MAIN_HAND) || !has_melee_weapon(this->player_ptr, INVEN_SUB_HAND)) {
        return bonus;
    }

    if (set_quick_and_tiny(this->player_ptr)) {
        bonus += 7;
    }

    if (set_icing_and_twinkle(this->player_ptr)) {
        bonus += 5;
    }

    if (set_anubis_and_chariot(this->player_ptr)) {
        bonus += 5;
    }

    return bonus;
}

/*!
 * @brief 速度計算 - 装備品
 * @return 速度値の増減分
 * @details
 * ** 装備品にTR_SPEEDがあれば加算(+pval+1
 * ** セットで加速増減があるものを計算
 */
int16_t PlayerSpeed::equipments_bonus()
{
    int16_t bonus = PlayerStatusBase::equipments_bonus();
    bonus += this->special_weapon_set_value();
    return bonus;
}

/*!
 * @brief 速度計算 - 一時的効果
 * @return 速度値の増減分
 * @details
 * ** 加速状態中なら加算(+10)
 * ** 減速状態中なら減算(-10)
 * ** 呪術「衝撃のクローク」で加算(+3)
 * ** 食い過ぎなら減算(-10)
 * ** 光速移動中は+999(最終的に+99になる)
 */
int16_t PlayerSpeed::time_effect_bonus()
{
    int16_t bonus = 0;
    if (is_fast(this->player_ptr)) {
        bonus += 10;
    }

    if (this->player_ptr->effects()->deceleration().is_active()) {
        bonus -= 10;
    }

    if (PlayerRealm(this->player_ptr).is_realm_hex()) {
        if (SpellHex(this->player_ptr).is_spelling_specific(HEX_SHOCK_CLOAK)) {
            bonus += 3;
        }
    }

    if (this->player_ptr->food >= PY_FOOD_MAX) {
        bonus -= 10;
    }

    if (this->player_ptr->lightspeed) {
        bonus += 999;
    }

    return bonus;
}

/*!
 * @brief 速度計算 - 型
 * @return 速度値の増減分
 * @details
 * ** 朱雀の構えなら加算(+10)
 */
int16_t PlayerSpeed::stance_bonus()
{
    int16_t bonus = 0;
    if (PlayerClass(player_ptr).monk_stance_is(MonkStanceType::SUZAKU)) {
        bonus += 10;
    }

    return bonus;
}

/*!
 * @brief 速度計算 - 変異
 * @return 速度値の増減分
 * @details
 * ** 変異MUT3_XTRA_FATなら減算(-2)
 * ** 変異MUT3_XTRA_LEGなら加算(+3)
 * ** 変異MUT3_SHORT_LEGなら減算(-3)
 */
int16_t PlayerSpeed::mutation_bonus()
{
    int16_t bonus = 0;
    const auto &muta = this->player_ptr->muta;
    if (muta.has(PlayerMutationType::XTRA_FAT)) {
        bonus -= 2;
    }

    if (muta.has(PlayerMutationType::XTRA_LEGS)) {
        bonus += 3;
    }

    if (muta.has(PlayerMutationType::SHORT_LEG)) {
        bonus -= 3;
    }

    return bonus;
}

/*!
 * @brief 速度計算 - 乗馬
 * @return 速度値の増減分
 * @details
 * * 騎乗中ならばモンスターの加速に準拠、ただし騎乗技能値とモンスターレベルによるキャップ処理あり
 */
int16_t PlayerSpeed::riding_bonus()
{
    const auto player_level = PlayerLevel::get_instance().current();
    const auto &monster = (this->player_ptr)->current_floor_ptr->m_list[this->player_ptr->riding];
    int16_t speed = monster.mspeed;
    int16_t bonus = 0;
    if (!this->player_ptr->riding) {
        return 0;
    }

    if (monster.mspeed > STANDARD_SPEED) {
        const auto skill_exp = this->player_ptr->skill_exp[PlayerSkillKindType::RIDING];
        bonus = (int16_t)((speed - STANDARD_SPEED) * (skill_exp * 3 + player_level * 160L - 10000L) / (22000L));
        if (bonus < 0) {
            bonus = 0;
        }
    } else {
        bonus = speed - STANDARD_SPEED;
    }

    bonus += (this->player_ptr->skill_exp[PlayerSkillKindType::RIDING] + player_level * 160L) / 3200;
    if (monster.has_timed_effect(MonsterTimedEffect::FAST)) {
        bonus += 10;
    }

    if (monster.has_timed_effect(MonsterTimedEffect::SLOW)) {
        bonus -= 10;
    }

    return bonus;
}

/*!
 * @brief 速度計算 - 重量
 * @return 速度値の増減分
 * @details
 * * 所持品の重量による減速処理。乗馬時は別計算。
 */
int16_t PlayerSpeed::inventory_weight_bonus()
{
    const auto weight = calc_inventory_weight(this->player_ptr);
    if (this->player_ptr->riding) {
        const auto &monster = this->player_ptr->current_floor_ptr->m_list[this->player_ptr->riding];
        const auto &monrace = monster.get_monrace();
        return calc_speed_bonus_by_weight(weight, 1500 + monrace.level * 25);
    }

    return calc_speed_bonus_by_weight(weight, calc_weight_limit(this->player_ptr));
}

/*!
 * @brief 速度計算 - ACTION
 * @return 速度値の増減分
 * @details
 * * 探索中なら減算(-10)
 */
int16_t PlayerSpeed::action_bonus()
{
    int16_t bonus = 0;
    if (this->player_ptr->action == ACTION_SEARCH) {
        bonus -= 10;
    }

    return bonus;
}

/*!
 * @brief 速度フラグ - 装備
 * @return 加速修正が0でない装備に対応したBIT_FLAG
 * @details
 * * セット二刀流は両手のフラグをONにする
 */
BIT_FLAGS PlayerSpeed::equipments_flags(tr_type check_flag)
{
    auto flags = PlayerStatusBase::equipments_flags(check_flag);
    if (this->special_weapon_set_value() != 0) {
        set_bits(flags, FLAG_CAUSE_INVEN_MAIN_HAND | FLAG_CAUSE_INVEN_SUB_HAND);
    }

    return flags;
}

/*!
 * @brief 速度計算 - 乗馬時の例外処理
 * @return 計算済の速度値
 * @details
 * * 非乗馬時 - ここまでの修正値合算をそのまま使用
 * * 乗馬時 - 乗馬の速度と重量減衰のみを計算
 */
int PlayerSpeed::set_exception_bonus(int value)
{
    if (!this->player_ptr->riding) {
        return value;
    }

    value = this->default_value;
    value += this->riding_bonus();
    value += this->inventory_weight_bonus();
    value += this->action_bonus();
    return value;
}
