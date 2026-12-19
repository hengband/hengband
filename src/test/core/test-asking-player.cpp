#include "core/asking-player.h"
#include "io/command-repeater.h"
#include "io/input-context.h"
#include "io/input-key-requester.h"
#include "test/scoped-input-term.h"
#include <doctest/doctest.h>
#include <string>

TEST_CASE("input_string publishes the string context and accepts the initial text")
{
    test::ScopedInputTerm term;
    term.expect({ InputKind::STRING, "Text:", StringInputDetails{ 20, "seed" } }, "\r");
    CHECK_EQ(input_string("Text: ", 20, "seed", false), "seed");
}

TEST_CASE("input_string publishes the display width limit that fits the input field")
{
    test::ScopedInputTerm term;
    const std::string long_prompt(75, 'P');
    term.expect({ InputKind::STRING, long_prompt, StringInputDetails{ 5, "" } }, "abcdefgh\r");
    CHECK_EQ(input_string(long_prompt, 20, "", false), "abcde");
}

TEST_CASE("input_string clears the context when cancelled")
{
    test::ScopedInputTerm term;
    term.expect({ InputKind::STRING, "Cancel:", StringInputDetails{ 20, "seed" } }, "\033");
    CHECK_UNARY_FALSE(input_string("Cancel: ", 20, "seed", false));
}

TEST_CASE("input_string_on_row publishes the display width limit that fits the input field after the prompt")
{
    test::ScopedInputTerm term;
    const std::string long_prompt(75, 'P');
    term.expect({ InputKind::STRING, long_prompt, StringInputDetails{ 5, "seed" } }, "\r");
    CHECK_EQ(input_string_on_row(long_prompt, 23, 20, "seed", false), "seed");
}

TEST_CASE("input_string_on_row clears the context when cancelled")
{
    test::ScopedInputTerm term;
    term.expect({ InputKind::STRING, "Find:", StringInputDetails{ 74, "" } }, "\033");
    CHECK_UNARY_FALSE(input_string_on_row("Find: ", 23, 80, "", false));
}

TEST_CASE("input_command publishes the command character context")
{
    test::ScopedInputTerm term;

    SUBCASE("accept a key")
    {
        term.expect({ InputKind::COMMAND_CHAR, "Command:", {} }, "x");
        CHECK_EQ(input_command("Command: "), 'x');
    }

    SUBCASE("cancel")
    {
        term.expect({ InputKind::COMMAND_CHAR, "Command:", {} }, "\033");
        CHECK_UNARY_FALSE(input_command("Command: "));
    }
}

TEST_CASE("input_spell_choice publishes the spell context")
{
    test::ScopedInputTerm term;
    const SpellInputDetails details{ .first_label = 'a', .last_label = 'd', .list = true };

    SUBCASE("accept a key")
    {
        term.expect({ InputKind::SPELL, "Use which spell?", details }, "c");
        CHECK_EQ(input_spell_choice("Use which spell? ", details), 'c');
    }

    SUBCASE("cancel")
    {
        term.expect({ InputKind::SPELL, "Use which spell?", details }, "\033");
        CHECK_UNARY_FALSE(input_spell_choice("Use which spell? ", details));
    }

    SUBCASE("browse with the cursor menu")
    {
        const SpellInputDetails menu_details{ .first_label = 'a', .last_label = 'd', .list = true, .browse = true, .menu = true };
        term.expect({ InputKind::SPELL, "Browse which spell?", menu_details }, "\r");
        CHECK_EQ(input_spell_choice("Browse which spell? ", menu_details), '\r');
    }
}

TEST_CASE("input_key_with_context publishes the given context while waiting for a key")
{
    test::ScopedInputTerm term;
    term.expect({ InputKind::CONFIRM, "Really? [y/n/Auto]", {} }, "A");
    CHECK_EQ(input_key_with_context(InputKind::CONFIRM, "Really? [y/n/Auto]"), 'A');
}

TEST_CASE("input_key_with_context publishes the any-key context also when the main screen is redrawn")
{
    test::ScopedInputTerm term;
    term.expect({ InputKind::ANY_KEY, "Hit any key.", {} }, " ");
    CHECK_EQ(input_key_with_context(InputKind::ANY_KEY, "Hit any key.", true), ' ');
}

TEST_CASE("input_special_key_with_context publishes the given context while waiting for a key")
{
    test::ScopedInputTerm term;
    term.expect({ InputKind::FILE_VIEW, "[Press ESC to exit.]", {} }, " ");
    CHECK_EQ(input_special_key_with_context(InputKind::FILE_VIEW, "[Press ESC to exit.]"), ' ');
}

