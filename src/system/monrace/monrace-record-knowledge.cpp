/*!
 * @file monrace-record-knowledge.cpp
 * @brief モンスター種族の、プレイ中に知ったフラグ
 */

#include "system/monrace/monrace-record.h"

namespace {

template <typename Flag>
void learn_one(EnumClassFlagGroup<Flag> &group, Flag flag)
{
    group.set(flag);
}

template <typename Flag>
void learn_all(EnumClassFlagGroup<Flag> &group, const EnumClassFlagGroup<Flag> &flags)
{
    group.set(flags);
}

template <typename Flag>
bool has_one(const EnumClassFlagGroup<Flag> &group, Flag flag)
{
    return group.has(flag);
}

template <typename Flag>
bool has_any(const EnumClassFlagGroup<Flag> &group)
{
    return group.any();
}

template <typename Flag>
void replace_all(EnumClassFlagGroup<Flag> &group, const EnumClassFlagGroup<Flag> &flags)
{
    group = flags;
}

template <typename Flag>
void clear_all(EnumClassFlagGroup<Flag> &group)
{
    group.clear();
}

template <typename Flag>
void retain_all(EnumClassFlagGroup<Flag> &group, const EnumClassFlagGroup<Flag> &mask)
{
    group &= mask;
}

}

/*!
 * @brief 知っている魔法とブレスを 1 つ覚える
 * @param flag 覚えるフラグ
 */
void MonraceRecord::learn_ability(MonsterAbilityType flag)
{
    learn_one(this->known_abilities, flag);
}

/*!
 * @brief 知っている魔法とブレスをまとめて覚える
 * @param flags 覚えるフラグ
 */
void MonraceRecord::learn_abilities(const EnumClassFlagGroup<MonsterAbilityType> &flags)
{
    learn_all(this->known_abilities, flags);
}

/*!
 * @brief その魔法とブレスを知っているか返す
 * @param flag 調べるフラグ
 */
bool MonraceRecord::has_known_ability(MonsterAbilityType flag) const
{
    return has_one(this->known_abilities, flag);
}

/*!
 * @brief 魔法とブレスを 1 つでも知っているか返す
 */
bool MonraceRecord::has_any_known_abilities() const
{
    return has_any(this->known_abilities);
}

/*!
 * @brief 知っている魔法とブレスを返す
 */
const EnumClassFlagGroup<MonsterAbilityType> &MonraceRecord::get_known_abilities() const
{
    return this->known_abilities;
}

/*!
 * @brief 知っている魔法とブレスをロード結果で上書きする
 * @param flags 読み込んだフラグ
 */
void MonraceRecord::set_known_abilities(const EnumClassFlagGroup<MonsterAbilityType> &flags)
{
    replace_all(this->known_abilities, flags);
}

/*!
 * @brief 知っている魔法とブレスを消す
 */
void MonraceRecord::clear_known_abilities()
{
    clear_all(this->known_abilities);
}

/*!
 * @brief 知っている魔法とブレスを、定義にあるものだけ残す
 * @param mask 残すフラグ
 */
void MonraceRecord::retain_known_abilities(const EnumClassFlagGroup<MonsterAbilityType> &mask)
{
    retain_all(this->known_abilities, mask);
}

/*!
 * @brief 知っているオーラを 1 つ覚える
 * @param flag 覚えるフラグ
 */
void MonraceRecord::learn_aura(MonsterAuraType flag)
{
    learn_one(this->known_auras, flag);
}

/*!
 * @brief 知っているオーラをまとめて覚える
 * @param flags 覚えるフラグ
 */
void MonraceRecord::learn_auras(const EnumClassFlagGroup<MonsterAuraType> &flags)
{
    learn_all(this->known_auras, flags);
}

/*!
 * @brief そのオーラを知っているか返す
 * @param flag 調べるフラグ
 */
bool MonraceRecord::has_known_aura(MonsterAuraType flag) const
{
    return has_one(this->known_auras, flag);
}

/*!
 * @brief オーラを 1 つでも知っているか返す
 */
bool MonraceRecord::has_any_known_auras() const
{
    return has_any(this->known_auras);
}

/*!
 * @brief 知っているオーラを返す
 */
const EnumClassFlagGroup<MonsterAuraType> &MonraceRecord::get_known_auras() const
{
    return this->known_auras;
}

/*!
 * @brief 知っているオーラをロード結果で上書きする
 * @param flags 読み込んだフラグ
 */
void MonraceRecord::set_known_auras(const EnumClassFlagGroup<MonsterAuraType> &flags)
{
    replace_all(this->known_auras, flags);
}

