/*!
 * @file slaying.cpp
 * @brief スレイとブランドによる打撃・投擲・射撃のダメージ倍率の計算
 */

#include "combat/slaying.h"
#include "artifact/fixed-art-types.h"
#include "mind/mind-samurai.h"
#include "monster-race/race-resistance-mask.h"
#include "monster/monster-info.h"
#include "player-base/player-class.h"
#include "player/attack-defense-types.h"
#include "specific-object/torch.h"
#include "spell-realm/spells-crusade.h"
#include "spell-realm/spells-death.h"
#include "spell-realm/spells-hex.h"
#include "system/deferred-update-requests.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "system/monster-entity.h"
#include "util/bit-flags-calculator.h"
#include <algorithm>
#include <array>

namespace {
//! 種族スレイのフラグと倍率 (/10倍)。種族を足したら武器匠の比較の表示 (market/building-craft-weapon.cpp) にも足す
struct SlayMultiplier {
    tr_type slay_flag;
    MonsterKindType affect_race_flag;
    MULTIPLY melee_mult; //!< 打撃・投擲の倍率
    MULTIPLY shot_mult; //!< 射撃の倍率

    constexpr MULTIPLY get(SlayingAttackType attack_type) const
    {
        return attack_type == SlayingAttackType::SHOT ? this->shot_mult : this->melee_mult;
    }
};

constexpr auto SLAY_MULTIPLIERS = std::to_array<SlayMultiplier>({
    { TR_SLAY_ANIMAL, MonsterKindType::ANIMAL, 25, 17 },
    { TR_KILL_ANIMAL, MonsterKindType::ANIMAL, 40, 27 },
    { TR_SLAY_EVIL, MonsterKindType::EVIL, 20, 15 },
    { TR_KILL_EVIL, MonsterKindType::EVIL, 35, 25 },
    { TR_SLAY_GOOD, MonsterKindType::GOOD, 20, 15 },
    { TR_KILL_GOOD, MonsterKindType::GOOD, 35, 25 },
    { TR_SLAY_HUMAN, MonsterKindType::HUMAN, 25, 17 },
    { TR_KILL_HUMAN, MonsterKindType::HUMAN, 40, 27 },
    { TR_SLAY_UNDEAD, MonsterKindType::UNDEAD, 30, 20 },
    { TR_KILL_UNDEAD, MonsterKindType::UNDEAD, 50, 30 },
    { TR_SLAY_DEMON, MonsterKindType::DEMON, 30, 20 },
    { TR_KILL_DEMON, MonsterKindType::DEMON, 50, 30 },
    { TR_SLAY_ORC, MonsterKindType::ORC, 30, 20 },
    { TR_KILL_ORC, MonsterKindType::ORC, 50, 30 },
    { TR_SLAY_TROLL, MonsterKindType::TROLL, 30, 20 },
    { TR_KILL_TROLL, MonsterKindType::TROLL, 50, 30 },
    { TR_SLAY_GIANT, MonsterKindType::GIANT, 30, 20 },
    { TR_KILL_GIANT, MonsterKindType::GIANT, 50, 30 },
    { TR_SLAY_DRAGON, MonsterKindType::DRAGON, 30, 20 },
    { TR_KILL_DRAGON, MonsterKindType::DRAGON, 50, 30 },
});
}

/*!
 * @brief プレイヤー攻撃の種族スレイング倍率計算
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param mult 算出前の基本倍率(/10倍)
 * @param flags スレイフラグ配列
 * @param m_ptr 目標モンスターの構造体参照ポインタ
 * @param attack_type 倍率を打撃・投擲と射撃のどちらのものにするか
 * @return スレイング加味後の倍率(/10倍)
 */
MULTIPLY mult_slaying(PlayerType *player_ptr, MULTIPLY mult, const TrFlags &flags, const MonsterEntity &monster, SlayingAttackType attack_type)
{
    const auto &monrace = monster.get_monrace();
    auto &record = monster.get_record();
    for (const auto &slay : SLAY_MULTIPLIERS) {
        if (flags.has_not(slay.slay_flag) || monrace.kind_flags.has_not(slay.affect_race_flag)) {
            continue;
        }

        if (is_original_ap_and_seen(player_ptr, monster)) {
            record.learn_creature_kind(slay.affect_race_flag);
        }

        mult = std::max(mult, slay.get(attack_type));
    }

    return mult;
}

