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

/*!
 * @brief ブレスの威力を求める
 * @param ability ブレスの種類
 * @param hp ブレスを吐くモンスターの体力
 * @return ブレスの威力
 * @details ブレスの威力はダイスを使わないので、最大値だけを求める。プレイヤーのHPとレベルは影響しないので、0 を渡す
 */
int calc_breath_damage(MonsterAbilityType ability, int hp)
{
    return monspell_damage_base(0, ability, hp, 0, false, Dice(), 0, DAM_MAX);
}

/*!
 * @brief モンスターの魔力吸収が吸い取る量を求める
 * @param level モンスターのレベル
 * @param type DAM_MIN なら最小値、DAM_MAX なら最大値を求める
 * @return 吸い取る量
 * @details プレイヤーのHPとモンスターの体力は影響しないので、0 を渡す
 */
int calc_drain_mana_amount(int level, int type)
{
    return monspell_damage_base(0, MonsterAbilityType::DRAIN_MANA, 0, level, false, Dice(), 0, type);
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

TEST_CASE("The gravity breath deals a third of the hit points of the monster, and the inertia breath a sixth")
{
    struct Expectation {
        int hp;
        int gravity;
        int inertia;
    };

    // どちらも上限は 200。遅鈍のブレスは体力の 1/6 になる
    const std::vector<Expectation> expectations{
        { 1, 1, 1 },
        { 100, 33, 16 },
        { 599, 199, 99 },
        { 600, 200, 100 },
        { 1200, 200, 200 },
        { 3000, 200, 200 },
    };

    for (const auto &[hp, gravity, inertia] : expectations) {
        CAPTURE(hp);
        CHECK_EQ(calc_breath_damage(MonsterAbilityType::BR_GRAV, hp), gravity);
        CHECK_EQ(calc_breath_damage(MonsterAbilityType::BR_INER, hp), inertia);
    }
}

TEST_CASE("The drain mana of a monster takes up to half of its level plus one")
{
    struct Expectation {
        int level;
        int max_amount;
    };

    const std::vector<Expectation> expectations{
        { 1, 1 },
        { 2, 2 },
        { 25, 13 },
        { 50, 26 },
        { 127, 64 },
    };

    for (const auto &[level, max_amount] : expectations) {
        CAPTURE(level);
        CHECK_EQ(calc_drain_mana_amount(level, DAM_MIN), 1);
        CHECK_EQ(calc_drain_mana_amount(level, DAM_MAX), max_amount);
    }
}