/*!
 * @brief 知っているオーラを消す
 */
void MonraceRecord::clear_known_auras()
{
    clear_all(this->known_auras);
}

/*!
 * @brief 知っているオーラを、定義にあるものだけ残す
 * @param mask 残すフラグ
 */
void MonraceRecord::retain_known_auras(const EnumClassFlagGroup<MonsterAuraType> &mask)
{
    retain_all(this->known_auras, mask);
}

/*!
 * @brief 知っている習性を 1 つ覚える
 * @param flag 覚えるフラグ
 */
void MonraceRecord::learn_habit(MonsterBehaviorType flag)
{
    learn_one(this->known_habits, flag);
}

/*!
 * @brief 知っている習性をまとめて覚える
 * @param flags 覚えるフラグ
 */
void MonraceRecord::learn_habits(const EnumClassFlagGroup<MonsterBehaviorType> &flags)
{
    learn_all(this->known_habits, flags);
}

/*!
 * @brief その習性を知っているか返す
 * @param flag 調べるフラグ
 */
bool MonraceRecord::has_known_habit(MonsterBehaviorType flag) const
{
    return has_one(this->known_habits, flag);
}

/*!
 * @brief 習性を 1 つでも知っているか返す
 */
bool MonraceRecord::has_any_known_habits() const
{
    return has_any(this->known_habits);
}

/*!
 * @brief 知っている習性を返す
 */
const EnumClassFlagGroup<MonsterBehaviorType> &MonraceRecord::get_known_habits() const
{
    return this->known_habits;
}

/*!
 * @brief 知っている習性をロード結果で上書きする
 * @param flags 読み込んだフラグ
 */
void MonraceRecord::set_known_habits(const EnumClassFlagGroup<MonsterBehaviorType> &flags)
{
    replace_all(this->known_habits, flags);
}

/*!
 * @brief 知っている習性を消す
 */
void MonraceRecord::clear_known_habits()
{
    clear_all(this->known_habits);
}

/*!
 * @brief 知っている習性を、定義にあるものだけ残す
 * @param mask 残すフラグ
 */
void MonraceRecord::retain_known_habits(const EnumClassFlagGroup<MonsterBehaviorType> &mask)
{
    retain_all(this->known_habits, mask);
}

/*!
 * @brief 知っている種族や性質を 1 つ覚える
 * @param flag 覚えるフラグ
 */
void MonraceRecord::learn_creature_kind(MonsterKindType flag)
{
    learn_one(this->known_creature_kinds, flag);
}

/*!
 * @brief 知っている種族や性質をまとめて覚える
 * @param flags 覚えるフラグ
 */
void MonraceRecord::learn_creature_kinds(const EnumClassFlagGroup<MonsterKindType> &flags)
{
    learn_all(this->known_creature_kinds, flags);
}

/*!
 * @brief その種族や性質を知っているか返す
 * @param flag 調べるフラグ
 */
bool MonraceRecord::has_known_creature_kind(MonsterKindType flag) const
{
    return has_one(this->known_creature_kinds, flag);
}

/*!
 * @brief 種族や性質を 1 つでも知っているか返す
 */
bool MonraceRecord::has_any_known_creature_kinds() const
{
    return has_any(this->known_creature_kinds);
}

/*!
 * @brief 知っている種族や性質を返す
 */
const EnumClassFlagGroup<MonsterKindType> &MonraceRecord::get_known_creature_kinds() const
{
    return this->known_creature_kinds;
}

/*!
 * @brief 知っている種族や性質をロード結果で上書きする
 * @param flags 読み込んだフラグ
 */
void MonraceRecord::set_known_creature_kinds(const EnumClassFlagGroup<MonsterKindType> &flags)
{
    replace_all(this->known_creature_kinds, flags);
}

/*!
 * @brief 知っている種族や性質を消す
 */
void MonraceRecord::clear_known_creature_kinds()
{
    clear_all(this->known_creature_kinds);
}

/*!
 * @brief 知っている種族や性質を、定義にあるものだけ残す
 * @param mask 残すフラグ
 */
void MonraceRecord::retain_known_creature_kinds(const EnumClassFlagGroup<MonsterKindType> &mask)
{
    retain_all(this->known_creature_kinds, mask);
}

/*!
 * @brief 知っている耐性を 1 つ覚える
 * @param flag 覚えるフラグ
 */
void MonraceRecord::learn_resistance(MonsterResistanceType flag)
{
    learn_one(this->known_resistances, flag);
}

/*!
 * @brief 知っている耐性をまとめて覚える
 * @param flags 覚えるフラグ
 */
