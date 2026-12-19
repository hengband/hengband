/*!
 * @file test-shoot.cpp
 * @brief 打撃のダメージの期待値のテスト
 */

#include "combat/attack-criticality.h"
#include "combat/shoot.h"
#include "player-info/class-types.h"
#include "system/player-type-definition.h"
#include "util/enum-converter.h"
#include <doctest/doctest.h>
#include <memory>

namespace {

/*!
 * @brief クリティカルの強度が power になるように技能を決めて、打撃のダメージの期待値を求める
 */
int expect_crit_at(PlayerType &player, int power, bool impact)
{
    constexpr auto weight = 200;
    player.skill_thn = static_cast<int16_t>(power - weight);
    return calc_expect_crit(&player, weight, 0, 50, 0, false, impact);
}

}

TEST_CASE("calc_expect_crit stops growing once a critical hit is certain")
{
    // 強度が乱数の範囲以上なら必ずクリティカルになるので、期待値もそれ以上は増えない
    auto player_unique = std::make_unique<PlayerType>();
    auto &player = *player_unique;
    auto *const player_ptr = &player;
    for (const auto pclass : { PlayerClassType::WARRIOR, PlayerClassType::NINJA }) {
        player.pclass = pclass;
        for (const auto impact : { false, true }) {
            CAPTURE(enum2i(pclass));
            CAPTURE(impact);
            const auto denominator = calc_critical_norm_denominator(player_ptr, impact);
            const auto certain = expect_crit_at(player, denominator, impact);
            CHECK_LT(expect_crit_at(player, denominator - 1000, impact), certain);
            CHECK_EQ(expect_crit_at(player, denominator + 1000, impact), certain);
            CHECK_EQ(expect_crit_at(player, denominator * 4, impact), certain);
        }
    }
}
