/*!
 * @file test-dice.cpp
 * @brief Diceクラスのテスト
 *
 * ダイスの生成・文字列との相互変換・出目の計算を検証する。
 * ダメージ計算の土台であり、定義ファイルの読込 (info_set_dice) も
 * Dice::parse に依存しているため、境界値と異常系を重点的に確かめる。
 */

#include "util/dice.h"

#include "test/scoped-rng.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

TEST_CASE("Dice is invalid just after default construction")
{
    const Dice dice;

    CHECK_EQ(dice.num, 0);
    CHECK_EQ(dice.sides, 0);
    CHECK_UNARY_FALSE(dice.is_valid());
}

TEST_CASE("Dice holds the number and the sides given")
{
    const Dice dice(3, 5);

    CHECK_EQ(dice.num, 3);
    CHECK_EQ(dice.sides, 5);
    CHECK_UNARY(dice.is_valid());
}

TEST_CASE("Dice is valid only when both the number and the sides are positive")
{
    // 1個1面が振れる最小のダイス
    CHECK_UNARY(Dice(1, 1).is_valid());

    CHECK_UNARY_FALSE(Dice(0, 6).is_valid());
    CHECK_UNARY_FALSE(Dice(6, 0).is_valid());
    CHECK_UNARY_FALSE(Dice(-1, 6).is_valid());
    CHECK_UNARY_FALSE(Dice(6, -1).is_valid());
}

TEST_CASE("Dice compares equal only when both the number and the sides match")
{
    CHECK_EQ(Dice(3, 5), Dice(3, 5));
    CHECK_NE(Dice(3, 5), Dice(5, 3));
    CHECK_NE(Dice(3, 5), Dice(3, 6));
    CHECK_NE(Dice(3, 5), Dice(4, 5));
}

TEST_CASE("Dice::parse builds a dice from the NdM notation")
{
    CHECK_EQ(Dice::parse("3d5"), Dice(3, 5));
    CHECK_EQ(Dice::parse("1d1"), Dice(1, 1));

    // 複数桁
    CHECK_EQ(Dice::parse("10d100"), Dice(10, 100));
}

TEST_CASE("Dice::parse rejects a malformed string")
{
    // 'd' で2つに分割できない
    CHECK_THROWS_AS(Dice::parse("3"), std::runtime_error);
    CHECK_THROWS_AS(Dice::parse("35"), std::runtime_error);
    CHECK_THROWS_AS(Dice::parse("3d5d7"), std::runtime_error);

    // 'd' の前後が整数として読めない
    CHECK_THROWS_AS(Dice::parse("3d"), std::runtime_error);
    CHECK_THROWS_AS(Dice::parse("d5"), std::runtime_error);
    CHECK_THROWS_AS(Dice::parse("d"), std::runtime_error);
    CHECK_THROWS_AS(Dice::parse("dice"), std::runtime_error);

    // 空文字列
    CHECK_THROWS_AS(Dice::parse(""), std::runtime_error);

    // intに収まらない値もruntime_errorになる
    CHECK_THROWS_AS(Dice::parse("99999999999d6"), std::runtime_error);
}

TEST_CASE("Dice::parse rejects unconsumed characters in either integer")
{
    for (const auto *text : { "3d5junk", "3junkd5", "3d5.7", "3.7d5", "0x3d5", "3d0x5", "3d5 7", "3 7d5", "3d5 junk", "3 junkd5" }) {
        CAPTURE(text);
        CHECK_THROWS_AS(Dice::parse(text), std::runtime_error);
    }

    CHECK_THROWS_AS(Dice::parse(std::string("3d5\0junk", 8)), std::runtime_error);
    CHECK_THROWS_AS(Dice::parse(std::string("3\0junkd5", 8)), std::runtime_error);
    CHECK_THROWS_AS(Dice::parse(std::string("3d5\0", 4)), std::runtime_error);
    CHECK_THROWS_AS(Dice::parse(std::string("3\0d5", 4)), std::runtime_error);
}

TEST_CASE("Dice::parse rejects plus signs and ASCII whitespace around integers")
{
    for (const auto *text : { "+3d5", "3d+5", "+3d+5" }) {
        CAPTURE(text);
        CHECK_THROWS_AS(Dice::parse(text), std::runtime_error);
    }
    for (const auto whitespace : { ' ', '\t', '\n', '\r', '\f', '\v' }) {
        CAPTURE(static_cast<int>(whitespace));
        const std::string padding(1, whitespace);
        CHECK_THROWS_AS(Dice::parse(padding + "3d5"), std::runtime_error);
        CHECK_THROWS_AS(Dice::parse("3" + padding + "d5"), std::runtime_error);
        CHECK_THROWS_AS(Dice::parse("3d" + padding + "5"), std::runtime_error);
        CHECK_THROWS_AS(Dice::parse("3d5" + padding), std::runtime_error);
    }
}

