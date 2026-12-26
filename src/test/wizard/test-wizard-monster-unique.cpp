/*!
 * @file test-wizard-monster-unique.cpp
 * @brief デバッグのユニーク生成条件のテスト
 */

#include "floor/floor-base-definitions.h"
#include "locale/language-switcher.h"
#include "monster/monster-list.h"
#include "wizard/wizard-monster-unique.h"

#include <array>
#include <doctest/doctest.h>
#include <string>

TEST_CASE("MonsterDebugLevelCap uses the dungeon, the entrance, or the wilderness")
{
    CHECK_EQ(MonsterDebugLevelCap::level_cap(true, 20, 0, tl::nullopt, UniqueMonsterPlacement::GENERATE), 20);
    CHECK_EQ(MonsterDebugLevelCap::level_cap(true, 20, 0, tl::nullopt, UniqueMonsterPlacement::SUMMON), 25);
    CHECK_EQ(MonsterDebugLevelCap::level_cap(false, 0, 8, 12, UniqueMonsterPlacement::GENERATE), 12);
    CHECK_EQ(MonsterDebugLevelCap::level_cap(false, 0, 8, 12, UniqueMonsterPlacement::SUMMON), 17);
    CHECK_EQ(MonsterDebugLevelCap::level_cap(false, 0, 8, tl::nullopt, UniqueMonsterPlacement::GENERATE), 8);
    CHECK_EQ(MonsterDebugLevelCap::level_cap(false, 0, 8, tl::nullopt, UniqueMonsterPlacement::SUMMON), 13);
}

TEST_CASE("MonsterDebugLevelCap keeps the nasty ceiling inside the lottery")
{
    CHECK_EQ(MonsterDebugLevelCap::lottery_ceiling(0, false, false, true), MAX_DEPTH_NASTY_MONSTER);
    CHECK_EQ(MonsterDebugLevelCap::lottery_ceiling(10, false, false, true), 10 + MAX_DEPTH_NASTY_MONSTER);
    CHECK_EQ(MonsterDebugLevelCap::lottery_ceiling(10, true, false, true), 10 + MAZE_MONSTER_LEVEL_BONUS + MAX_DEPTH_NASTY_MONSTER + MAZE_NASTY_LEVEL_BONUS);
    CHECK_EQ(MonsterDebugLevelCap::lottery_ceiling(10, false, true, true), 1 + 10 * MAX_DEPTH);
    CHECK_EQ(MonsterDebugLevelCap::lottery_ceiling(10, true, true, true), 1 + (10 + MAZE_MONSTER_LEVEL_BONUS) * MAX_DEPTH);
    CHECK_EQ(MonsterDebugLevelCap::lottery_ceiling(0, false, true, true), MAX_DEPTH_NASTY_MONSTER);
    CHECK_EQ(MonsterDebugLevelCap::lottery_ceiling(5, false, true, false), 5);
    CHECK_EQ(MonsterDebugLevelCap::lottery_ceiling(5, true, true, false), 5 + MAZE_MONSTER_LEVEL_BONUS);
}

TEST_CASE("UniqueMonsterCandidate classifies the living population")
{
    CHECK_EQ(UniqueMonsterCandidate::population(1, 0), UniqueCandidateStatus::PLACEABLE);
    CHECK_EQ(UniqueMonsterCandidate::population(0, 0), UniqueCandidateStatus::DEAD);
    CHECK_EQ(UniqueMonsterCandidate::population(1, 1), UniqueCandidateStatus::ALREADY_PRESENT);
}

TEST_CASE("UniqueMonsterCandidate keeps a dead unified unique when a separation is alive")
{
    CHECK_EQ(UniqueMonsterCandidate::restore_separated_survivor(UniqueCandidateStatus::DEAD, true), UniqueCandidateStatus::PLACEABLE);
    CHECK_EQ(UniqueMonsterCandidate::restore_separated_survivor(UniqueCandidateStatus::DEAD, false), UniqueCandidateStatus::DEAD);
    CHECK_EQ(UniqueMonsterCandidate::restore_separated_survivor(UniqueCandidateStatus::PLACEABLE, false), UniqueCandidateStatus::PLACEABLE);
    CHECK_EQ(UniqueMonsterCandidate::restore_separated_survivor(UniqueCandidateStatus::ALREADY_PRESENT, true), UniqueCandidateStatus::ALREADY_PRESENT);
}

TEST_CASE("UniqueMonsterCandidate reports defeat only when every in-range unique is dead")
{
    constexpr auto all_dead = std::to_array({ UniqueCandidateStatus::DEAD, UniqueCandidateStatus::OUT_OF_RANGE });
    CHECK_EQ(UniqueMonsterCandidate::failure(all_dead), UniqueRollFailure::ALL_DEFEATED);
    CHECK_EQ(UniqueMonsterCandidate::message(UniqueRollFailure::ALL_DEFEATED), _("フロア相当のユニークモンスターは全て撃破済みだ。", "All unique monsters for this floor have been defeated."));

    constexpr auto still_here = std::to_array({ UniqueCandidateStatus::DEAD, UniqueCandidateStatus::ALREADY_PRESENT });
    CHECK_EQ(UniqueMonsterCandidate::failure(still_here), UniqueRollFailure::ALREADY_PRESENT);

    constexpr auto none = std::to_array({ UniqueCandidateStatus::OUT_OF_RANGE });
    CHECK_EQ(UniqueMonsterCandidate::failure(none), UniqueRollFailure::NONE_IN_RANGE);

    constexpr auto placeable = std::to_array({ UniqueCandidateStatus::PLACEABLE });
    CHECK_EQ(UniqueMonsterCandidate::failure(placeable), UniqueRollFailure::NOT_SELECTED);
    CHECK_EQ(UniqueMonsterCandidate::message(UniqueRollFailure::NOT_SELECTED), _("フロア相当のユニークモンスターを生成できなかった。", "Could not generate a unique monster for this floor."));
}
