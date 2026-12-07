/*!
 * @brief ターミナルフックの、ウィンドウを使わない判定のテスト
 * @details Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/graphics-mode.h"
#include "main-win/main-win-term-hook.h"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

TEST_CASE("Term text span follows the terminator in Japanese and the cell count in English")
{
    const auto text = std::string_view("ab\0c", 4);
    const TermTextSpan span(text, 4);
#ifdef JP
    CHECK_EQ(std::string(span.view()), std::string("ab"));
#else
    CHECK_EQ(std::string(span.view()), std::string(text));
#endif
}

TEST_CASE("Term text span keeps a longer English string down to the cell count")
{
    const TermTextSpan span(std::string_view("abcdef"), 3);
#ifdef JP
    CHECK_EQ(std::string(span.view()), std::string("abcdef"));
#else
    CHECK_EQ(std::string(span.view()), std::string("abc"));
#endif
}

TEST_CASE("Original terrain at double size forces a big tile")
{
    const OriginalTerrainBigtile zoomed(GraphicsMode::ORIGINAL_TERRAIN, true);
    CHECK_EQ(zoomed.forces_bigtile(), true);
}

TEST_CASE("Original terrain without double size leaves the big tile alone")
{
    const OriginalTerrainBigtile plain(GraphicsMode::ORIGINAL_TERRAIN, false);
    CHECK_EQ(plain.forces_bigtile(), false);
}

TEST_CASE("Another graphics mode does not force a big tile")
{
    const OriginalTerrainBigtile other(GraphicsMode::HENGBAND, true);
    CHECK_EQ(other.forces_bigtile(), false);
    const OriginalTerrainBigtile none(GraphicsMode::NONE, true);
    CHECK_EQ(none.forces_bigtile(), false);
}

#endif