TEST_CASE("Dice::parse accepts the int boundaries and rejects overflow in either integer")
{
    const auto minimum = std::numeric_limits<int>::min();
    const auto maximum = std::numeric_limits<int>::max();
    CHECK_EQ(Dice::parse(Dice::to_string(minimum, maximum)), Dice(minimum, maximum));
    CHECK_EQ(Dice::parse(Dice::to_string(maximum, minimum)), Dice(maximum, minimum));

    const auto positive_overflow = std::to_string(static_cast<int64_t>(maximum) + 1);
    const auto negative_overflow = std::to_string(static_cast<int64_t>(minimum) - 1);
    for (const auto &overflow : { positive_overflow, negative_overflow }) {
        CAPTURE(overflow);
        CHECK_THROWS_AS(Dice::parse(overflow + "d6"), std::runtime_error);
        CHECK_THROWS_AS(Dice::parse("3d" + overflow), std::runtime_error);
    }
}

TEST_CASE("Dice::parse does not check whether the dice is valid")
{
    // parse が見るのは 'd' で2つに分割でき、前後がそれぞれ整数として読めることまで。
    // 振れる値かどうかは is_valid() で別に判定する契約になっている。
    // 定義ファイルには実際に "0d0" が書かれている (BaseitemDefinitions.jsonc) ため、
    // parse が非正値を拒否するようにすると定義ファイルの読込が失敗する
    const auto no_dice = Dice::parse("0d0");
    CHECK_EQ(no_dice, Dice(0, 0));
    CHECK_UNARY_FALSE(no_dice.is_valid());

    const auto zero_num = Dice::parse("0d6");
    CHECK_EQ(zero_num, Dice(0, 6));
    CHECK_UNARY_FALSE(zero_num.is_valid());

    const auto negative_num = Dice::parse("-1d6");
    CHECK_EQ(negative_num, Dice(-1, 6));
    CHECK_UNARY_FALSE(negative_num.is_valid());

    const auto negative_sides = Dice::parse("3d-5");
    CHECK_EQ(negative_sides, Dice(3, -5));
    CHECK_UNARY_FALSE(negative_sides.is_valid());

    CHECK_EQ(Dice::parse("-3d-5"), Dice(-3, -5));
}

TEST_CASE("Dice::to_string builds the NdM notation")
{
    CHECK_EQ(Dice::to_string(3, 5), "3d5");
    CHECK_EQ(Dice(10, 100).to_string(), "10d100");
}

TEST_CASE("Dice survives a round trip through its string notation")
{
    for (const auto &dice : { Dice(1, 1), Dice(3, 5), Dice(10, 100) }) {
        CAPTURE(dice.to_string());

        CHECK_EQ(Dice::parse(dice.to_string()), dice);
    }
}

TEST_CASE("Dice::maxroll returns the sum of the maximum pips")
{
    CHECK_EQ(Dice::maxroll(3, 5), 15);
    CHECK_EQ(Dice(3, 5).maxroll(), 15);
    CHECK_EQ(Dice(1, 1).maxroll(), 1);
}

TEST_CASE("Dice::expected_value returns the average of the sum")
{
    // 面数に 1 を足して 2 で割るので、結果は double である。
    // 1d6 の期待値 3.5 のように整数で表せない値もある。
    // 相対誤差 0.001 までを一致とみなす。
    CHECK_EQ(Dice::expected_value(1, 6), doctest::Approx(3.5).epsilon(0.001));
    CHECK_EQ(Dice(1, 6).expected_value(), doctest::Approx(3.5).epsilon(0.001));

    CHECK_EQ(Dice(3, 5).expected_value(), doctest::Approx(9.0).epsilon(0.001));
    CHECK_EQ(Dice(1, 1).expected_value(), doctest::Approx(1.0).epsilon(0.001));

    // 5d2 は 7.5。整数へ切り捨てる関数と、ここで割る関数が別々に壊れても気づけるようにする。
    CHECK_EQ(Dice::expected_value(5, 2), doctest::Approx(7.5).epsilon(0.001));
    CHECK_EQ(Dice(5, 2).expected_value(), doctest::Approx(7.5).epsilon(0.001));
    CHECK_EQ(Dice(5, 2).floored_expected_value(), 7);

    // ダイス数が 0 の期待値は 0。面が 1 枚でも数だけ掛かる。
    CHECK_EQ(Dice::expected_value(0, 6), doctest::Approx(0.0).epsilon(0.001));
    CHECK_EQ(Dice::expected_value(4, 1), doctest::Approx(4.0).epsilon(0.001));
}

TEST_CASE("Dice::floored_expected_value truncates the fraction of the average")
{
    // 1d2 の期待値 1.5 の小数部を切り捨てて 1
    CHECK_EQ(Dice(1, 2).floored_expected_value(), 1);

    // 割り切れる場合は期待値と一致する
    CHECK_EQ(Dice(3, 5).floored_expected_value(), 9);
    CHECK_EQ(Dice(1, 1).floored_expected_value(), 1);
}

