/*!
 * @file test-eldritch-horror.cpp
 * @brief エルドリッチホラーへの耐性の確率のテスト
 */

#include "player-info/race-info.h"
#include "player/eldritch-horror.h"
#include <doctest/doctest.h>

TEST_CASE("EldritchHorrorResistance::calc_percent gives no resistance to the living without the timed effect")
{
    CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::LIVING, false, 50, false), 0);
    CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::LIVING, false, 50, true), 0);
    CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::NONLIVING, false, 50, false), 0);
    CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::NONLIVING, false, 50, true), 0);
}

TEST_CASE("EldritchHorrorResistance::calc_percent gives the timed effect the same chance as the undead")
{
    for (const auto level : { 1, 25, 30, 40, 50 }) {
        CAPTURE(level);
        const auto undead_seen = EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::UNDEAD, false, level, false);
        const auto undead_nightmare = EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::UNDEAD, false, level, true);
        CHECK_EQ(undead_seen, 25 + level);
        CHECK_EQ(undead_nightmare, 10 + level);
        CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::LIVING, true, level, false), undead_seen);
        CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::LIVING, true, level, true), undead_nightmare);
        CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::NONLIVING, true, level, false), undead_seen);
        CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::NONLIVING, true, level, true), undead_nightmare);
    }
}

TEST_CASE("EldritchHorrorResistance::calc_percent does not stack the timed effect on the races that resist")
{
    for (const auto has_timed_resistance : { false, true }) {
        CAPTURE(has_timed_resistance);
        CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::UNDEAD, has_timed_resistance, 30, false), 55);
        CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::UNDEAD, has_timed_resistance, 30, true), 40);
        CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::DEMON, has_timed_resistance, 30, false), 100);
        CHECK_EQ(EldritchHorrorResistance::calc_percent(PlayerRaceLifeType::DEMON, has_timed_resistance, 30, true), 50);
    }
}
