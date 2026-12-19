/*!
 * @file wizard-monster-unique.h
 * @brief デバッグコマンドからフロア相当のユニークを出す
 */

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <tl/optional.hpp>

class PlayerType;

enum class UniqueMonsterPlacement : uint8_t {
    GENERATE,
    SUMMON,
};

enum class UniqueCandidateStatus : uint8_t {
    PLACEABLE,
    DEAD,
    ALREADY_PRESENT,
    OUT_OF_RANGE,
};

enum class UniqueRollFailure : uint8_t {
    ALL_DEFEATED,
    ALREADY_PRESENT,
    NONE_IN_RANGE,
    NOT_SELECTED,
};

class MonsterDebugLevelCap {
public:
    static int level_cap(bool underground, int dungeon_level, int wilderness_level, tl::optional<int> entrance_min_depth, UniqueMonsterPlacement placement);
    static int lottery_ceiling(int cap, bool maze, bool nightmare, bool allows_nasty);
};

class UniqueMonsterCandidate {
public:
    static UniqueCandidateStatus population(int max_num, int cur_num);
    static UniqueCandidateStatus restore_separated_survivor(UniqueCandidateStatus population, bool living_separation);
    static UniqueRollFailure failure(std::span<const UniqueCandidateStatus> statuses);
    static std::string message(UniqueRollFailure failure);
};

void place_floor_unique_monsters(PlayerType *player_ptr, UniqueMonsterPlacement placement);
