/*!
 * @file test-death-ray-resistance.cpp
 * @brief 死の光線に対するモンスターの抵抗判定のテスト
 */

#include "effect/death-ray-resistance.h"
#include "test/scoped-rng.h"
#include <doctest/doctest.h>
#include <ranges>

namespace {

//! 割合を確かめるときに判定を繰り返す回数
constexpr auto TRIALS = 10000;

/*!
 * @brief 判定を繰り返し、抵抗した回数を数える
 * @param resistance 抵抗判定
 * @return TRIALS 回のうち抵抗した回数
 */
int count_resisted(const DeathRayResistance &resistance)
{
    auto resisted = 0;
    for ([[maybe_unused]] const auto i : std::views::iota(0, TRIALS)) {
        if (resistance.roll()) {
            resisted++;
        }
    }

    return resisted;
}

}

TEST_CASE("DeathRayResistance::get_resistance_power_max doubles the monster level and adds twenty")
{
    CHECK_EQ(DeathRayResistance(0, 50, false).get_resistance_power_max(), 20);
    CHECK_EQ(DeathRayResistance(42, 50, false).get_resistance_power_max(), 104);
    CHECK_EQ(DeathRayResistance(64, 20, false).get_resistance_power_max(), 148);
}

TEST_CASE("DeathRayResistance::roll resists about three times in four at monster level 42 against caster level 50")
{
    const auto restore_rng = test::scoped_rng();
    const DeathRayResistance resistance(42, 50, false);

    // 抵抗する割合は 74.73% である。
    const auto resisted = count_resisted(resistance);
    CHECK_GT(resisted, 7299);
    CHECK_LT(resisted, 7647);
}

TEST_CASE("DeathRayResistance::roll lets a level 1 caster win against a far higher monster level")
{
    const auto restore_rng = test::scoped_rng();
    const DeathRayResistance resistance(64, 1, false);

    // 光線が効く割合は、出目の勝ち (1/148) と貫通 (1/100) を合わせた 1.67% である。貫通だけなら 1% に留まる。
    const auto affected = TRIALS - count_resisted(resistance);
    CHECK_GT(affected, 116);
    CHECK_LT(affected, 218);
}

TEST_CASE("DeathRayResistance::roll makes a unique monster resist almost always")
{
    const auto restore_rng = test::scoped_rng();
    const DeathRayResistance commoner(1, 50, false);
    const DeathRayResistance unique(1, 50, true);

    // 光線が効く割合は、ユニークでなければ 79.21%、ユニークはその 1/888 である。
    const auto affected_commoners = TRIALS - count_resisted(commoner);
    CHECK_GT(affected_commoners, 7758);
    CHECK_LT(affected_commoners, 8084);

    // ユニークに効く回数は、平均で 8.92 回である。下限は、ユニークに全く効かなくなる誤りを見逃さないために置く。
    const auto affected_uniques = TRIALS - count_resisted(unique);
    CHECK_GT(affected_uniques, 0);
    CHECK_LT(affected_uniques, 25);
}