void MonraceRecord::learn_resistances(const EnumClassFlagGroup<MonsterResistanceType> &flags)
{
    learn_all(this->known_resistances, flags);
}

/*!
 * @brief その耐性を知っているか返す
 * @param flag 調べるフラグ
 */
bool MonraceRecord::has_known_resistance(MonsterResistanceType flag) const
{
    return has_one(this->known_resistances, flag);
}

/*!
 * @brief 耐性を 1 つでも知っているか返す
 */
bool MonraceRecord::has_any_known_resistances() const
{
    return has_any(this->known_resistances);
}

/*!
 * @brief 知っている耐性を返す
 */
const EnumClassFlagGroup<MonsterResistanceType> &MonraceRecord::get_known_resistances() const
{
    return this->known_resistances;
}

/*!
 * @brief 知っている耐性をロード結果で上書きする
 * @param flags 読み込んだフラグ
 */
void MonraceRecord::set_known_resistances(const EnumClassFlagGroup<MonsterResistanceType> &flags)
{
    replace_all(this->known_resistances, flags);
}

/*!
 * @brief 知っている耐性を消す
 */
void MonraceRecord::clear_known_resistances()
{
    clear_all(this->known_resistances);
}

/*!
 * @brief 知っている耐性を、定義にあるものだけ残す
 * @param mask 残すフラグ
 */
void MonraceRecord::retain_known_resistances(const EnumClassFlagGroup<MonsterResistanceType> &mask)
{
    retain_all(this->known_resistances, mask);
}

/*!
 * @brief 知っているドロップの中身を 1 つ覚える
 * @param flag 覚えるフラグ
 */
void MonraceRecord::learn_drop(MonsterDropType flag)
{
    learn_one(this->known_drops, flag);
}

/*!
 * @brief 知っているドロップの中身をまとめて覚える
 * @param flags 覚えるフラグ
 */
void MonraceRecord::learn_drops(const EnumClassFlagGroup<MonsterDropType> &flags)
{
    learn_all(this->known_drops, flags);
}

/*!
 * @brief そのドロップの中身を知っているか返す
 * @param flag 調べるフラグ
 */
bool MonraceRecord::has_known_drop(MonsterDropType flag) const
{
    return has_one(this->known_drops, flag);
}

/*!
 * @brief ドロップの中身を 1 つでも知っているか返す
 */
bool MonraceRecord::has_any_known_drops() const
{
    return has_any(this->known_drops);
}

/*!
 * @brief 知っているドロップの中身を返す
 */
const EnumClassFlagGroup<MonsterDropType> &MonraceRecord::get_known_drops() const
{
    return this->known_drops;
}

/*!
 * @brief 知っているドロップの中身をロード結果で上書きする
 * @param flags 読み込んだフラグ
 */
void MonraceRecord::set_known_drops(const EnumClassFlagGroup<MonsterDropType> &flags)
{
    replace_all(this->known_drops, flags);
}

/*!
 * @brief 知っているドロップの中身を消す
 */
void MonraceRecord::clear_known_drops()
{
    clear_all(this->known_drops);
}

/*!
 * @brief 知っているドロップの中身を、定義にあるものだけ残す
 * @param mask 残すフラグ
 */
void MonraceRecord::retain_known_drops(const EnumClassFlagGroup<MonsterDropType> &mask)
{
    retain_all(this->known_drops, mask);
}

/*!
 * @brief 知っている地形の通り方を 1 つ覚える
 * @param flag 覚えるフラグ
 */
void MonraceRecord::learn_movement(MonsterFeatureType flag)
{
    learn_one(this->known_movements, flag);
}

/*!
 * @brief 知っている地形の通り方をまとめて覚える
 * @param flags 覚えるフラグ
 */
void MonraceRecord::learn_movements(const EnumClassFlagGroup<MonsterFeatureType> &flags)
{
    learn_all(this->known_movements, flags);
}

/*!
 * @brief その地形の通り方を知っているか返す
 * @param flag 調べるフラグ
 */
bool MonraceRecord::has_known_movement(MonsterFeatureType flag) const
{
    return has_one(this->known_movements, flag);
}

/*!
 * @brief 地形の通り方を 1 つでも知っているか返す
 */
bool MonraceRecord::has_any_known_movements() const
{
    return has_any(this->known_movements);
}

/*!
 * @brief 知っている地形の通り方を返す
 */
const EnumClassFlagGroup<MonsterFeatureType> &MonraceRecord::get_known_movements() const
{
    return this->known_movements;
}

