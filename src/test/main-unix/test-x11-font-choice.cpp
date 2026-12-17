/*!
 * @file test-x11-font-choice.cpp
 * @date 2026/12/18
 * @author Habu
 * @brief X11 版の設定のメニューで選ぶフォントの一覧と、選んだフォントの名前のテスト
 * @details X には依存しない。Windows 版では使わないので、Unix 系だけで実行する。
 */

#ifndef _WIN32

#include "main-unix/x11-font-choice.h"
#include <doctest/doctest.h>
#include <map>
#include <string>
#include <vector>

TEST_CASE("X11FontChoice puts the generic families first and sorts the rest")
{
    const std::vector<std::string> families{ "Noto Sans Mono", "DejaVu Sans Mono", "monospace", "dejavu sans mono", "" };
    const std::vector<std::string> expected{ "monospace", "DejaVu Sans Mono", "Noto Sans Mono" };
    CHECK_EQ(X11FontChoice::sort_truetype_families(families, { "monospace" }), expected);
}

TEST_CASE("X11FontChoice lists the fixed width bitmap families")
{
    const std::vector<std::string> xlfds{
        "-misc-fixed-medium-r-normal--13-120-75-75-c-70-iso8859-1",
        "-Misc-Fixed-Medium-R-Normal--14-130-75-75-C-70-iso8859-1",
        "-adobe-helvetica-medium-r-normal--12-120-75-75-p-67-iso8859-1",
        "-sony-fixed-medium-r-normal--16-120-100-100-c-80-iso8859-1",
        "-misc-fixed-bold-r-normal--0-0-75-75-c-0-iso8859-1",
        "-misc-fixed-bold-r-normal--17-123-100-100-c-0-iso8859-1",
        "fixed",
    };
    const std::vector<std::string> expected{ "-misc-fixed-medium-r-normal", "-sony-fixed-medium-r-normal" };
    CHECK_EQ(X11FontChoice::sort_bitmap_families(xlfds), expected);
}

TEST_CASE("X11FontChoice makes the pattern to find the sizes of a bitmap family")
{
    CHECK_EQ(X11FontChoice::bitmap_family_pattern("-misc-fixed-medium-r-normal"), "-misc-fixed-medium-r-normal-*-*-*-*-*-*-*-iso8859-1");
}

TEST_CASE("X11FontChoice orders the sizes by nearness and puts the smaller one first on a tie")
{
    CHECK_EQ(X11FontChoice::sizes_by_nearness({ 13, 18, 20 }, 24), std::vector<int>{ 20, 18, 13 });
    CHECK_EQ(X11FontChoice::sizes_by_nearness({ 20, 13, 18 }, 14), std::vector<int>{ 13, 18, 20 });
    CHECK_EQ(X11FontChoice::sizes_by_nearness({ 18, 14 }, 16), std::vector<int>{ 14, 18 });
    CHECK_EQ(X11FontChoice::sizes_by_nearness({ 18 }, 18), std::vector<int>{ 18 });
    CHECK_UNARY(X11FontChoice::sizes_by_nearness({}, 18).empty());
}

TEST_CASE("X11FontChoice judges fixed width fonts from the advances")
{
    CHECK_UNARY(X11FontChoice::is_fixed_width({ 8, 8, 8 }, { 16, 16 }));
    CHECK_UNARY(X11FontChoice::is_fixed_width({ 8, 8 }, { 17 }));
    CHECK_UNARY(X11FontChoice::is_fixed_width({ 8, 8 }, {}));
    CHECK_UNARY_FALSE(X11FontChoice::is_fixed_width({ 4, 14 }, {}));
    CHECK_UNARY_FALSE(X11FontChoice::is_fixed_width({ 8, 8 }, { 16, 0 }));
    CHECK_UNARY_FALSE(X11FontChoice::is_fixed_width({ 8, 8 }, { 12 }));
    CHECK_UNARY_FALSE(X11FontChoice::is_fixed_width({ 0, 0 }, {}));
    CHECK_UNARY_FALSE(X11FontChoice::is_fixed_width({}, {}));
}

TEST_CASE("X11FontChoice replaces the first element of a font set with the chosen family")
{
    CHECK_EQ(X11FontChoice::bitmap_fontset_with_family("12x24,-*-*-medium-r-normal--24-*-*-*-*-*-jisx0208.1983-0", "-misc-fixed-medium-r-normal", 18, "c"),
        "-misc-fixed-medium-r-normal-*-18-*-*-*-c-*-*-*,-*-*-medium-r-normal--18-*-*-*-*-*-jisx0208.1983-0");
    CHECK_EQ(X11FontChoice::bitmap_fontset_with_family("8x16,k16", "-sony-fixed-medium-r-normal", 16, "c"), "-sony-fixed-medium-r-normal-*-16-*-*-*-c-*-*-*,k16");
    CHECK_EQ(X11FontChoice::bitmap_fontset_with_family("", "-sony-fixed-medium-r-normal", 16, "m"), "-sony-fixed-medium-r-normal-*-16-*-*-*-m-*-*-*");
}

TEST_CASE("X11FontChoice lists the sizes that have a fixed-width version of a family")
{
    const std::vector<std::string> xlfds{
        "-foo-bar-medium-r-normal--16-120-100-100-c-80-iso8859-1",
        "-foo-bar-medium-r-normal--20-140-100-100-p-90-iso8859-1",
        "-foo-bar-medium-r-normal--24-170-100-100-M-120-iso8859-1",
        "-foo-bar-medium-r-normal--0-0-100-100-c-0-iso8859-1",
    };
    const std::map<int, std::string> expected{ { 16, "c" }, { 24, "m" } };
    CHECK_EQ(X11FontChoice::fixed_width_spacings(xlfds), expected);
    CHECK_UNARY(X11FontChoice::fixed_width_spacings({}).empty());
}

#endif
