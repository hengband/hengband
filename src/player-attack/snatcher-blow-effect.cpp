/*!
 * @file snatcher-blow-effect.cpp
 * @brief 憑依術師が憑依先の打撃で攻撃するときの、打撃の効果ごとの性質の実装
 */

#include "player-attack/snatcher-blow-effect.h"
#include "monster-attack/monster-attack-effect.h"

/*!
 * @brief 打撃の効果から、ダメージの属性と特殊処理を決める
 * @param effect_type 打撃の効果
 * @return 打撃の効果の性質。表に無い効果は、ダメージを与えない
 * @details XAngband にない効果 (SUPERHURT・STUN・INERTIA は通常の物理打撃、CHAOS は混沌属性) は変愚蛮怒に合わせた。
 * 表にあって属性も特殊処理も無い効果 (BLIND・LOSE_*) は、ACで軽減されない物理打撃になる。
 */
SnatcherBlowEffect SnatcherBlowEffect::from(RaceBlowEffectType effect_type)
{
    constexpr SnatcherBlowEffect NO_DAMAGE{ .no_damage = true };
    constexpr SnatcherBlowEffect PHYSICAL{};
    constexpr SnatcherBlowEffect PHYSICAL_REDUCED_BY_AC{ .reduced_by_ac = true };
    constexpr SnatcherBlowEffect STEAL{ .steal = true, .no_damage = true };
    constexpr SnatcherBlowEffect SHATTER{ .shatter = true };
    constexpr SnatcherBlowEffect DRAIN_LIFE{ .attribute = AttributeType::HYPODYNAMIA, .drain_life = true };
    constexpr auto element = [](AttributeType attribute) { return SnatcherBlowEffect{ .attribute = attribute }; };

    struct Row {
        RaceBlowEffectType type;
        SnatcherBlowEffect effect;
    };

    static constexpr Row TABLE[] = {
        { RaceBlowEffectType::NONE, NO_DAMAGE },
        { RaceBlowEffectType::EAT_FOOD, NO_DAMAGE },
        { RaceBlowEffectType::EAT_LITE, NO_DAMAGE },
        { RaceBlowEffectType::HURT, PHYSICAL_REDUCED_BY_AC },
        { RaceBlowEffectType::SUPERHURT, PHYSICAL_REDUCED_BY_AC },
        { RaceBlowEffectType::STUN, PHYSICAL_REDUCED_BY_AC },
        { RaceBlowEffectType::INERTIA, PHYSICAL_REDUCED_BY_AC },
        { RaceBlowEffectType::POISON, element(AttributeType::POIS) },
        { RaceBlowEffectType::DISEASE, element(AttributeType::POIS) },
        { RaceBlowEffectType::UN_BONUS, element(AttributeType::DISENCHANT) },
        { RaceBlowEffectType::UN_POWER, element(AttributeType::DISENCHANT) },
        { RaceBlowEffectType::EAT_ITEM, STEAL },
        { RaceBlowEffectType::EAT_GOLD, STEAL },
        { RaceBlowEffectType::ACID, element(AttributeType::ACID) },
        { RaceBlowEffectType::ELEC, element(AttributeType::ELEC) },
        { RaceBlowEffectType::FIRE, element(AttributeType::FIRE) },
        { RaceBlowEffectType::COLD, element(AttributeType::COLD) },
        { RaceBlowEffectType::CONFUSE, element(AttributeType::CONFUSION) },
        { RaceBlowEffectType::TERRIFY, element(AttributeType::TURN_ALL) },
        { RaceBlowEffectType::PARALYZE, element(AttributeType::OLD_SLEEP) },
        { RaceBlowEffectType::SHATTER, SHATTER },
        { RaceBlowEffectType::EXP_10, element(AttributeType::NETHER) },
        { RaceBlowEffectType::EXP_20, element(AttributeType::NETHER) },
        { RaceBlowEffectType::EXP_40, element(AttributeType::NETHER) },
        { RaceBlowEffectType::EXP_80, element(AttributeType::NETHER) },
        { RaceBlowEffectType::TIME, element(AttributeType::TIME) },
        { RaceBlowEffectType::DR_LIFE, DRAIN_LIFE },
        { RaceBlowEffectType::CHAOS, element(AttributeType::CHAOS) },
        { RaceBlowEffectType::BLIND, PHYSICAL },
        { RaceBlowEffectType::LOSE_STR, PHYSICAL },
        { RaceBlowEffectType::LOSE_INT, PHYSICAL },
        { RaceBlowEffectType::LOSE_WIS, PHYSICAL },
        { RaceBlowEffectType::LOSE_DEX, PHYSICAL },
        { RaceBlowEffectType::LOSE_CON, PHYSICAL },
        { RaceBlowEffectType::LOSE_CHR, PHYSICAL },
        { RaceBlowEffectType::LOSE_ALL, PHYSICAL },
    };

    for (const auto &row : TABLE) {
        if (row.type == effect_type) {
            return row.effect;
        }
    }

    return NO_DAMAGE;
}

/*!
 * @brief 物理打撃か (通常の近接攻撃と同じ経路でダメージを与えるか) を返す
 */
bool SnatcherBlowEffect::is_physical() const
{
    return this->attribute == AttributeType::MISSILE;
}
