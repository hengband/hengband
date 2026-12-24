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
        auto &levels = PlayerLevel::get_instance();
        levels.assign_current(this->current_level);
        levels.assign_max_level(this->max_level);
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

TEST_CASE("PlayerLevel reset returns both levels to 1")
{
    const RestoreLevels restore;
    auto &levels = PlayerLevel::get_instance();
    CHECK_UNARY(levels.up());
    levels.reset();
    CHECK_EQ(levels.current(), 1);
    CHECK_EQ(levels.max_level(), 1);
    CHECK_UNARY_FALSE(levels.is_drained());
}

TEST_CASE("PlayerLevel up raises one level and reports a new maximum")
{
    const RestoreLevels restore;
    auto &levels = PlayerLevel::get_instance();
    levels.reset();
    CHECK_UNARY(levels.up());
    CHECK_EQ(levels.current(), 2);
    CHECK_EQ(levels.max_level(), 2);
    CHECK_UNARY(levels.up());
    CHECK_EQ(levels.current(), 3);
    CHECK_EQ(levels.max_level(), 3);

    levels.assign_current(1);
    CHECK_UNARY(levels.is_drained());
    CHECK_UNARY_FALSE(levels.up());
    CHECK_EQ(levels.current(), 2);
    CHECK_EQ(levels.max_level(), 3);
}

TEST_CASE("PlayerLevel down does not lower the reached maximum")
{
    const RestoreLevels restore;
    auto &levels = PlayerLevel::get_instance();
    levels.reset();
    levels.up();
    levels.up();
    levels.down();
    CHECK_EQ(levels.current(), 2);
    CHECK_EQ(levels.max_level(), 3);
    CHECK_UNARY(levels.is_drained());
}

TEST_CASE("PlayerLevel down at level 1 throws and keeps the level")
{
    const RestoreLevels restore;
    auto &levels = PlayerLevel::get_instance();
    levels.reset();
    CHECK_THROWS_AS(levels.down(), std::logic_error);
    CHECK_EQ(levels.current(), 1);
    CHECK_EQ(levels.max_level(), 1);
}

TEST_CASE("PlayerLevel raise_max_level_to_current aligns only an undershot maximum")
{
    const RestoreLevels restore;
    auto &levels = PlayerLevel::get_instance();
    levels.reset();
    levels.assign_current(4);
    levels.assign_max_level(2);
    CHECK_UNARY_FALSE(levels.is_drained());
    levels.raise_max_level_to_current();
    CHECK_EQ(levels.current(), 4);
    CHECK_EQ(levels.max_level(), 4);

    levels.assign_max_level(6);
    levels.raise_max_level_to_current();
    CHECK_EQ(levels.current(), 4);
    CHECK_EQ(levels.max_level(), 6);
    CHECK_UNARY(levels.is_drained());
}

TEST_CASE("PlayerLevel restore_current_to_max_level copies the reached maximum")
{
    const RestoreLevels restore;
    auto &levels = PlayerLevel::get_instance();
    levels.reset();
    levels.assign_max_level(6);
    levels.assign_current(4);
    levels.restore_current_to_max_level();
    CHECK_EQ(levels.current(), 6);
    CHECK_EQ(levels.max_level(), 6);
    CHECK_UNARY_FALSE(levels.is_drained());
}

TEST_CASE("PlayerLevel assign rejects a non-positive level and does not clamp a high value")
{
    const RestoreLevels restore;
    auto &levels = PlayerLevel::get_instance();
    levels.reset();
    levels.up();
    CHECK_THROWS_AS(levels.assign_current(0), SaveDataNotSupportedException);
    CHECK_THROWS_AS(levels.assign_current(-1), SaveDataNotSupportedException);
    CHECK_THROWS_AS(levels.assign_max_level(0), SaveDataNotSupportedException);
    CHECK_EQ(levels.current(), 2);
    CHECK_EQ(levels.max_level(), 2);

    levels.assign_current(PLAYER_MAX_MAX_LEVEL + 1);
    levels.assign_max_level(999);
    CHECK_EQ(levels.current(), PLAYER_MAX_MAX_LEVEL + 1);
    CHECK_EQ(levels.max_level(), 999);
}

TEST_CASE("ScopedLevels restores both levels and rejects a non-positive level")
{
    const RestoreLevels restore;
    auto &levels = PlayerLevel::get_instance();
    levels.reset();
    {
        const ScopedLevels scoped(4, 7);
        CHECK_EQ(levels.current(), 4);
        CHECK_EQ(levels.max_level(), 7);
    }
    CHECK_EQ(levels.current(), 1);
    CHECK_EQ(levels.max_level(), 1);
    CHECK_THROWS_AS(ScopedLevels(0, 2), SaveDataNotSupportedException);
    CHECK_THROWS_AS(ScopedLevels(2, 0), SaveDataNotSupportedException);
    CHECK_EQ(levels.current(), 1);
    CHECK_EQ(levels.max_level(), 1);
}
