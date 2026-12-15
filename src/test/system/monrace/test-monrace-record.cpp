/*!
 * @file test-monrace-record.cpp
 * @brief モンスター種族のプレイ中の記録 (MonraceRecord) のテスト
 *
 * 撃破レベルと撃破時刻を消すこと (clear_defeat()) と、
 * int に入らない撃破時刻をそのまま保てることを検証する。
 */

#include "system/monrace/monrace-record.h"

#include <doctest/doctest.h>

TEST_CASE("MonraceRecord::has_defeat() requires both the level and the time")
{
    MonraceRecord record;

    SUBCASE("both are recorded")
    {
        record.set_defeat_level(25);
        record.set_defeat_time(3661);
        CHECK_UNARY(record.has_defeat());
        CHECK_EQ(record.get_defeat_level(), 25);
        CHECK_EQ(record.get_defeat_time(), 3661);
    }

    SUBCASE("the defeat level is zero")
    {
        record.set_defeat_level(0);
        record.set_defeat_time(3661);
        CHECK_UNARY_FALSE(record.has_defeat());
    }

    SUBCASE("the defeat time is zero")
    {
        record.set_defeat_level(25);
        record.set_defeat_time(0);
        CHECK_UNARY_FALSE(record.has_defeat());
    }
}

TEST_CASE("MonraceRecord::set_defeat_time() keeps a time larger than the maximum int")
{
    // 30億は int の最大値より大きい。引数が int だと、この値は収まらない。
    MonraceRecord record;
    record.set_defeat_level(25);
    record.set_defeat_time(3000000000);

    CHECK_UNARY(record.has_defeat());
    CHECK_EQ(record.get_defeat_time(), 3000000000);
}

TEST_CASE("MonraceRecord::clear_defeat() clears the recorded level and time")
{
    MonraceRecord record;
    record.set_defeat_level(25);
    record.set_defeat_time(3661);

    record.clear_defeat();

    CHECK_UNARY_FALSE(record.has_defeat());
    CHECK_EQ(record.get_defeat_level(), 0);
    CHECK_EQ(record.get_defeat_time(), 0);
}

TEST_CASE("MonraceRecord::reset_all() clears the recorded defeat")
{
    MonraceRecord record;
    record.set_defeat_level(25);
    record.set_defeat_time(3661);

    record.reset_all();

    CHECK_UNARY_FALSE(record.has_defeat());
    CHECK_EQ(record.get_defeat_level(), 0);
    CHECK_EQ(record.get_defeat_time(), 0);
}
