/*!
 * @file test-scene-monster-mute.cpp
 * @brief モンスターBGMを止める期限のテスト
 */

#include "main/scene-monster-mute.h"
#include "util/finalizer.h"

#include <doctest/doctest.h>

TEST_CASE("SceneMonsterMute holds a wall-clock deadline")
{
    auto &mute = SceneMonsterMute::get_instance();
    mute.mute_for(0, 0);
    const auto restore = util::make_finalizer([&mute] { mute.mute_for(0, 0); });

    SUBCASE("a zero deadline is not muted")
    {
        CHECK_UNARY_FALSE(mute.is_muted(0));
        CHECK_UNARY_FALSE(mute.is_muted(1000));
    }

    SUBCASE("mute lasts until the deadline and not on it")
    {
        mute.mute_for(2, 1000);
        CHECK_UNARY(mute.is_muted(1000));
        CHECK_UNARY(mute.is_muted(1001));
        CHECK_UNARY_FALSE(mute.is_muted(1002));
    }

    SUBCASE("a later mute_for replaces the deadline")
    {
        mute.mute_for(100, 1000);
        mute.mute_for(1, 1000);
        CHECK_UNARY(mute.is_muted(1000));
        CHECK_UNARY_FALSE(mute.is_muted(1001));
    }
}
