/*!
 * @file test-snatcher-body.cpp
 * @date 2026/12/20
 * @brief 憑依術師の身体 (mind/snatcher-body.cpp) のテスト
 *
 * ヒットダイスの式と、装備できない部位の数に応じて身体から得られるものが決まることを確かめる。
 */

#include "inventory/inventory-slot-types.h"
#include "mind/snatcher-body.h"
#include "system/monrace/monrace-definition.h"
#include <doctest/doctest.h>

// 身体のヒットダイス (基本5、平均HPが約1.48倍ごとに+1、ほか)
TEST_CASE("SnatcherBody::calc_hit_dice: base is 5 and rises by 1 for each 1.48x of average HP")
{
    // 最初の身体の見習戦士 (平均HP 22、魔法なし): 5 + 魔法なしの+1 = 6 (職業の分2を足して8)
    CHECK_EQ(SnatcherBody::calc_hit_dice(22, false, true, 0), 6);

    // 最上位のドラゴン (パワー・ワイアーム 平均HP 6216、シンボル補正+10の半分): 5 + 14 + 9 + 5 = 33
    CHECK_EQ(SnatcherBody::calc_hit_dice(6216, false, false, 10), 33);

    // ユニークは、平均HPによる加算が半分になる (÷1332)
    CHECK_EQ(SnatcherBody::calc_hit_dice(1332, true, false, 0), 16);

    // ユニークには、魔法なしの+1は付かない
    CHECK_EQ(SnatcherBody::calc_hit_dice(22, true, true, 0), 5);
}

// シンボル補正は移植元の半分を、0の方へ切り捨てて加算する
TEST_CASE("SnatcherBody::calc_hit_dice: symbol bonus is half of the original, truncated toward zero")
{
    // 平均HP 20、魔法あり: 補正なしで5
    CHECK_EQ(SnatcherBody::calc_hit_dice(20, false, false, 0), 5);
    CHECK_EQ(SnatcherBody::calc_hit_dice(20, false, false, 10), 10); // D: +10 -> +5
    CHECK_EQ(SnatcherBody::calc_hit_dice(20, false, false, 8), 9); // d, M: +8 -> +4
    CHECK_EQ(SnatcherBody::calc_hit_dice(20, false, false, 2), 6); // P T U g Z: +2 -> +1
    CHECK_EQ(SnatcherBody::calc_hit_dice(20, false, false, 1), 5); // +1 -> 0 (切り捨て)
    CHECK_EQ(SnatcherBody::calc_hit_dice(20, false, false, -1), 5); // -1 -> 0 (0の方へ切り捨て)
    CHECK_EQ(SnatcherBody::calc_hit_dice(20, false, false, -2), 4); // y: -2 -> -1
    CHECK_EQ(SnatcherBody::calc_hit_dice(20, false, false, -12), -1); // e: -12 -> -6
}

// 平均HPが大きいほど、ヒットダイスは(減らずに)増える
TEST_CASE("SnatcherBody::calc_hit_dice: never decreases as average HP grows")
{
    auto previous = SnatcherBody::calc_hit_dice(1, false, false, 0);
    auto is_monotonic = true;
    for (auto average_hp = 2; average_hp <= 20000; average_hp++) {
        const auto current = SnatcherBody::calc_hit_dice(average_hp, false, false, 0);
        is_monotonic &= (current >= previous);
        previous = current;
    }

    CHECK_UNARY(is_monotonic);
}

namespace {
SnatcherBody make_body(MonraceDefinition &monrace, char symbol, int speed = 110, int ac = 0)
{
    monrace.symbol_definition.character = symbol;
    monrace.speed = static_cast<byte>(speed);
    monrace.ac = static_cast<int16_t>(ac);
    return SnatcherBody(monrace);
}
}

// 装備できない部位の数で、身体から得られるものの段階が決まる
TEST_CASE("SnatcherBody: the number of unwieldable slots decides what the body grants")
{
    MonraceDefinition monrace;

    // 人間型 (p): 全ての部位に装備できる。耐性も打撃も得られない
    const auto human = make_body(monrace, 'p');
    CHECK_EQ(human.count_unwieldable_slots(), 0);
    CHECK_UNARY_FALSE(human.has_resistance_traits());
    CHECK_UNARY_FALSE(human.has_combat_traits());

    // 上級デーモン (U): 鎧と上着だけ装備できない。耐性は得られるが、打撃は得られない
    const auto demon = make_body(monrace, 'U');
    CHECK_EQ(demon.count_unwieldable_slots(), 2);
    CHECK_UNARY(demon.has_resistance_traits());
    CHECK_UNARY_FALSE(demon.has_combat_traits());

    // ドラゴン (D): 装備できない部位が4つ以上。打撃・加速も得られる
    const auto dragon = make_body(monrace, 'D');
    CHECK_GE(dragon.count_unwieldable_slots(), SnatcherBody::COMBAT_TRAITS_MIN_UNWIELDABLE_SLOTS);
    CHECK_UNARY(dragon.has_resistance_traits());
    CHECK_UNARY(dragon.has_combat_traits());

    // 表にないシンボルは、光源以外の全部位が装備できない
    const auto unknown = make_body(monrace, '#');
    CHECK_UNARY(unknown.has_combat_traits());
}

// 光源は、どの身体でも装備できる
TEST_CASE("SnatcherBody: any body can wield a light source")
{
    MonraceDefinition monrace;
    for (const auto symbol : { 'p', 'U', 'D', 'b', '#' }) {
        CHECK_UNARY(make_body(monrace, symbol).can_wield(INVEN_LITE));
    }
}

// 加速は獣型だけが得られ、体の速度の半分になる
TEST_CASE("SnatcherBody: only beast-like bodies grant speed, which is half of the body speed")
{
    MonraceDefinition monrace;
    CHECK_EQ(make_body(monrace, 'p', 150).get_speed_bonus(), 0); // 人間型は、速くても加速を得ない
    CHECK_EQ(make_body(monrace, 'U', 150).get_speed_bonus(), 0); // 中間も得ない
    CHECK_EQ(make_body(monrace, 'D', 130).get_speed_bonus(), 10);
    CHECK_EQ(make_body(monrace, 'D', 100).get_speed_bonus(), -5); // 遅い体は、遅くなる
}

// ACは、装備できない防具の数 / 5 だけ、身体のACを得る
TEST_CASE("SnatcherBody: AC bonus is the number of unwieldable armor slots / 5 of the body AC")
{
    MonraceDefinition monrace;
    CHECK_EQ(make_body(monrace, 'p', 110, 100).get_ac_bonus(), 0); // 防具を全て装備できる
    CHECK_EQ(make_body(monrace, 'U', 110, 100).get_ac_bonus(), 40); // 鎧と上着の2/5
    CHECK_EQ(make_body(monrace, 'D', 110, 100).get_ac_bonus(), 100); // 防具5部位とも装備できない
    CHECK_EQ(make_body(monrace, 'D', 110, 0).get_ac_bonus(), 0);
}

// レベルの上限は、身体のレベル + 10 で、最大50
TEST_CASE("SnatcherBody: max level is the body level + 10, capped at 50")
{
    MonraceDefinition monrace;
    monrace.level = 5;
    CHECK_EQ(SnatcherBody(monrace).get_max_level(), 15);
    monrace.level = 40;
    CHECK_EQ(SnatcherBody(monrace).get_max_level(), 50);
    monrace.level = 80;
    CHECK_EQ(SnatcherBody(monrace).get_max_level(), 50);
}
