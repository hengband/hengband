/*!
 * @file test-scene-monster-rank.cpp
 * @brief モンスターBGMの優先順を比べるクラスのテスト
 */

#include "main/scene-monster-rank.h"
#include "system/enums/monrace/monrace-id.h"

#include <doctest/doctest.h>

namespace {

MonsterSceneRank make_rank(bool is_unique, bool is_shadower, bool has_been_killed, int level, MonraceId apparent_monrace_id)
{
    return MonsterSceneRank(is_unique, is_shadower, has_been_killed, level, apparent_monrace_id);
}

}

TEST_CASE("MonsterSceneRank orders candidates for monster BGM")
{
    const auto low_id = MonraceId::FILTHY_URCHIN;
    const auto high_id = MonraceId::BEGGAR;

    SUBCASE("a unique outranks everything else")
    {
        const auto candidate = make_rank(true, false, true, 1, low_id);
        const auto current = make_rank(false, true, false, 99, high_id);
        CHECK_UNARY(candidate.outranks(current));
        CHECK_UNARY_FALSE(current.outranks(candidate));
    }

    SUBCASE("a shadower outranks a non-shadower when uniqueness ties")
    {
        const auto candidate = make_rank(false, true, true, 1, low_id);
        const auto current = make_rank(false, false, false, 99, high_id);
        CHECK_UNARY(candidate.outranks(current));
        CHECK_UNARY_FALSE(current.outranks(candidate));
    }

    SUBCASE("an unkilled monster outranks a killed one when the earlier ties hold")
    {
        const auto candidate = make_rank(false, false, false, 1, low_id);
        const auto current = make_rank(false, false, true, 99, high_id);
        CHECK_UNARY(candidate.outranks(current));
        CHECK_UNARY_FALSE(current.outranks(candidate));
    }

    SUBCASE("the higher level outranks when both have been killed")
    {
        const auto candidate = make_rank(false, false, true, 20, low_id);
        const auto current = make_rank(false, false, true, 10, high_id);
        CHECK_UNARY(candidate.outranks(current));
        CHECK_UNARY_FALSE(current.outranks(candidate));
    }

    SUBCASE("level is ignored until both have been killed")
    {
        const auto candidate = make_rank(false, false, false, 1, high_id);
        const auto current = make_rank(false, false, false, 99, low_id);
        CHECK_UNARY(candidate.outranks(current));
        CHECK_UNARY_FALSE(current.outranks(candidate));
    }

    SUBCASE("the higher apparent id outranks when the other values tie")
    {
        const auto candidate = make_rank(true, true, true, 10, high_id);
        const auto current = make_rank(true, true, true, 10, low_id);
        CHECK_UNARY(candidate.outranks(current));
        CHECK_UNARY_FALSE(current.outranks(candidate));
    }

    SUBCASE("equal ranks do not outrank each other")
    {
        const auto candidate = make_rank(false, true, false, 15, low_id);
        const auto current = make_rank(false, true, false, 15, low_id);
        CHECK_UNARY_FALSE(candidate.outranks(current));
        CHECK_UNARY_FALSE(current.outranks(candidate));
    }
}