/*!
 * @brief プレイヤー攻撃の属性スレイング倍率計算
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param mult 算出前の基本倍率(/10倍)
 * @param flags スレイフラグ配列
 * @param m_ptr 目標モンスターの構造体参照ポインタ
 * @param attack_type 倍率を打撃・投擲と射撃のどちらのものにするか
 * @return スレイング加味後の倍率(/10倍)
 */
MULTIPLY mult_brand(PlayerType *player_ptr, MULTIPLY mult, const TrFlags &flags, const MonsterEntity &monster, SlayingAttackType attack_type)
{
    const auto brand_mult = get_brand_multiplier(attack_type);
    const auto hurt_mult = get_hurt_brand_multiplier(attack_type);
    static const struct brand_table_t {
        tr_type brand_flag;
        EnumClassFlagGroup<MonsterResistanceType> resist_mask;
        MonsterResistanceType hurt_flag;
    } brand_table[] = {
        { TR_BRAND_ACID, RFR_EFF_IM_ACID_MASK, MonsterResistanceType::MAX },
        { TR_BRAND_ELEC, RFR_EFF_IM_ELEC_MASK, MonsterResistanceType::MAX },
        { TR_BRAND_FIRE, RFR_EFF_IM_FIRE_MASK, MonsterResistanceType::HURT_FIRE },
        { TR_BRAND_COLD, RFR_EFF_IM_COLD_MASK, MonsterResistanceType::HURT_COLD },
        { TR_BRAND_POIS, RFR_EFF_IM_POISON_MASK, MonsterResistanceType::MAX },
    };

    const auto &monrace = monster.get_monrace();
    auto &record = monster.get_record();
    for (size_t i = 0; i < sizeof(brand_table) / sizeof(brand_table[0]); ++i) {
        const struct brand_table_t *p = &brand_table[i];

        if (flags.has_not(p->brand_flag)) {
            continue;
        }

        /* Notice immunity */
        if (monrace.resistance_flags.has_any_of(p->resist_mask)) {
            if (is_original_ap_and_seen(player_ptr, monster)) {
                record.learn_resistances(monrace.resistance_flags & p->resist_mask);
            }

            continue;
        }

        /* Otherwise, take the damage */
        if (monrace.resistance_flags.has(p->hurt_flag)) {
            if (is_original_ap_and_seen(player_ptr, monster)) {
                record.learn_resistance(p->hurt_flag);
            }

            mult = std::max(mult, hurt_mult);
            continue;
        }

        mult = std::max(mult, brand_mult);
    }

    return mult;
}

/*!
 * @brief 武器のフラグのうち、指定した種族に効く種族スレイの倍率を返す
 * @param flags スレイフラグ配列
 * @param kind 種族
 * @param attack_type 倍率を打撃・投擲と射撃のどちらのものにするか
 * @return その種族に効くスレイ (TR_SLAY_* と TR_KILL_*) のうち最大の倍率(/10倍)。効くスレイが無ければ nullopt
 */
tl::optional<MULTIPLY> get_slay_multiplier(const TrFlags &flags, MonsterKindType kind, SlayingAttackType attack_type)
{
    tl::optional<MULTIPLY> mult;
    for (const auto &slay : SLAY_MULTIPLIERS) {
        if ((slay.affect_race_flag != kind) || flags.has_not(slay.slay_flag)) {
            continue;
        }

        mult = std::max(mult.value_or(MULTIPLY{ 0 }), slay.get(attack_type));
    }

    return mult;
}

/*!
 * @brief 属性ブランドの倍率 (弱点を突かないとき) を返す
 * @param attack_type 倍率を打撃・投擲と射撃のどちらのものにするか
 * @return 倍率(/10倍)
 */
MULTIPLY get_brand_multiplier(SlayingAttackType attack_type)
{
    return (attack_type == SlayingAttackType::SHOT) ? MULTIPLY{ 17 } : MULTIPLY{ 25 };
}

