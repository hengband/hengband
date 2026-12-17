#include "io/input-context.h"
#include <doctest/doctest.h>
#include <stdexcept>
#include <variant>

TEST_CASE("Input context is restored after a nested input finishes")
{
    CHECK_UNARY_FALSE(get_input_context());

    {
        const InputContextScope outer(InputKind::CONFIRM, "Continue? [y/n]");
        REQUIRE_UNARY(get_input_context());
        CHECK_EQ(get_input_context()->kind, InputKind::CONFIRM);
        CHECK_EQ(get_input_context()->prompt, "Continue? [y/n]");

        {
            const InputContextScope inner(InputKind::COMMAND_CHAR, "Command:");
            REQUIRE_UNARY(get_input_context());
            CHECK_EQ(get_input_context()->kind, InputKind::COMMAND_CHAR);
            CHECK_EQ(get_input_context()->prompt, "Command:");
        }

        REQUIRE_UNARY(get_input_context());
        CHECK_EQ(get_input_context()->kind, InputKind::CONFIRM);
        CHECK_EQ(get_input_context()->prompt, "Continue? [y/n]");
    }

    CHECK_UNARY_FALSE(get_input_context());
}

TEST_CASE("Input context trims the spaces around the prompt")
{
    CHECK_UNARY_FALSE(get_input_context());
    {
        const InputContextScope scope(InputKind::COMMAND_CHAR, "  Command: ");
        REQUIRE_UNARY(get_input_context());
        CHECK_EQ(get_input_context()->prompt, "Command:");
    }

    {
        const InputContextScope scope({ InputKind::STRING, "Text: ", StringInputDetails{ 12, "" } });
        REQUIRE_UNARY(get_input_context());
        CHECK_EQ(get_input_context()->prompt, "Text:");
    }

    CHECK_UNARY_FALSE(get_input_context());
}

TEST_CASE("Input context is restored when an input scope unwinds")
{
    CHECK_UNARY_FALSE(get_input_context());
    {
        const InputContextScope outer(InputKind::CONFIRM, "Continue? [y/n]");
        CHECK_THROWS_AS([] {
            const InputContextScope inner(InputKind::COMMAND_CHAR, "Command: ");
            throw std::runtime_error("cancel nested operation");
        }(),
            std::runtime_error);
        REQUIRE_UNARY(get_input_context());
        CHECK_EQ(get_input_context()->kind, InputKind::CONFIRM);
        CHECK_EQ(get_input_context()->prompt, "Continue? [y/n]");
    }
    CHECK_UNARY_FALSE(get_input_context());
}

TEST_CASE("Input context details are restored after a nested quantity scope")
{
    CHECK_UNARY_FALSE(get_input_context());
    {
        const InputContextScope outer({ InputKind::STRING, "Text:", StringInputDetails{ 12, "outer seed" } });
        {
            const InputContextScope inner({ InputKind::QUANTITY, "Quantity: ", QuantityInputDetails{ 5, 1 } });
            REQUIRE_UNARY(get_input_context());
            CHECK_EQ(get_input_context()->kind, InputKind::QUANTITY);
            const auto *details = std::get_if<QuantityInputDetails>(&get_input_context()->details);
            REQUIRE_NE(details, nullptr);
            CHECK_EQ(details->max, 5);
            CHECK_EQ(details->initial, 1);
        }

        REQUIRE_UNARY(get_input_context());
        CHECK_EQ(get_input_context()->kind, InputKind::STRING);
        CHECK_EQ(get_input_context()->prompt, "Text:");
        const auto *details = std::get_if<StringInputDetails>(&get_input_context()->details);
        REQUIRE_NE(details, nullptr);
        CHECK_EQ(details->max_length, 12);
        CHECK_EQ(details->initial, "outer seed");
    }
    CHECK_UNARY_FALSE(get_input_context());
}

TEST_CASE("Command input details are restored after a nested confirm scope")
{
    CHECK_UNARY_FALSE(get_input_context());
    {
        const InputContextScope outer({ InputKind::COMMAND, "", CommandInputDetails{ true } });
        {
            const InputContextScope inner(InputKind::CONFIRM, "Continue? [y/n]");
            REQUIRE_UNARY(get_input_context());
            CHECK_EQ(get_input_context()->kind, InputKind::CONFIRM);
            CHECK_UNARY(std::holds_alternative<std::monostate>(get_input_context()->details));
        }

        REQUIRE_UNARY(get_input_context());
        CHECK_EQ(get_input_context()->kind, InputKind::COMMAND);
        const auto *details = std::get_if<CommandInputDetails>(&get_input_context()->details);
        REQUIRE_NE(details, nullptr);
        CHECK_UNARY(details->shopping);
    }
    CHECK_UNARY_FALSE(get_input_context());
}