TEST_CASE("input_special_key_with_context publishes the details of the given context")
{
    test::ScopedInputTerm term;
    term.expect({ InputKind::BIRTH, "[ Cursor key for Move, Enter for End ]", BirthInputDetails{ BirthStep::HISTORY } }, "a");
    CHECK_EQ(input_special_key_with_context({ InputKind::BIRTH, "[ Cursor key for Move, Enter for End ]", BirthInputDetails{ BirthStep::HISTORY } }), 'a');
}

TEST_CASE("pause_line publishes the any-key context")
{
#ifdef JP
    constexpr auto prompt = "[ \xe4\xbd\x95\xe3\x81\x8b\xe3\x82\xad\xe3\x83\xbc\xe3\x82\x92\xe6\x8a\xbc\xe3\x81\x97\xe3\x81\xa6\xe4\xb8\x8b\xe3\x81\x95\xe3\x81\x84 ]"; // [ 何かキーを押して下さい ]
#else
    constexpr auto prompt = "[Press any key to continue]";
#endif
    test::ScopedInputTerm term;
    term.expect({ InputKind::ANY_KEY, prompt, {} }, "x");
    pause_line(23);
}

TEST_CASE("input_quantity publishes the quantity context")
{
    test::ScopedInputTerm term;

    SUBCASE("accept a number")
    {
        term.expect({ InputKind::QUANTITY, "Quantity:", QuantityInputDetails{ 8, 1 } }, "3\r");
        CHECK_EQ(input_quantity(8, "Quantity: "), 3);
    }

    SUBCASE("cancel")
    {
        term.expect({ InputKind::QUANTITY, "Quantity:", QuantityInputDetails{ 8, 1 } }, "\033");
        CHECK_EQ(input_quantity(8, "Quantity: "), 0);
    }

    SUBCASE("an alphabetic key selects the maximum")
    {
        term.expect({ InputKind::QUANTITY, "Quantity:", QuantityInputDetails{ 8, 1 } }, "a\r");
        CHECK_EQ(input_quantity(8, "Quantity: "), 8);
    }
}

TEST_CASE("input_quantity reuses the recorded quantity without waiting when the command is repeated")
{
    // 数量 3 を入力した後に、n でコマンドを繰り返す。ScopedInputTerm がコマンドとして '.' を記録しており、
    // 入力した数量はその後ろに記録される
    test::ScopedInputTerm term;
    term.expect({ InputKind::QUANTITY, "Quantity:", QuantityInputDetails{ 8, 1 } }, "3\r");
    REQUIRE_EQ(input_quantity(8, "Quantity: "), 3);
    command_cmd = 'n';
    repeat_check();
    REQUIRE_EQ(command_cmd, '.');

    SUBCASE("the recorded quantity is used")
    {
        CHECK_EQ(input_quantity(5, "Quantity: "), 3);
    }

    SUBCASE("the recorded quantity is clamped to the maximum")
    {
        CHECK_EQ(input_quantity(2, "Quantity: "), 2);
    }
}

TEST_CASE("input_quantity does not wait and keeps the outer context when the command has an argument")
{
    test::ScopedInputTerm term;
    {
        const InputContextScope outer(InputKind::CONFIRM, "Outer");
        command_arg = 9;
        CHECK_EQ(input_quantity(4, "Quantity: "), 4);
        CHECK_EQ(command_arg, 0);
        REQUIRE_UNARY(get_input_context());
        CHECK_EQ(get_input_context()->kind, InputKind::CONFIRM);
    }

    CHECK_UNARY_FALSE(get_input_context());
}

TEST_CASE("input_quantity restores the outer string context after a nested input")
{
    test::ScopedInputTerm term;
    {
        const InputContextScope outer({ InputKind::STRING, "Outer: ", StringInputDetails{ 12, "outer seed" } });
        term.expect({ InputKind::QUANTITY, "Nested:", QuantityInputDetails{ 5, 1 } }, "2\r");
        CHECK_EQ(input_quantity(5, "Nested: "), 2);

        const auto &restored = get_input_context();
        REQUIRE_UNARY(restored);
        CHECK_EQ(restored->kind, InputKind::STRING);
        CHECK_EQ(restored->prompt, "Outer:");
        CHECK_EQ(restored->details, (InputDetails{ StringInputDetails{ 12, "outer seed" } }));
    }

    CHECK_UNARY_FALSE(get_input_context());
}