TEST_CASE("Dice::floored_expected_value multiplies before truncating")
{
    // 倍率は切り捨ての前に掛ける。1.5 * 2 = 3 であり、
    // 切り捨ててから掛けた 1 * 2 = 2 にはならない
    CHECK_EQ(Dice(1, 2).floored_expected_value_multiplied_by(2), 3);
    CHECK_EQ(Dice::floored_expected_value(1, 2, 2), 3);

    // 倍率1は倍率を指定しない場合と同じ。ただし互いを比べると両辺が同じ静的関数へ
    // 委譲するため、式を壊しても一緒に動いて必ず成立する。リテラルで固定する
    CHECK_EQ(Dice(1, 2).floored_expected_value_multiplied_by(1), 1);
    CHECK_EQ(Dice(3, 5).floored_expected_value_multiplied_by(1), 9);

    CHECK_EQ(Dice(3, 5).floored_expected_value_multiplied_by(10), 90);
}

namespace {

//! ダイスを指定回数振り、出目の合計の最小値と最大値を返す
std::pair<int, int> roll_repeatedly(const Dice &dice, int count)
{
    auto min_result = std::numeric_limits<int>::max();
    auto max_result = std::numeric_limits<int>::min();

    for (auto i = 0; i < count; i++) {
        const auto result = dice.roll();
        min_result = std::min(min_result, result);
        max_result = std::max(max_result, result);
    }

    return { min_result, max_result };
}

}

TEST_CASE("Dice::roll stays within the range of the possible sums")
{
    const auto restore_rng = test::scoped_rng();

    // is_valid() が真になるダイスに限った契約。非正値のダイスは
    // 出目が maxroll() を超えることがある (後続のテストで固定している)
    for (const auto &dice : { Dice(1, 1), Dice(1, 6), Dice(3, 5), Dice(10, 100) }) {
        CAPTURE(dice.to_string());

        // 構造化束縛の変数は CAPTURE (ラムダで対象を包む) に渡せない処理系
        // (clang 15以前) があるため、通常の変数で受ける
        const auto results = roll_repeatedly(dice, 1000);
        const auto min_result = results.first;
        const auto max_result = results.second;

        CHECK_GE(min_result, dice.num);
        CHECK_LE(max_result, dice.maxroll());
    }
}

TEST_CASE("Dice::roll reaches both ends of its range")
{
    const auto restore_rng = test::scoped_rng();

    // 十分な回数振れば両端の出目が出る。片方しか出ない場合は
    // 出目の範囲が1つずれている
    const Dice dice(1, 6);
    const auto results = roll_repeatedly(dice, 1000);
    const auto min_result = results.first;
    const auto max_result = results.second;

    CHECK_EQ(min_result, 1);
    CHECK_EQ(max_result, dice.sides);
}

TEST_CASE("Dice::roll of a single sided dice always returns the number of the dice")
{
    const auto restore_rng = test::scoped_rng();

    CHECK_EQ(Dice(1, 1).roll(), 1);
    CHECK_EQ(Dice(5, 1).roll(), 5);
    CHECK_EQ(Dice::roll(5, 1), 5);
}

TEST_CASE("Dice::roll sums the pips of the dice one by one")
{
    const auto restore_rng = test::scoped_rng();

    // 3d5 は「1個の出目を3倍したもの」ではなく「3個の独立した出目の和」。
    // 前者だと出目は必ず3の倍数 (3, 6, 9, 12, 15) になり、
    // 合計の範囲は 3〜15 のままなので範囲を見るテストでは区別できない
    const Dice dice(3, 5);

    auto has_non_multiple = false;
    for (auto i = 0; i < 1000; i++) {
        if (dice.roll() % 3 != 0) {
            has_non_multiple = true;
            break;
        }
    }

    CHECK_UNARY(has_non_multiple);
}

TEST_CASE("Dice::roll does not reject a dice which is not valid")
{
    const auto restore_rng = test::scoped_rng();

    // parse は "0d0" や "-1d6" を通すため (Dice::parse のテストを参照)、
    // 振れないダイスが実際に roll() まで届く。振っても例外にはならない

    // ダイス数が0以下なら合計を足し込むループが回らず0
    CHECK_EQ(Dice(0, 0).roll(), 0);
    CHECK_EQ(Dice(0, 6).roll(), 0);
    CHECK_EQ(Dice(-1, 6).roll(), 0);

    // 面数0は randint1(0) が 1 を返す (term/z-rand.h の randnum1) ため、
    // 出目の合計はダイス数と等しくなる。maxroll() は 0 なので、
    // このダイスに限り出目が maxroll() を超える
    CHECK_EQ(Dice(6, 0).roll(), 6);
    CHECK_EQ(Dice(6, 0).maxroll(), 0);
}
