#include "object-enchant/item-feeling.h"
#include <doctest/doctest.h>
#include <initializer_list>

TEST_CASE("is_cursed_feeling accepts the feelings that may mean a curse but not the broken one")
{
    CHECK_UNARY(is_cursed_feeling(FEEL_TERRIBLE));
    CHECK_UNARY(is_cursed_feeling(FEEL_WORTHLESS));
    CHECK_UNARY(is_cursed_feeling(FEEL_CURSED));
    // 壊れているの感触は、付けた時点で呪われていない品にしか付かない
    CHECK_UNARY_FALSE(is_cursed_feeling(FEEL_BROKEN));
    CHECK_UNARY_FALSE(is_cursed_feeling(FEEL_NONE));
    CHECK_UNARY_FALSE(is_cursed_feeling(FEEL_UNCURSED));
    CHECK_UNARY_FALSE(is_cursed_feeling(FEEL_AVERAGE));
    CHECK_UNARY_FALSE(is_cursed_feeling(FEEL_SPECIAL));
}

TEST_CASE("to_cursed_feeling keeps what the feeling told about artifacts and egos")
{
    CHECK_EQ(to_cursed_feeling(FEEL_SPECIAL), FEEL_TERRIBLE);
    CHECK_EQ(to_cursed_feeling(FEEL_TERRIBLE), FEEL_TERRIBLE);
    CHECK_EQ(to_cursed_feeling(FEEL_EXCELLENT), FEEL_WORTHLESS);
    CHECK_EQ(to_cursed_feeling(FEEL_WORTHLESS), FEEL_WORTHLESS);
    for (const auto feel : { FEEL_NONE, FEEL_BROKEN, FEEL_CURSED, FEEL_UNCURSED, FEEL_AVERAGE, FEEL_GOOD }) {
        CAPTURE(static_cast<int>(feel));
        CHECK_EQ(to_cursed_feeling(feel), FEEL_CURSED);
    }
}

TEST_CASE("is_more_detailed_feeling orders none, light, curse only and heavy feelings")
{
    CHECK_UNARY(is_more_detailed_feeling(FEEL_UNCURSED, FEEL_NONE));
    CHECK_UNARY(is_more_detailed_feeling(FEEL_CURSED, FEEL_UNCURSED));
    CHECK_UNARY(is_more_detailed_feeling(FEEL_TERRIBLE, FEEL_CURSED));
    CHECK_UNARY(is_more_detailed_feeling(FEEL_AVERAGE, FEEL_BROKEN));
    CHECK_UNARY(is_more_detailed_feeling(FEEL_CURSED, FEEL_NONE));

    CHECK_UNARY_FALSE(is_more_detailed_feeling(FEEL_CURSED, FEEL_CURSED));
    CHECK_UNARY_FALSE(is_more_detailed_feeling(FEEL_BROKEN, FEEL_CURSED));
    CHECK_UNARY_FALSE(is_more_detailed_feeling(FEEL_TERRIBLE, FEEL_SPECIAL));
    CHECK_UNARY_FALSE(is_more_detailed_feeling(FEEL_CURSED, FEEL_GOOD));
    CHECK_UNARY_FALSE(is_more_detailed_feeling(FEEL_NONE, FEEL_UNCURSED));
}
