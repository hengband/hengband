/*!
 * @file test-monrace-population.cpp
 * @brief モンスター種族の現在の存在数と所在階のテスト
 *
 * 数の増減、一覧の作り直しと、
 * 一覧に無い種族IDを拒むことを検証する。
 */

#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-population.h"
#include "system/monrace/monrace-populations.h"
#include "test/system/monrace-list-test-access.h"

#include <doctest/doctest.h>
#include <stdexcept>
#include <utility>

TEST_CASE("MonracePopulation keeps the numbers across a move")
{
    MonracePopulation source;
    source.set_max_number(4);
    source.set_current_number(2);
    source.set_floor_id(6);

    MonracePopulation destination;
    destination = std::move(source);

    CHECK_EQ(destination.get_max_number(), 4);
    CHECK_EQ(destination.get_current_number(), 2);
    CHECK_EQ(destination.get_floor_id(), 6);
}

TEST_CASE("MonracePopulation counts the monsters on the current floor")
{
    MonracePopulation population;
    CHECK_UNARY_FALSE(population.has_entity());

    population.increment_current_numbers();
    population.increment_current_numbers();
    CHECK_EQ(population.get_current_number(), 2);
    CHECK_UNARY(population.has_entity());

    population.decrement_current_numbers();
    CHECK_EQ(population.get_current_number(), 1);

    population.reset_current_numbers();
    CHECK_EQ(population.get_current_number(), 0);
    CHECK_UNARY_FALSE(population.has_entity());
}

TEST_CASE("MonracePopulation reduces the remaining count")
{
    MonracePopulation population;
    population.set_max_number(2);
    population.decrement_max_number();
    CHECK_EQ(population.get_max_number(), 1);

    population.kill_unique();
    CHECK_EQ(population.get_max_number(), 0);
}

TEST_CASE("MonracePopulations rebuilds every race and rejects an unknown id")
{
    test::MonraceListTestAccess monraces_access;
    auto &monraces = MonraceList::get_instance();
    auto &populations = MonracePopulations::get_instance();
    constexpr auto orc = static_cast<MonraceId>(1);
    constexpr auto troll = static_cast<MonraceId>(2);
    monraces.emplace(orc);
    monraces.emplace(troll);

    {
        auto &orc_population = populations.get_population(orc);
        orc_population.set_current_number(3);
        orc_population.set_max_number(4);
        orc_population.set_floor_id(12);
        populations.ensure(orc);
        CHECK_EQ(orc_population.get_current_number(), 3);
        CHECK_EQ(orc_population.get_floor_id(), 12);

        populations.reset_current_numbers();
        CHECK_EQ(orc_population.get_current_number(), 0);
        CHECK_EQ(orc_population.get_max_number(), 4);
        CHECK_EQ(orc_population.get_floor_id(), 12);
        CHECK_EQ(populations.get_population(troll).get_current_number(), 0);
    }

    populations.initialize();
    CHECK_EQ(populations.get_population(orc).get_max_number(), 0);
    CHECK_EQ(populations.get_population(orc).get_current_number(), 0);
    CHECK_EQ(populations.get_population(orc).get_floor_id(), 0);
    CHECK_UNARY(populations.contains(troll));

    CHECK_THROWS_AS(populations.get_population(static_cast<MonraceId>(-1)), std::runtime_error);
    CHECK_THROWS_AS(populations.get_population(static_cast<MonraceId>(9)), std::runtime_error);
}