/*!
 * @brief 属性ブランドでモンスターの弱点 (HURT_FIRE など) を突いたときの倍率を返す
 * @param attack_type 倍率を打撃・投擲と射撃のどちらのものにするか
 * @return 倍率(/10倍)
 */
MULTIPLY get_hurt_brand_multiplier(SlayingAttackType attack_type)
{
    return (attack_type == SlayingAttackType::SHOT) ? MULTIPLY{ 25 } : MULTIPLY{ 50 };
}

/*!
 * @brief ダメージにスレイ要素を加える総合処理ルーチン /
 * Extract the "total damage" from a given object hitting a given monster.
 * @param o_ptr 使用武器オブジェクトの構造体参照ポインタ
 * @param tdam 現在算出途中のダメージ値
 * @param m_ptr 目標モンスターの構造体参照ポインタ
 * @param mode 剣術のID
 * @param thrown 投擲処理ならばTRUEを指定する
 * @return 総合的なスレイを加味したダメージ値
 * @note
 * Note that "flasks of oil" do NOT do fire damage, although they\n
 * certainly could be made to do so.  XXX XXX\n
 *\n
 * Note that most brands and slays are x3, except Slay Animal (x2),\n
 * Slay Evil (x2), and Kill dragon (x5).\n
 */
int calc_attack_damage_with_slay(PlayerType *player_ptr, ItemEntity *o_ptr, int tdam, const MonsterEntity &monster, combat_options mode, bool thrown)
{
    auto flags = o_ptr->get_flags();
    torch_flags(o_ptr, flags); /* torches has secret flags */

    if (!thrown) {
        if (player_ptr->special_attack & (ATTACK_ACID)) {
            flags.set(TR_BRAND_ACID);
        }
        if (player_ptr->special_attack & (ATTACK_COLD)) {
            flags.set(TR_BRAND_COLD);
        }
        if (player_ptr->special_attack & (ATTACK_ELEC)) {
            flags.set(TR_BRAND_ELEC);
        }
        if (player_ptr->special_attack & (ATTACK_FIRE)) {
            flags.set(TR_BRAND_FIRE);
        }
        if (player_ptr->special_attack & (ATTACK_POIS)) {
            flags.set(TR_BRAND_POIS);
        }
    }

    if (SpellHex(player_ptr).is_spelling_specific(HEX_RUNESWORD)) {
        flags.set(TR_SLAY_GOOD);
    }

    if (has_slay_demon_from_exorcism(player_ptr)) {
        flags.set(TR_SLAY_DEMON);
    }
    if (has_kill_demon_from_exorcism(player_ptr)) {
        flags.set(TR_KILL_DEMON);
    }
    if (has_slay_undead_from_exorcism(player_ptr)) {
        flags.set(TR_SLAY_UNDEAD);
    }
    if (has_kill_undead_from_exorcism(player_ptr)) {
        flags.set(TR_KILL_UNDEAD);
    }

    MULTIPLY mult = 10;
    switch (o_ptr->bi_key.tval()) {
    case ItemKindType::NONE:
    case ItemKindType::SHOT:
    case ItemKindType::ARROW:
    case ItemKindType::BOLT:
    case ItemKindType::HAFTED:
    case ItemKindType::POLEARM:
    case ItemKindType::SWORD:
    case ItemKindType::DIGGING:
    case ItemKindType::LITE: {
        mult = mult_slaying(player_ptr, mult, flags, monster, SlayingAttackType::MELEE);

        // 生命のあるモンスターには種族フラグが無いので、種族スレイの表とは別に倍率を比べる
        if ((player_ptr->tim_reaper_hand > 0) && monster.has_living_flag()) {
            mult = std::max(mult, DeathRealmEffect::get_reaper_hand_multiplier(PlayerLevel::get_instance().current()));
        }

        mult = mult_brand(player_ptr, mult, flags, monster, SlayingAttackType::MELEE);

        PlayerClass pc(player_ptr);
        if (pc.equals(PlayerClassType::SAMURAI)) {
            mult = mult_hissatsu(player_ptr, mult, flags, monster, mode);
        }

        if (!pc.equals(PlayerClassType::SAMURAI) && (flags.has(TR_FORCE_WEAPON)) && (player_ptr->csp > (o_ptr->damage_dice.maxroll() / 5))) {
            player_ptr->csp -= (1 + (o_ptr->damage_dice.maxroll() / 5));
            DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::MP);
            mult = mult * 3 / 2 + 20;
        }

        if ((o_ptr->is_specific_artifact(FixedArtifactId::NOTHUNG)) && (monster.r_idx == MonraceId::FAFNER)) {
            mult = 150;
        }

        /* 素手攻撃はスレイによる強化を半減させる */
        if (o_ptr->bi_key.tval() == ItemKindType::NONE) {
            mult = (mult - 10) / 2 + 10;
        }
        break;
    }

    default:
        break;
    }

    if (mult > 150) {
        mult = 150;
    }
    return tdam * mult / 10;
}

