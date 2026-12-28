/*!
 * @file death-ray-resistance.cpp
 * @brief 死の光線に対するモンスターの抵抗判定の実装
 */

#include "effect/death-ray-resistance.h"
#include "term/z-rand.h"

namespace {
//! 抵抗の出目の上限のうち、モンスターのレベル 1 つあたりの量
constexpr auto RESISTANCE_POWER_PER_LEVEL = 2;

//! 抵抗の出目の上限のうち、レベルによらない量
constexpr auto RESISTANCE_POWER_BASE = 20;

//! ユニークが抵抗しない割合の分母
constexpr auto UNIQUE_VULNERABLE_ODDS = 888;

//! レベルの勝負に負けた光線が貫通する割合の分母
constexpr auto PIERCING_ODDS = 100;
}

/*!
 * @brief 光線を受けるモンスターと術者を覚える
 * @param monster_level 光線を受けるモンスターのレベル
 * @param caster_level 術者のレベル
 * @param is_unique 光線を受けるモンスターがユニークならtrue
 */
DeathRayResistance::DeathRayResistance(int monster_level, int caster_level, bool is_unique)
    : monster_level(monster_level)
    , caster_level(caster_level)
    , is_unique(is_unique)
{
}

/*!
 * @brief 抵抗の出目の上限を返す
 * @return 抵抗の出目の上限
 * @details 出目を 1 から振るので、モンスターのレベルがどれだけ高くても、術者が勝つ目は残る
 */
int DeathRayResistance::get_resistance_power_max() const
{
    return this->monster_level * RESISTANCE_POWER_PER_LEVEL + RESISTANCE_POWER_BASE;
}

/*!
 * @brief モンスターが光線に抵抗したかを判定する
 * @return 抵抗したらtrue、光線が効いたらfalse
 * @details ユニークは、ほぼ必ず抵抗する。
 * それ以外は、抵抗の出目が術者の出目を上回ると抵抗する。その場合でも、まれに光線が貫通する
 */
bool DeathRayResistance::roll() const
{
    if (this->is_unique && !one_in_(UNIQUE_VULNERABLE_ODDS)) {
        return true;
    }

    const auto resistance_power = randint1(this->get_resistance_power_max());
    const auto caster_power = randint1(this->caster_level);
    if (resistance_power <= caster_power) {
        return false;
    }

    return !one_in_(PIERCING_ODDS);
}
