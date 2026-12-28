/*!
 * @file test-death-spell-backlash.cpp
 * @brief 暗黒の呪文に失敗したときの逆流の、巻ごとの害のテスト
 */

#include "spell-realm/death-spell-backlash.h"
#include "util/dice.h"
#include <doctest/doctest.h>

TEST_CASE("DeathSpellBacklash::get_damage_dice adds a die for each book")
{
    CHECK_EQ(DeathSpellBacklash(0, 2).get_damage_dice(), Dice(1, 6));
    CHECK_EQ(DeathSpellBacklash(1, 8).get_damage_dice(), Dice(2, 6));
    CHECK_EQ(DeathSpellBacklash(2, 16).get_damage_dice(), Dice(3, 6));
    CHECK_EQ(DeathSpellBacklash(3, 24).get_damage_dice(), Dice(4, 6));
}

TEST_CASE("DeathSpellBacklash::causes_confusion starts at the second book")
{
    CHECK_UNARY_FALSE(DeathSpellBacklash(0, 7).causes_confusion());
    CHECK_UNARY(DeathSpellBacklash(1, 8).causes_confusion());
    CHECK_UNARY(DeathSpellBacklash(2, 16).causes_confusion());
    CHECK_UNARY(DeathSpellBacklash(3, 31).causes_confusion());
}

TEST_CASE("DeathSpellBacklash::get_exp_loss_odds spares the first book")
{
    CHECK_UNARY_FALSE(DeathSpellBacklash(0, 2).get_exp_loss_odds().has_value());
    CHECK_UNARY_FALSE(DeathSpellBacklash(0, 7).get_exp_loss_odds().has_value());
}

TEST_CASE("DeathSpellBacklash::get_exp_loss_odds rises from one in six to one in three at the third book")
{
    const auto second_book_odds = DeathSpellBacklash(1, 15).get_exp_loss_odds();
    REQUIRE_UNARY(second_book_odds.has_value());
    CHECK_EQ(*second_book_odds, 6);

    const auto third_book_odds = DeathSpellBacklash(2, 16).get_exp_loss_odds();
    REQUIRE_UNARY(third_book_odds.has_value());
    CHECK_EQ(*third_book_odds, 3);

    const auto fourth_book_odds = DeathSpellBacklash(3, 31).get_exp_loss_odds();
    REQUIRE_UNARY(fourth_book_odds.has_value());
    CHECK_EQ(*fourth_book_odds, 3);
}

TEST_CASE("DeathSpellBacklash::get_exp_loss is 250 times the spell id")
{
    CHECK_EQ(DeathSpellBacklash(1, 8).get_exp_loss(), 2000);
    CHECK_EQ(DeathSpellBacklash(1, 15).get_exp_loss(), 3750);
    CHECK_EQ(DeathSpellBacklash(2, 16).get_exp_loss(), 4000);
    CHECK_EQ(DeathSpellBacklash(2, 23).get_exp_loss(), 5750);
    CHECK_EQ(DeathSpellBacklash(3, 24).get_exp_loss(), 6000);
    CHECK_EQ(DeathSpellBacklash(3, 31).get_exp_loss(), 7750);
}

TEST_CASE("DeathSpellBacklash::can_lower_constitution starts at the third book")
{
    CHECK_UNARY_FALSE(DeathSpellBacklash(0, 7).can_lower_constitution());
    CHECK_UNARY_FALSE(DeathSpellBacklash(1, 15).can_lower_constitution());
    CHECK_UNARY(DeathSpellBacklash(2, 16).can_lower_constitution());
    CHECK_UNARY(DeathSpellBacklash(3, 24).can_lower_constitution());
}

TEST_CASE("DeathSpellBacklash::can_blast_sanity is limited to the fourth book")
{
    CHECK_UNARY_FALSE(DeathSpellBacklash(0, 7).can_blast_sanity());
    CHECK_UNARY_FALSE(DeathSpellBacklash(1, 15).can_blast_sanity());
    CHECK_UNARY_FALSE(DeathSpellBacklash(2, 23).can_blast_sanity());
    CHECK_UNARY(DeathSpellBacklash(3, 24).can_blast_sanity());
}
