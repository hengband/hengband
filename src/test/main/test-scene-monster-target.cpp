/*!
 * @file test-scene-monster-target.cpp
 * @brief モンスターBGMの対象を覚えるクラスのテスト
 */

#include "main/scene-monster-mute.h"
#include "main/scene-monster-target.h"
#include "system/monrace/monrace-definition.h"
#include "util/finalizer.h"

#include <doctest/doctest.h>

#include <memory>

namespace {

std::shared_ptr<const MonraceDefinition> make_apparent_monrace(bool unique, int level)
{
    auto monrace = std::make_shared<MonraceDefinition>();
    if (unique) {
        monrace->kind_flags.set(MonsterKindType::UNIQUE);
    }

    monrace->level = level;
    return monrace;
}

}

TEST_CASE("SceneMonsterTarget remembers the monster it adopts")
{
    auto &target = SceneMonsterTarget::get_instance();
    target.clear();
    const auto restore = util::make_finalizer([&target] { target.clear(); });

    SUBCASE("an empty target matches nothing")
    {
        CHECK_UNARY_FALSE(target.has_target());
        CHECK_UNARY_FALSE(target.matches(1));
    }

    SUBCASE("adopt stores the index, race, and turn")
    {
        const auto race = make_apparent_monrace(true, 30);
        target.adopt(4, race, 15);
        CHECK_UNARY(target.has_target());
        CHECK_UNARY(target.matches(4));
        CHECK_UNARY_FALSE(target.matches(5));
        CHECK_EQ(target.monster_index(), 4);
        CHECK_UNARY(target.is_apparent_unique());
        CHECK_UNARY(target.apparent_level_reaches(30));
        CHECK_UNARY_FALSE(target.apparent_level_reaches(31));
        CHECK_UNARY_FALSE(target.unseen_long_enough(214));
        CHECK_UNARY(target.unseen_long_enough(215));
        CHECK_UNARY_FALSE(target.appearance_differs(race));
        const auto other = make_apparent_monrace(true, 30);
        CHECK_UNARY(target.appearance_differs(other));
    }
}

TEST_CASE("SceneMonsterTarget updates, replaces, and clears its target")
{
    auto &target = SceneMonsterTarget::get_instance();
    target.clear();
    const auto restore = util::make_finalizer([&target] { target.clear(); });
    const auto unique = make_apparent_monrace(true, 20);
    const auto ordinary = make_apparent_monrace(false, 5);
    target.adopt(3, unique, 10);

    SUBCASE("seeing the same monster refreshes the turn and keeps the race")
    {
        target.note_seen(50);
        CHECK_UNARY(target.is_apparent_unique());
        CHECK_EQ(target.monster_index(), 3);
        CHECK_UNARY_FALSE(target.unseen_long_enough(249));
        CHECK_UNARY(target.unseen_long_enough(250));
    }

    SUBCASE("adopt replaces the index and the race")
    {
        target.adopt(8, ordinary, 12);
        CHECK_UNARY_FALSE(target.is_apparent_unique());
        CHECK_EQ(target.monster_index(), 8);
        CHECK_UNARY(target.apparent_level_reaches(5));
        CHECK_UNARY_FALSE(target.apparent_level_reaches(6));
        CHECK_UNARY(target.matches(8));
        CHECK_UNARY_FALSE(target.matches(3));
    }

    SUBCASE("clear drops the target")
    {
        target.clear();
        CHECK_UNARY_FALSE(target.has_target());
        CHECK_UNARY_FALSE(target.matches(3));
    }
}

TEST_CASE("SceneMonsterMute does not change the remembered target")
{
    auto &target = SceneMonsterTarget::get_instance();
    auto &mute = SceneMonsterMute::get_instance();
    target.clear();
    mute.mute_for(0, 0);
    const auto restore_mute = util::make_finalizer([&mute] { mute.mute_for(0, 0); });
    const auto restore_target = util::make_finalizer([&target] { target.clear(); });
    const auto race = make_apparent_monrace(false, 1);
    target.adopt(2, race, 7);
    mute.mute_for(3, 50);

    CHECK_UNARY(target.has_target());
    CHECK_EQ(target.monster_index(), 2);
    CHECK_UNARY(mute.is_muted(50));
    CHECK_UNARY_FALSE(mute.is_muted(53));
    target.clear();
    CHECK_UNARY_FALSE(target.has_target());
    CHECK_UNARY(mute.is_muted(52));
}