/*!
 * @brief 知っている地形の通り方をロード結果で上書きする
 * @param flags 読み込んだフラグ
 */
void MonraceRecord::set_known_movements(const EnumClassFlagGroup<MonsterFeatureType> &flags)
{
    replace_all(this->known_movements, flags);
}

/*!
 * @brief 知っている地形の通り方を消す
 */
void MonraceRecord::clear_known_movements()
{
    clear_all(this->known_movements);
}

/*!
 * @brief 知っている地形の通り方を、定義にあるものだけ残す
 * @param mask 残すフラグ
 */
void MonraceRecord::retain_known_movements(const EnumClassFlagGroup<MonsterFeatureType> &mask)
{
    retain_all(this->known_movements, mask);
}

/*!
 * @brief 知っている特殊な性質を 1 つ覚える
 * @param flag 覚えるフラグ
 */
void MonraceRecord::learn_special_trait(MonsterSpecialType flag)
{
    learn_one(this->known_special_traits, flag);
}

/*!
 * @brief 知っている特殊な性質をまとめて覚える
 * @param flags 覚えるフラグ
 */
void MonraceRecord::learn_special_traits(const EnumClassFlagGroup<MonsterSpecialType> &flags)
{
    learn_all(this->known_special_traits, flags);
}

/*!
 * @brief その特殊な性質を知っているか返す
 * @param flag 調べるフラグ
 */
bool MonraceRecord::has_known_special_trait(MonsterSpecialType flag) const
{
    return has_one(this->known_special_traits, flag);
}

/*!
 * @brief 特殊な性質を 1 つでも知っているか返す
 */
bool MonraceRecord::has_any_known_special_traits() const
{
    return has_any(this->known_special_traits);
}

/*!
 * @brief 知っている特殊な性質を返す
 */
const EnumClassFlagGroup<MonsterSpecialType> &MonraceRecord::get_known_special_traits() const
{
    return this->known_special_traits;
}

/*!
 * @brief 知っている特殊な性質をロード結果で上書きする
 * @param flags 読み込んだフラグ
 */
void MonraceRecord::set_known_special_traits(const EnumClassFlagGroup<MonsterSpecialType> &flags)
{
    replace_all(this->known_special_traits, flags);
}

/*!
 * @brief 知っている特殊な性質を消す
 */
void MonraceRecord::clear_known_special_traits()
{
    clear_all(this->known_special_traits);
}

/*!
 * @brief 知っている特殊な性質を、定義にあるものだけ残す
 * @param mask 残すフラグ
 */
void MonraceRecord::retain_known_special_traits(const EnumClassFlagGroup<MonsterSpecialType> &mask)
{
    retain_all(this->known_special_traits, mask);
}

/*!
 * @brief 知っているその他の性質を 1 つ覚える
 * @param flag 覚えるフラグ
 */
void MonraceRecord::learn_other_trait(MonsterMiscType flag)
{
    learn_one(this->known_other_traits, flag);
}

/*!
 * @brief 知っているその他の性質をまとめて覚える
 * @param flags 覚えるフラグ
 */
void MonraceRecord::learn_other_traits(const EnumClassFlagGroup<MonsterMiscType> &flags)
{
    learn_all(this->known_other_traits, flags);
}

/*!
 * @brief そのその他の性質を知っているか返す
 * @param flag 調べるフラグ
 */
bool MonraceRecord::has_known_other_trait(MonsterMiscType flag) const
{
    return has_one(this->known_other_traits, flag);
}

/*!
 * @brief その他の性質を 1 つでも知っているか返す
 */
bool MonraceRecord::has_any_known_other_traits() const
{
    return has_any(this->known_other_traits);
}

/*!
 * @brief 知っているその他の性質を返す
 */
const EnumClassFlagGroup<MonsterMiscType> &MonraceRecord::get_known_other_traits() const
{
    return this->known_other_traits;
}

/*!
 * @brief 知っているその他の性質をロード結果で上書きする
 * @param flags 読み込んだフラグ
 */
void MonraceRecord::set_known_other_traits(const EnumClassFlagGroup<MonsterMiscType> &flags)
{
    replace_all(this->known_other_traits, flags);
}

/*!
 * @brief 知っているその他の性質を消す
 */
void MonraceRecord::clear_known_other_traits()
{
    clear_all(this->known_other_traits);
}

/*!
 * @brief 知っているその他の性質を、定義にあるものだけ残す
 * @param mask 残すフラグ
 */
void MonraceRecord::retain_known_other_traits(const EnumClassFlagGroup<MonsterMiscType> &mask)
{
    retain_all(this->known_other_traits, mask);
}
