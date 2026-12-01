/*!
 * @brief モンスターの思い出の文章の出力先のテスト
 */

#include "lore/lore-output-factory.h"
#include "term/term-color-types.h"
#include "wizard/spoiler-util.h"
#include <doctest/doctest.h>
#include <sstream>
#include <string>

TEST_CASE("The text lore output appends the strings and ignores the colors")
{
    std::string text = "head:";
    const auto output = LoreOutputFactory::create_text(text);
    output->write(TERM_RED, "red ");
    output->write("white\n");
    CHECK_EQ(text, "head:red white\n");
}

TEST_CASE("The spoiler lore output writes the strings through spoil_out")
{
    std::ostringstream os;
    const auto output = LoreOutputFactory::create_spoiler(os);
    output->write(TERM_RED, "red ");
    output->write("white");
    spoil_out(os, {}, true);
    CHECK_EQ(os.str(), "red white\n\n");
}
