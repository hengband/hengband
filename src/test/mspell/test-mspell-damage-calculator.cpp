/*!
 * @file test-mspell-damage-calculator.cpp
 * @brief モンスターの使う呪文の威力の計算のテスト
 */

#include "monster-race/race-ability-flags.h"
#include "mspell/mspell-damage-calculator.h"
#include "util/dice.h"
#include <doctest/doctest.h>
#include <vector>

namespace {
/*!
 * @brief 破滅の手の威力を求める
 * @param player_hp プレイヤーの今のHP
 * @param type DAM_MIN なら最小値、DAM_MAX なら最大値を求める
 * @return 破滅の手の威力
 * @details モンスターの体力やレベルは破滅の手の威力に影響しないので、0 を渡す
 */
int calc_hand_of_doom_damage(int player_hp, int type)
{
    return monspell_damage_base(player_hp, MonsterAbilityType::HAND_DOOM, 0, 0, false, Dice(), 0, type);
}
}

TEST_CASE("The hand of doom takes 40% to 60% of the current hit points of the player")
{
    struct Expectation {
        int hp;
        int min_damage;
        int max_damage;
    };

    // 固定の 40% とダイスの 1%～20% を別々に切り捨てる。最低でも 1 になる
    const std::vector<Expectation> expectations{
        { 1, 1, 1 },
        { 50, 20, 30 },
        { 99, 39, 58 },
        { 100, 41, 60 },
        { 199, 80, 118 },
        { 816, 334, 489 },
    };

    for (const auto &[hp, min_damage, max_damage] : expectations) {
        CAPTURE(hp);
        CHECK_EQ(calc_hand_of_doom_damage(hp, DAM_MIN), min_damage);
        CHECK_EQ(calc_hand_of_doom_damage(hp, DAM_MAX), max_damage);
    }
}