AttributeFlags melee_attribute(PlayerType *player_ptr, ItemEntity *o_ptr, combat_options mode)
{
    AttributeFlags attribute_flags{};
    attribute_flags.set(AttributeType::PLAYER_MELEE);

    if (PlayerClass(player_ptr).equals(PlayerClassType::SAMURAI)) {
        static const struct samurai_convert_table_t {
            combat_options hissatsu_type;
            AttributeType attribute;
        } samurai_convert_table[] = {
            { HISSATSU_FIRE, AttributeType::FIRE },
            { HISSATSU_COLD, AttributeType::COLD },
            { HISSATSU_ELEC, AttributeType::ELEC },
            { HISSATSU_POISON, AttributeType::POIS },
            { HISSATSU_HAGAN, AttributeType::KILL_WALL },
        };

        for (size_t i = 0; i < sizeof(samurai_convert_table) / sizeof(samurai_convert_table[0]); ++i) {
            const struct samurai_convert_table_t *p = &samurai_convert_table[i];

            if (mode == p->hissatsu_type) {
                attribute_flags.set(p->attribute);
            }
        }
    }

    auto flags = o_ptr->get_flags();

    if (player_ptr->special_attack & (ATTACK_ACID)) {
        flags.set(TR_BRAND_ACID);
    }
    if (player_ptr->special_attack & (ATTACK_COLD)) {
        flags.set(TR_BRAND_COLD);
    }
    if (player_ptr->special_attack & (ATTACK_ELEC)) {
        flags.set(TR_BRAND_ELEC);
    }
    if (player_ptr->special_attack & (ATTACK_FIRE)) {
        flags.set(TR_BRAND_FIRE);
    }
    if (player_ptr->special_attack & (ATTACK_POIS)) {
        flags.set(TR_BRAND_POIS);
    }

    if (SpellHex(player_ptr).is_spelling_specific(HEX_RUNESWORD)) {
        flags.set(TR_SLAY_GOOD);
    }

    static const struct brand_convert_table_t {
        tr_type brand_type;
        AttributeType attribute;
    } brand_convert_table[] = {
        { TR_BRAND_ACID, AttributeType::ACID },
        { TR_BRAND_FIRE, AttributeType::FIRE },
        { TR_BRAND_ELEC, AttributeType::ELEC },
        { TR_BRAND_COLD, AttributeType::COLD },
        { TR_BRAND_POIS, AttributeType::POIS },
        { TR_SLAY_GOOD, AttributeType::HELL_FIRE },
        { TR_KILL_GOOD, AttributeType::HELL_FIRE },
        { TR_SLAY_EVIL, AttributeType::HOLY_FIRE },
        { TR_KILL_EVIL, AttributeType::HOLY_FIRE },
    };

    for (size_t i = 0; i < sizeof(brand_convert_table) / sizeof(brand_convert_table[0]); ++i) {
        const struct brand_convert_table_t *p = &brand_convert_table[i];

        if (flags.has(p->brand_type)) {
            attribute_flags.set(p->attribute);
        }
    }

    if ((flags.has(TR_FORCE_WEAPON)) && (player_ptr->csp > (o_ptr->damage_dice.maxroll() / 5))) {
        attribute_flags.set(AttributeType::MANA);
    }

    return attribute_flags;
}
