#include "definitions-reader/dungeon-grid.h"
#include <doctest/doctest.h>
#include <string>

TEST_CASE("parse_fixed_map_symbol accepts exactly one printable ASCII byte")
{
    CHECK_UNARY_FALSE(parse_fixed_map_symbol(""));
    CHECK_UNARY_FALSE(parse_fixed_map_symbol("AB"));
    for (int value = 0; value < 256; ++value) {
        const std::string input(1, static_cast<char>(value));
        const auto parsed = parse_fixed_map_symbol(input);
        CHECK_EQ(parsed.has_value(), (value >= 32 && value <= 126));
        if (parsed) {
            CHECK_EQ(*parsed, input.front());
        }
    }
}

TEST_CASE("parse_town_map_symbol rejects the symbols reserved in town maps")
{
    CHECK_UNARY_FALSE(parse_town_map_symbol(""));
    CHECK_UNARY_FALSE(parse_town_map_symbol("AB"));
    CHECK_UNARY_FALSE(parse_town_map_symbol("::"));
    CHECK_EQ(parse_town_map_symbol(" "), ' ');
    CHECK_EQ(parse_town_map_symbol("~"), '~');
    CHECK_UNARY_FALSE(parse_town_map_symbol(":"));
    CHECK_UNARY_FALSE(parse_town_map_symbol("/"));
    CHECK_UNARY_FALSE(parse_town_map_symbol("\\"));
    CHECK_UNARY_FALSE(parse_town_map_symbol("\x1f"));
    CHECK_UNARY_FALSE(parse_town_map_symbol("\x7f"));
    for (int value = 0; value < 256; ++value) {
        CAPTURE(value);
        const std::string input(1, static_cast<char>(value));
        const auto parsed = parse_town_map_symbol(input);
        const auto reserved = (value == ':') || (value == '/') || (value == '\\');
        CHECK_EQ(parsed.has_value(), (value >= 32 && value <= 126 && !reserved));
        if (parsed) {
            CHECK_EQ(*parsed, input.front());
        }
    }
}

TEST_CASE("validate_fixed_map_row preserves caller limits and symbol rules")
{
    FixedMapRowLimits limits{ 2, 3 };
    CHECK_UNARY(validate_fixed_map_row("abc", 1, limits).has_value());
    CHECK_UNARY(validate_fixed_map_row("", 0, limits).has_value());
    CHECK_EQ(validate_fixed_map_row("abcd", 0, limits).error(), ParseErrorType::OUT_OF_BOUNDS);
    CHECK_EQ(validate_fixed_map_row("abc", 2, limits).error(), ParseErrorType::OUT_OF_BOUNDS);
    limits.overflow_error = ParseErrorType::INVALID_VALUE;
    CHECK_EQ(validate_fixed_map_row("abcd", 0, limits).error(), ParseErrorType::INVALID_VALUE);
    limits.allow_empty = false;
    CHECK_EQ(validate_fixed_map_row("", 0, limits).error(), ParseErrorType::INVALID_VALUE);
    limits.expected_width = 2;
    CHECK_EQ(validate_fixed_map_row("abc", 0, limits).error(), ParseErrorType::INVALID_VALUE);
    CHECK_UNARY(validate_fixed_map_row("ab", 0, limits).has_value());
    CHECK_EQ(validate_fixed_map_row("a\t", 0, limits).error(), ParseErrorType::INVALID_VALUE);
    CHECK_EQ(validate_fixed_map_row("ab", 0, limits, [](unsigned char c) { return c == 'a'; }).error(), ParseErrorType::INVALID_VALUE);
    CHECK_UNARY(validate_fixed_map_row("aa", 0, limits, [](unsigned char c) { return c == 'a'; }).has_value());
}
