/*!
 * @file test-player-level.cpp
 * @brief PlayerLevel と ScopedLevels のテスト
 */

#include "system/angband-exceptions.h"
#include "system/player/player-level.h"
#include <doctest/doctest.h>
#include <stdexcept>

namespace {

/*!
 * @brief テストが変えたレベルを、スコープを抜けるときに戻す
 */
class RestoreLevels {
public:
    RestoreLevels()
        : current_level(PlayerLevel::get_instance().current())
        , max_level(PlayerLevel::get_instance().max_level())
    {
    }

    ~RestoreLevels()
    {
        auto &pl = PlayerLevel::get_instance();
        pl.assign_current(this->current_level);
        pl.assign_max_level(this->max_level);
    }

    RestoreLevels(const RestoreLevels &) = delete;
    RestoreLevels(RestoreLevels &&) = delete;
    RestoreLevels &operator=(const RestoreLevels &) = delete;
    RestoreLevels &operator=(RestoreLevels &&) = delete;

private:
    int current_level;
    int max_level;
};

}

TEST_CASE("PlayerLevel reset returns current and max to 1")
{
    const RestoreLevels restore;
    auto &pl = PlayerLevel::get_instance();
    CHECK_UNARY(pl.up());
    pl.reset();
    CHECK_EQ(pl.current(), 1);
    CHECK_EQ(pl.max_level(), 1);
    CHECK_UNARY_FALSE(pl.is_drained());
}

TEST_CASE("PlayerLevel up raises one level and reports a new maximum")
{
    const RestoreLevels restore;
    auto &pl = PlayerLevel::get_instance();
    pl.reset();
    CHECK_UNARY(pl.up());
    CHECK_EQ(pl.current(), 2);
    CHECK_EQ(pl.max_level(), 2);
    CHECK_UNARY(pl.up());
    CHECK_EQ(pl.current(), 3);
    CHECK_EQ(pl.max_level(), 3);

    pl.assign_current(1);
    CHECK_UNARY(pl.is_drained());
    CHECK_UNARY_FALSE(pl.up());
    CHECK_EQ(pl.current(), 2);
    CHECK_EQ(pl.max_level(), 3);
}

TEST_CASE("PlayerLevel down does not lower the reached maximum")
{
    const RestoreLevels restore;
    auto &pl = PlayerLevel::get_instance();
    pl.reset();
    pl.up();
    pl.up();
    pl.down();
    CHECK_EQ(pl.current(), 2);
    CHECK_EQ(pl.max_level(), 3);
    CHECK_UNARY(pl.is_drained());
}

TEST_CASE("PlayerLevel down at level 1 throws and keeps the level")
{
    const RestoreLevels restore;
    auto &pl = PlayerLevel::get_instance();
    pl.reset();
    CHECK_THROWS_AS(pl.down(), std::logic_error);
    CHECK_EQ(pl.current(), 1);
    CHECK_EQ(pl.max_level(), 1);
}

TEST_CASE("PlayerLevel raise_max_level_to_current aligns only an undershot maximum")
{
    const RestoreLevels restore;
    auto &pl = PlayerLevel::get_instance();
    pl.reset();
    pl.assign_current(4);
    pl.assign_max_level(2);
    CHECK_UNARY_FALSE(pl.is_drained());
    pl.raise_max_level_to_current();
    CHECK_EQ(pl.current(), 4);
    CHECK_EQ(pl.max_level(), 4);

    pl.assign_max_level(6);
    pl.raise_max_level_to_current();
    CHECK_EQ(pl.current(), 4);
    CHECK_EQ(pl.max_level(), 6);
    CHECK_UNARY(pl.is_drained());
}

TEST_CASE("PlayerLevel restore_current_to_max_level copies the reached maximum")
{
    const RestoreLevels restore;
    auto &pl = PlayerLevel::get_instance();
    pl.reset();
    pl.assign_max_level(6);
    pl.assign_current(4);
    pl.restore_current_to_max_level();
    CHECK_EQ(pl.current(), 6);
    CHECK_EQ(pl.max_level(), 6);
    CHECK_UNARY_FALSE(pl.is_drained());
}

TEST_CASE("PlayerLevel assign rejects a non-positive level and does not clamp a high value")
{
    const RestoreLevels restore;
    auto &pl = PlayerLevel::get_instance();
    pl.reset();
    pl.up();
    CHECK_THROWS_AS(pl.assign_current(0), SaveDataNotSupportedException);
    CHECK_THROWS_AS(pl.assign_current(-1), SaveDataNotSupportedException);
    CHECK_THROWS_AS(pl.assign_max_level(0), SaveDataNotSupportedException);
    CHECK_EQ(pl.current(), 2);
    CHECK_EQ(pl.max_level(), 2);

    pl.assign_current(PLAYER_MAX_MAX_LEVEL + 1);
    pl.assign_max_level(999);
    CHECK_EQ(pl.current(), PLAYER_MAX_MAX_LEVEL + 1);
    CHECK_EQ(pl.max_level(), 999);
}

TEST_CASE("PlayerLevel pseudo_monster_level converts the current level")
{
    const RestoreLevels restore;
    auto &pl = PlayerLevel::get_instance();
    pl.reset();
    CHECK_EQ(pl.pseudo_monster_level(), 1);

    pl.assign_current(10);
    CHECK_EQ(pl.pseudo_monster_level(), 7);
}

TEST_CASE("ScopedLevels restores current and max and rejects a non-positive value")
{
    const RestoreLevels restore;
    auto &pl = PlayerLevel::get_instance();
    pl.reset();
    {
        const ScopedLevels scoped_levels(4, 7);
        CHECK_EQ(pl.current(), 4);
        CHECK_EQ(pl.max_level(), 7);
    }
    CHECK_EQ(pl.current(), 1);
    CHECK_EQ(pl.max_level(), 1);
    CHECK_THROWS_AS(ScopedLevels(0, 2), SaveDataNotSupportedException);
    CHECK_THROWS_AS(ScopedLevels(2, 0), SaveDataNotSupportedException);
    CHECK_EQ(pl.current(), 1);
    CHECK_EQ(pl.max_level(), 1);
}
