/*!
 * @brief 時限の効果の継続時間の範囲と、変えたときの変化の判定のテスト
 */

#include "status/timed-effect-setter.h"

#include <doctest/doctest.h>

TEST_CASE("clamp_timed_effect_duration keeps a duration between 0 and 10000")
{
    CHECK(clamp_timed_effect_duration(-1) == 0);
    CHECK(clamp_timed_effect_duration(0) == 0);
    CHECK(clamp_timed_effect_duration(1) == 1);
    CHECK(clamp_timed_effect_duration(10000) == 10000);
    CHECK(clamp_timed_effect_duration(10001) == 10000);
}

TEST_CASE("judge_timed_effect_change starts an effect only from zero")
{
    CHECK(judge_timed_effect_change(0, 10, false) == TimedEffectChange::STARTED);
    CHECK(judge_timed_effect_change(0, 10, true) == TimedEffectChange::STARTED);
    CHECK(judge_timed_effect_change(5, 10, false) == TimedEffectChange::CONTINUED);
    CHECK(judge_timed_effect_change(5, 10, true) == TimedEffectChange::CONTINUED);
}

TEST_CASE("judge_timed_effect_change rejects a shorter duration unless decreasing")
{
    CHECK(judge_timed_effect_change(10, 5, false) == TimedEffectChange::REJECTED);
    CHECK(judge_timed_effect_change(10, 5, true) == TimedEffectChange::CONTINUED);
}

TEST_CASE("judge_timed_effect_change ends an active effect at zero")
{
    CHECK(judge_timed_effect_change(10, 0, false) == TimedEffectChange::ENDED);
    CHECK(judge_timed_effect_change(10, 0, true) == TimedEffectChange::ENDED);
}

TEST_CASE("judge_timed_effect_change leaves an unchanged duration alone")
{
    CHECK(judge_timed_effect_change(0, 0, false) == TimedEffectChange::UNCHANGED);
    CHECK(judge_timed_effect_change(0, 0, true) == TimedEffectChange::UNCHANGED);
    CHECK(judge_timed_effect_change(1, 1, true) == TimedEffectChange::UNCHANGED);
    CHECK(judge_timed_effect_change(10, 10, false) == TimedEffectChange::UNCHANGED);
}
