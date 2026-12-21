/*!
 * @file snatcher-body.cpp
 * @date 2026/12/20
 * @brief 憑依術師の身体 (モンスター種族) が持つ性質の実装
 */

#include "mind/snatcher-body.h"
#include "inventory/inventory-slot-types.h"
#include "monster-race/monster-aura-types.h"
#include "monster-race/race-ability-flags.h"
#include "monster-race/race-behavior-flags.h"
#include "monster-race/race-brightness-flags.h"
#include "monster-race/race-feature-flags.h"
#include "monster-race/race-flags-resistance.h"
#include "monster-race/race-kind-flags.h"
#include "monster-race/race-misc-flags.h"
#include "object-enchant/tr-types.h"
#include "system/monrace/monrace-definition.h"
#include <algorithm>
#include <string_view>

namespace {

/*! 憑依先のシンボル文字ごとの装備可否 */
struct SnatcherWieldTable {
    char symbol;
    std::array<bool, INVEN_TOTAL - INVEN_MAIN_HAND> can_wield;
};

/*! 憑依先のシンボル文字ごとの装備可否 (武器 盾 弓 左指 右指 首 光源 鎧 上着 兜 手 靴の順) */
constexpr SnatcherWieldTable SNATCHER_WIELD_TABLE[] = {
    { 'b', { 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0 } },
    { 'd', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'f', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'g', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'h', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'k', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'n', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0 } },
    { 'o', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'p', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'q', { 0, 0, 0, 1, 1, 0, 1, 0, 0, 0, 0, 0 } },
    { 'r', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 's', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 't', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'u', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'y', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'z', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'A', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1 } },
    { 'B', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'C', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'D', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'H', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
    { 'L', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'M', { 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0 } },
    { 'O', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'P', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'R', { 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0 } },
    { 'T', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'U', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1 } },
    { 'V', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'W', { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } },
    { 'X', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'Y', { 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0 } },
    { 'Z', { 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0 } },
};

/*! 憑依先のシンボル文字ごとの能力補正 */
constexpr SnatcherSymbolBonus SNATCHER_SYMBOL_BONUS_TABLE[] = {
    { 'b', { -4, -2, -2, 2, -2, -1 }, -20, 0, 0, 8, 0, 30, -10, -20, 9, 0 },
    { 'd', { 4, -2, -3, 4, 4, -1 }, -8, 0, 5, -1, 0, 0, 15, -10, 5, 8 },
    { 'e', { -2, 2, -4, -2, -2, -4 }, -20, 0, 15, 5, 20, 10, -20, -20, 7, 2 },
    { 'f', { 1, -2, -2, 3, 2, 2 }, -5, 0, 0, 4, 20, 10, 15, -20, 7, 2 },
    { 'g', { 4, -5, -5, -2, 4, -2 }, -5, -5, 6, -3, -1, 0, 20, 0, 0, 5 },
    { 'h', { -1, 1, 1, 1, -1, 2 }, 5, 6, 4, 1, 8, 2, -5, 10, 2, 0 },
    { 'k', { -1, -1, -1, 2, 1, -1 }, -2, -3, -1, -1, 1, -2, 10, -8, 1, 0 },
    { 'n', { 2, 0, 1, 2, 3, -1 }, 0, 3, 5, 0, 0, 2, 10, 0, 2, 2 },
    { 'o', { 2, -2, -1, 1, 2, -2 }, -1, -2, -1, -1, 0, -3, 12, -5, 3, 0 },
    { 'p', { 0, 0, 0, 0, 0, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 'q', { 4, -3, -3, 4, 4, -1 }, -10, 0, 0, 0, 0, 0, 15, 0, 2, 3 },
    { 'r', { -2, -1, -1, 2, -2, -2 }, 2, -3, -3, 2, 5, 5, 0, 0, 5, 0 },
    { 's', { 0, 0, 0, 0, 0, -5 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 't', { -1, -1, -1, -1, -1, -1 }, -1, -1, -1, -1, -1, -1, -5, -5, 0, -1 },
    { 'u', { 0, 2, -1, 2, 1, -2 }, -3, 2, -1, 0, -1, 0, 5, 0, 3, 3 },
    { 'y', { -4, 1, 1, 2, -2, -4 }, 2, 4, 6, 2, 5, 5, -5, -5, 3, -2 },
    { 'z', { 0, 0, 0, 0, 0, -5 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 'A', { 2, 2, 4, 2, 2, 4 }, 0, 12, 8, 2, 2, 1, 10, 10, 5, 0 },
    { 'B', { 1, -1, -1, 1, 2, 0 }, -20, 3, 5, 3, 0, 15, 10, -20, 7, 2 },
    { 'C', { 2, -2, -2, 4, 4, 0 }, -8, 0, 0, 3, 10, 15, 20, -20, 7, 2 },
    { 'D', { 8, -1, -2, 8, 8, -2 }, -10, 5, 10, -2, 0, 5, 30, -10, 5, 10 },
    { 'H', { 4, -2, -1, -2, 4, -3 }, -8, -5, 5, 1, 0, 5, 20, -10, 3, 3 },
    { 'J', { 0, -2, -2, 0, 0, -3 }, -8, 0, 5, 3, 0, 5, 5, 0, 5, 0 },
    { 'L', { -3, 4, -2, 1, -2, -2 }, 0, 10, 10, 2, 2, 0, -8, 0, 0, -1 },
    { 'M', { 6, -4, -3, -2, 6, -5 }, -8, -5, 0, -2, 10, 10, 25, -10, 3, 8 },
    { 'O', { 3, -2, -1, -1, 2, -2 }, -3, -3, -3, -2, -1, -5, 20, 0, 3, 3 },
    { 'P', { 4, -2, -2, -2, 3, -3 }, -5, -5, -5, -3, -1, -5, 25, 5, 3, 5 },
    { 'R', { 2, -3, -3, -2, 2, -3 }, -8, -8, -8, 0, -1, -5, 25, -10, 3, 0 },
    { 'T', { 5, -4, -2, -3, 4, -5 }, -5, -8, -8, -5, -1, -5, 20, -10, 3, 5 },
    { 'U', { 2, 2, -5, 2, 4, -5 }, -3, 12, 15, -2, 1, -2, 20, 0, 3, 5 },
    { 'V', { 3, 3, -2, -1, 1, 2 }, 4, 8, 6, 4, 1, -2, 5, 0, 5, 0 },
    { 'W', { -1, 3, 0, 1, 2, 0 }, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0 },
    { 'X', { 4, -2, -2, -2, 4, -2 }, -8, -3, 8, 0, 0, 0, 15, -10, 3, 3 },
    { 'Y', { 3, -1, -1, 0, 2, -1 }, -3, -1, -2, -1, 0, 0, 10, -5, 3, 2 },
    { 'Z', { 2, -2, -2, 2, 4, 0 }, -8, 0, 10, 3, 10, 15, 20, -20, 7, 5 },
};

/*! どの身体でも超えられない、レベルの上限 */
constexpr auto MAX_LEVEL_LIMIT = 50;

/*! 身体のレベルに足す、レベルの上限の余裕 */
constexpr auto MAX_LEVEL_MARGIN = 10;
}

SnatcherBody::SnatcherBody(const MonraceDefinition &monrace)
    : monrace(monrace)
{
}

/*!
 * @brief 身体の元になったモンスター種族を返す
 */
const MonraceDefinition &SnatcherBody::get_monrace() const
{
    return this->monrace;
}

/*!
 * @brief 指定した装備スロットに装備できるかを返す
 * @param slot 装備スロット
 */
bool SnatcherBody::can_wield(int slot) const
{
    if (slot == INVEN_LITE) {
        return true;
    }

    if ((slot < INVEN_MAIN_HAND) || (slot >= INVEN_TOTAL)) {
        return false;
    }

    for (const auto &entry : SNATCHER_WIELD_TABLE) {
        if (entry.symbol == this->monrace.symbol_definition.character) {
            return entry.can_wield[slot - INVEN_MAIN_HAND];
        }
    }

    return false;
}

/*!
 * @brief 装備できない部位の数を返す
 */
int SnatcherBody::count_unwieldable_slots() const
{
    auto count = 0;
    for (auto slot = static_cast<int>(INVEN_MAIN_HAND); slot < INVEN_TOTAL; slot++) {
        if (!this->can_wield(slot)) {
            count++;
        }
    }

    return count;
}

/*!
 * @brief 耐性・能力 (耐性、反射、オーラ、浮遊、再生、光源、透明視認、維持、弱点) を得られる身体かを返す
 * @details 人間のように全ての部位に装備できる身体では得られない。装備できない部位が1つでもあれば得られる。
 */
bool SnatcherBody::has_resistance_traits() const
{
    return this->count_unwieldable_slots() >= 1;
}

/*!
 * @brief 打撃・加速・壁抜け・能力値補正を得られる身体 (獣型) かを返す
 */
bool SnatcherBody::has_combat_traits() const
{
    return this->count_unwieldable_slots() >= COMBAT_TRAITS_MIN_UNWIELDABLE_SLOTS;
}

/*!
 * @brief 身体が動けるかを返す
 * @details 移動できない身体 (NEVER_MOVE) では動けない
 */
bool SnatcherBody::can_move() const
{
    return this->monrace.behavior_flags.has_not(MonsterBehaviorType::NEVER_MOVE);
}

/*!
 * @brief 魔法 (ブレス・呪文) を使える身体かを返す
 */
bool SnatcherBody::has_spells() const
{
    return this->monrace.ability_flags.any();
}

/*!
 * @brief 身体の賢さによる、最大MPの補正を返す (賢い身体は魔力が高く、愚かな身体は魔力が低い)
 * @param max_mana 補正前の最大MP
 * @return 補正後の最大MP
 */
int SnatcherBody::adjust_max_mana(int max_mana) const
{
    const auto &behavior = this->monrace.behavior_flags;
    if (behavior.has(MonsterBehaviorType::SMART)) {
        max_mana += max_mana / 4;
    }

    if (behavior.has(MonsterBehaviorType::STUPID)) {
        max_mana -= max_mana / 4;
    }

    return max_mana;
}

/*!
 * @brief 身体から得られる耐性・能力のフラグを返す
 */
TrFlags SnatcherBody::get_tr_flags() const
{
    TrFlags flags;
    if (!this->has_resistance_traits()) {
        return flags;
    }

    this->add_element_flags(flags);
    this->add_breath_flags(flags);
    this->add_vulnerability_flags(flags);
    this->add_status_flags(flags);
    this->add_kind_flags(flags);
    return flags;
}

/*!
 * @brief 元素・状態異常への耐性フラグを加える
 */
void SnatcherBody::add_element_flags(TrFlags &flags) const
{
    // 種族の耐性フラグと、得られるアイテムの耐性フラグの対応。プラズマ耐性は、火炎と轟音の2つを得る
    static constexpr std::pair<MonsterResistanceType, tr_type> TABLE[] = {
        { MonsterResistanceType::IMMUNE_ACID, TR_RES_ACID },
        { MonsterResistanceType::IMMUNE_ELEC, TR_RES_ELEC },
        { MonsterResistanceType::IMMUNE_FIRE, TR_RES_FIRE },
        { MonsterResistanceType::IMMUNE_COLD, TR_RES_COLD },
        { MonsterResistanceType::IMMUNE_POISON, TR_RES_POIS },
        { MonsterResistanceType::NO_FEAR, TR_RES_FEAR },
        { MonsterResistanceType::NO_CONF, TR_RES_CONF },
        { MonsterResistanceType::RESIST_NETHER, TR_RES_NETHER },
        { MonsterResistanceType::RESIST_NEXUS, TR_RES_NEXUS },
        { MonsterResistanceType::RESIST_DISENCHANT, TR_RES_DISEN },
        { MonsterResistanceType::RESIST_PLASMA, TR_RES_FIRE },
        { MonsterResistanceType::RESIST_PLASMA, TR_RES_SOUND },
        { MonsterResistanceType::NO_STUN, TR_RES_SOUND },
        { MonsterResistanceType::NO_SLEEP, TR_FREE_ACT },
    };

    const auto &resist = this->monrace.resistance_flags;
    for (const auto &[resistance, flag] : TABLE) {
        if (resist.has(resistance)) {
            flags.set(flag);
        }
    }
}

/*!
 * @brief 使えるブレスに対応する耐性フラグを加える
 */
void SnatcherBody::add_breath_flags(TrFlags &flags) const
{
    const auto &ability = this->monrace.ability_flags;
    if (ability.has(MonsterAbilityType::BR_LITE)) {
        flags.set(TR_RES_LITE);
    }

    if (ability.has(MonsterAbilityType::BR_DARK)) {
        flags.set(TR_RES_DARK);
    }

    if (ability.has(MonsterAbilityType::BR_SHAR)) {
        flags.set(TR_RES_SHARDS);
    }

    if (ability.has(MonsterAbilityType::BR_SOUN)) {
        flags.set(TR_RES_SOUND);
    }

    if (ability.has(MonsterAbilityType::BR_CHAO)) {
        flags.set(TR_RES_CHAOS);
    }

    if (ability.has(MonsterAbilityType::BR_TIME)) {
        flags.set(TR_HOLD_EXP);
    }
}

/*!
 * @brief 弱点のフラグを加える (火炎・冷気・閃光に弱い身体は、そのダメージが増える)
 */
void SnatcherBody::add_vulnerability_flags(TrFlags &flags) const
{
    const auto &resist = this->monrace.resistance_flags;
    if (resist.has(MonsterResistanceType::HURT_FIRE)) {
        flags.set(TR_VUL_FIRE);
    }

    if (resist.has(MonsterResistanceType::HURT_COLD)) {
        flags.set(TR_VUL_COLD);
    }

    if (resist.has(MonsterResistanceType::HURT_LITE)) {
        flags.set(TR_VUL_LITE);
    }
}

/*!
 * @brief 反射・再生・オーラ・浮遊・光源のフラグを加える
 */
void SnatcherBody::add_status_flags(TrFlags &flags) const
{
    const auto &misc = this->monrace.misc_flags;
    if (misc.has(MonsterMiscType::REFLECTING)) {
        flags.set(TR_REFLECT);
    }

    if (misc.has(MonsterMiscType::REGENERATE)) {
        flags.set(TR_REGEN);
    }

    if (this->monrace.aura_flags.has(MonsterAuraType::FIRE)) {
        flags.set(TR_SH_FIRE);
    }

    if (this->monrace.aura_flags.has(MonsterAuraType::ELEC)) {
        flags.set(TR_SH_ELEC);
    }

    if (this->monrace.aura_flags.has(MonsterAuraType::COLD)) {
        flags.set(TR_SH_COLD);
    }

    if (this->monrace.feature_flags.has(MonsterFeatureType::CAN_FLY)) {
        flags.set(TR_LEVITATION);
    }

    if (this->monrace.brightness_flags.has_any_of({ MonsterBrightnessType::HAS_LITE_1, MonsterBrightnessType::SELF_LITE_1, MonsterBrightnessType::HAS_LITE_2, MonsterBrightnessType::SELF_LITE_2 })) {
        flags.set(TR_LITE_1);
    }
}

/*!
 * @brief 種族の分類 (オーク、トロル、不死、悪魔など) に対応するフラグを加える
 */
void SnatcherBody::add_kind_flags(TrFlags &flags) const
{
    const auto &kind = this->monrace.kind_flags;
    if (kind.has(MonsterKindType::ORC)) {
        flags.set(TR_RES_DARK);
    }

    if (kind.has(MonsterKindType::TROLL) || kind.has(MonsterKindType::GIANT)) {
        flags.set(TR_SUST_STR);
    }

    if (kind.has(MonsterKindType::UNDEAD)) {
        flags.set(TR_RES_NETHER);
        flags.set(TR_HOLD_EXP);
    }

    if (kind.has(MonsterKindType::NONLIVING)) {
        flags.set(TR_HOLD_EXP);
    }

    if (kind.has(MonsterKindType::DEMON)) {
        flags.set(TR_SEE_INVIS);
    }
}

/*!
 * @brief 指定した耐性・弱点フラグを身体が持ち、かつプレイヤーがそれを得られるかを返す
 */
bool SnatcherBody::has_resistance_flag(MonsterResistanceType flag) const
{
    return this->has_resistance_traits() && this->monrace.resistance_flags.has(flag);
}

/*!
 * @brief 壁を通り抜けられるかを返す
 * @details 戦闘向きの特性を持つ身体に限る
 */
bool SnatcherBody::has_pass_wall() const
{
    return this->has_combat_traits() && this->monrace.feature_flags.has(MonsterFeatureType::PASS_WALL);
}

/*!
 * @brief 壁を掘り進めるかを返す
 * @details 戦闘向きの特性を持つ身体に限る
 */
bool SnatcherBody::has_kill_wall() const
{
    return this->has_combat_traits() && this->monrace.feature_flags.has(MonsterFeatureType::KILL_WALL);
}

/*!
 * @brief モンスターのシンボル文字に対応する能力補正を探す
 * @return 補正テーブルの該当行。無ければ nullptr
 */
const SnatcherSymbolBonus *SnatcherBody::find_symbol_bonus() const
{
    for (const auto &bonus : SNATCHER_SYMBOL_BONUS_TABLE) {
        if (bonus.symbol == this->monrace.symbol_definition.character) {
            return &bonus;
        }
    }

    return nullptr;
}

/*!
 * @brief 身体から得られるスキル補正を返す
 * @return 補正テーブルに該当が無ければ、全て0の補正
 */
const SnatcherSymbolBonus &SnatcherBody::get_skill_bonus() const
{
    static constexpr SnatcherSymbolBonus ZERO_BONUS{};
    const auto *symbol_bonus = this->find_symbol_bonus();
    return symbol_bonus ? *symbol_bonus : ZERO_BONUS;
}

/*!
 * @brief モンスターの行動フラグ・特性から決まる能力値補正を返す
 */
int16_t SnatcherBody::get_behavior_stat_bonus(int ability) const
{
    struct BehaviorRule {
        int ability;
        MonsterBehaviorType type;
        int bonus;
    };

    struct MiscRule {
        int ability;
        MonsterMiscType type;
        int bonus;
    };

    static constexpr BehaviorRule BEHAVIOR_RULES[] = {
        { A_STR, MonsterBehaviorType::BASH_DOOR, 1 },
        { A_STR, MonsterBehaviorType::KILL_BODY, 2 },
        { A_INT, MonsterBehaviorType::STUPID, -4 },
        { A_INT, MonsterBehaviorType::SMART, 4 },
        { A_WIS, MonsterBehaviorType::STUPID, -4 },
        { A_WIS, MonsterBehaviorType::SMART, 4 },
        { A_DEX, MonsterBehaviorType::OPEN_DOOR, 1 },
        { A_DEX, MonsterBehaviorType::MOVE_BODY, 2 },
    };

    static constexpr MiscRule MISC_RULES[] = {
        { A_INT, MonsterMiscType::POWERFUL, 2 },
        { A_WIS, MonsterMiscType::POWERFUL, 2 },
        { A_CHR, MonsterMiscType::ELDRITCH_HORROR, -10 },
    };

    const auto &behavior = this->monrace.behavior_flags;
    const auto &misc = this->monrace.misc_flags;
    auto bonus = 0;
    for (const auto &rule : BEHAVIOR_RULES) {
        if ((rule.ability == ability) && behavior.has(rule.type)) {
            bonus += rule.bonus;
        }
    }

    for (const auto &rule : MISC_RULES) {
        if ((rule.ability == ability) && misc.has(rule.type)) {
            bonus += rule.bonus;
        }
    }

    if ((ability == A_CON) && !this->has_spells()) {
        bonus += 1;
    }

    return static_cast<int16_t>(bonus);
}

/*!
 * @brief 身体から得られる能力値補正を返す (獣型の身体のみ)
 * @param ability 能力値の種類 (A_STR 〜 A_CHR)
 */
int16_t SnatcherBody::get_stat_bonus(int ability) const
{
    if (!this->has_combat_traits()) {
        return 0;
    }

    const auto *symbol_bonus = this->find_symbol_bonus();
    const auto symbol_stat_bonus = symbol_bonus ? symbol_bonus->stat[ability] : 0;
    return static_cast<int16_t>(this->get_behavior_stat_bonus(ability) + symbol_stat_bonus);
}

/*!
 * @brief 身体の速度から得られる加速を返す (速度差の半分。獣型の身体のみ)
 */
int16_t SnatcherBody::get_speed_bonus() const
{
    if (!this->has_combat_traits() || (this->monrace.speed == 0)) {
        return 0;
    }

    return static_cast<int16_t>((this->monrace.speed - 110) / 2);
}

/*!
 * @brief 身体のACから得られるACを返す
 * @details 装備できない防具スロットの数 / 5 だけ、身体のACの値を得る
 */
int16_t SnatcherBody::get_ac_bonus() const
{
    if (this->monrace.ac == 0) {
        return 0;
    }

    auto count = 0;
    for (auto slot = static_cast<int>(INVEN_BODY); slot < INVEN_TOTAL; slot++) {
        if (!this->can_wield(slot)) {
            count++;
        }
    }

    return static_cast<int16_t>(this->monrace.ac * count / 5);
}

/*!
 * @brief 赤外線視力の補正値を返す
 */
int16_t SnatcherBody::get_infravision_bonus() const
{
    return this->get_skill_bonus().infra;
}

/*!
 * @brief この身体で到達できる最大レベルを返す
 */
int SnatcherBody::get_max_level() const
{
    return std::min(MAX_LEVEL_LIMIT, static_cast<int>(this->monrace.level) + MAX_LEVEL_MARGIN);
}

/*!
 * @brief 身体のヒットダイスを返す
 */
int SnatcherBody::get_hit_dice() const
{
    const auto average_hp = this->monrace.hit_dice.num * (this->monrace.hit_dice.sides + 1) / 2;
    return calc_hit_dice(average_hp, this->monrace.kind_flags.has(MonsterKindType::UNIQUE), this->monrace.ability_flags.none(), this->get_skill_bonus().mhp);
}

/*!
 * @brief 身体のヒットダイスを計算する (純粋な計算)
 * @param average_hp 身体の平均HP (ダイスの数 x (面 + 1) / 2)
 * @param is_unique 身体がユニークか
 * @param has_no_abilities 身体が魔法・特技を持たないか
 * @param symbol_hit_dice_bonus シンボル別補正表のヒットダイス補正 (移植元の値。半分 (0の方へ切り捨て) にして加算する)
 * @details XAngband の式の形のまま、数値だけを下げている (移植元の値: 基本9、平均HP÷333 (ユニークは÷666)、シンボル補正は全量)
 */
int SnatcherBody::calc_hit_dice(int average_hp, bool is_unique, bool has_no_abilities, int symbol_hit_dice_bonus)
{
    // 基本は5で、平均HPが約1.48倍になるごとに+1 (平均20を起点とする)
    auto hit_dice = 5;
    auto z = 20;
    for (auto i = 0; i < 100; i++) {
        z = (z * 99) / 67;
        if (z > average_hp) {
            hit_dice += i;
            break;
        }
    }

    if (is_unique) {
        hit_dice += average_hp / 1332;
    } else {
        hit_dice += average_hp / 666;

        // ユニークでなく、魔法・特技を使えない場合は+1
        if (has_no_abilities) {
            hit_dice += 1;
        }
    }

    return hit_dice + symbol_hit_dice_bonus / 2;
}
