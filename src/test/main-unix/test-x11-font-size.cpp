/*!
 * @file test-x11-font-size.cpp
 * @date 2026/12/18
 * @author Habu
 * @brief X11 版のフォントの大きさを変えるときの、大きさとフォント名の計算のテスト
 * @details X には依存しない。Windows 版では使わないので、Unix 系だけで実行する。
 */

#ifndef _WIN32

#include "main-unix/x11-font-size.h"
#include <doctest/doctest.h>
#include <string>
#include <vector>

TEST_CASE("X11FontSize steps a TrueType size by one point")
{
    CHECK_EQ(X11FontSize::next_truetype_size(24.0, 1), 25);
    CHECK_EQ(X11FontSize::next_truetype_size(24.0, -1), 23);
    CHECK_EQ(X11FontSize::next_truetype_size(10.5, 1), 11);
    CHECK_EQ(X11FontSize::next_truetype_size(10.5, -1), 10);
}

TEST_CASE("X11FontSize keeps a TrueType size within the limits")
{
    CHECK_UNARY_FALSE(X11FontSize::next_truetype_size(X11FontSize::MAX_SIZE, 1).has_value());
    CHECK_UNARY_FALSE(X11FontSize::next_truetype_size(X11FontSize::MIN_SIZE, -1).has_value());
    CHECK_EQ(X11FontSize::next_truetype_size(100.0, -1), X11FontSize::MAX_SIZE);
    CHECK_EQ(X11FontSize::next_truetype_size(3.0, 1), X11FontSize::MIN_SIZE);
    CHECK_UNARY_FALSE(X11FontSize::next_truetype_size(100.0, 1).has_value());
    CHECK_UNARY_FALSE(X11FontSize::next_truetype_size(3.0, -1).has_value());
}

TEST_CASE("X11FontSize picks the next bitmap size that every element has")
{
    const std::vector<std::vector<int>> sizes{ { 13, 16, 18, 24 }, { 14, 16, 24 } };
    CHECK_EQ(X11FontSize::next_bitmap_size(24, -1, sizes), 16);
    CHECK_EQ(X11FontSize::next_bitmap_size(16, 1, sizes), 24);
    CHECK_UNARY_FALSE(X11FontSize::next_bitmap_size(16, -1, sizes).has_value());
    CHECK_UNARY_FALSE(X11FontSize::next_bitmap_size(24, 1, sizes).has_value());
}

TEST_CASE("X11FontSize steps a bitmap size by one when no element limits it")
{
    CHECK_EQ(X11FontSize::next_bitmap_size(24, 1, {}), 25);
    CHECK_EQ(X11FontSize::next_bitmap_size(24, -1, {}), 23);
    CHECK_UNARY_FALSE(X11FontSize::next_bitmap_size(X11FontSize::MAX_SIZE, 1, {}).has_value());
    CHECK_UNARY_FALSE(X11FontSize::next_bitmap_size(X11FontSize::MIN_SIZE, -1, {}).has_value());
}

TEST_CASE("X11FontSize brings a bitmap size outside the limits back within them")
{
    CHECK_EQ(X11FontSize::next_bitmap_size(96, -1, {}), X11FontSize::MAX_SIZE);
    CHECK_EQ(X11FontSize::next_bitmap_size(4, 1, {}), X11FontSize::MIN_SIZE);
    CHECK_EQ(X11FontSize::next_bitmap_size(96, -1, { { 24, 48, 96 } }), 48);
    CHECK_UNARY_FALSE(X11FontSize::next_bitmap_size(96, 1, {}).has_value());
    CHECK_UNARY_FALSE(X11FontSize::next_bitmap_size(4, -1, {}).has_value());
}

TEST_CASE("X11FontSize splits a font set")
{
    CHECK_EQ(X11FontSize::split_fontset("12x24, -*-*-medium-r-normal--24-*-*-*-*-*-jisx0208.1983-0"), std::vector<std::string>{ "12x24", "-*-*-medium-r-normal--24-*-*-*-*-*-jisx0208.1983-0" });
    CHECK_EQ(X11FontSize::split_fontset("fixed,,"), std::vector<std::string>{ "fixed" });
    CHECK_UNARY(X11FontSize::split_fontset("").empty());
}

TEST_CASE("X11FontSize tells an XLFD from an alias")
{
    CHECK_UNARY(X11FontSize::is_xlfd("-misc-fixed-medium-r-normal--13-120-75-75-c-70-iso8859-1"));
    CHECK_UNARY(X11FontSize::is_xlfd("-*-*-medium-r-normal--24-*-*-*-*-*-jisx0208.1983-0"));
    CHECK_UNARY_FALSE(X11FontSize::is_xlfd("12x24"));
    CHECK_UNARY_FALSE(X11FontSize::is_xlfd("-misc-fixed-medium"));
}

TEST_CASE("X11FontSize reads the pixel size of an XLFD")
{
    CHECK_EQ(X11FontSize::xlfd_pixel_size("-misc-fixed-medium-r-normal--13-120-75-75-c-70-iso8859-1"), 13);
    CHECK_UNARY_FALSE(X11FontSize::xlfd_pixel_size("-misc-fixed-medium-r-normal--*-120-75-75-c-70-iso8859-1").has_value());
    CHECK_UNARY_FALSE(X11FontSize::xlfd_pixel_size("-misc-fixed-medium-r-normal--0-0-75-75-c-0-iso8859-1").has_value());
    CHECK_UNARY_FALSE(X11FontSize::xlfd_pixel_size("12x24").has_value());
}

TEST_CASE("X11FontSize tells a scaled font from a bitmap font")
{
    CHECK_UNARY_FALSE(X11FontSize::is_scaled_xlfd("-misc-fixed-medium-r-normal--14-130-75-75-c-140-jisx0208.1983-0"));
    CHECK_UNARY(X11FontSize::is_scaled_xlfd("-misc-fixed-medium-r-normal--17-123-100-100-c-0-jisx0208.1983-0"));
    CHECK_UNARY(X11FontSize::is_scaled_xlfd("-misc-fixed-medium-r-normal--0-0-75-75-c-0-jisx0208.1983-0"));
    CHECK_UNARY_FALSE(X11FontSize::is_scaled_xlfd("12x24"));
}

TEST_CASE("X11FontSize reads the family and the spacing of an XLFD")
{
    CHECK_EQ(X11FontSize::xlfd_family("-misc-fixed-medium-r-normal--13-120-75-75-c-70-iso8859-1"), "-misc-fixed-medium-r-normal");
    CHECK_UNARY_FALSE(X11FontSize::xlfd_family("12x24").has_value());
    CHECK_UNARY(X11FontSize::is_fixed_width_xlfd("-misc-fixed-medium-r-normal--13-120-75-75-c-70-iso8859-1"));
    CHECK_UNARY(X11FontSize::is_fixed_width_xlfd("-misc-fixed-medium-r-normal--13-120-75-75-M-70-iso8859-1"));
    CHECK_UNARY_FALSE(X11FontSize::is_fixed_width_xlfd("-adobe-helvetica-medium-r-normal--12-120-75-75-p-67-iso8859-1"));
    CHECK_UNARY_FALSE(X11FontSize::is_fixed_width_xlfd("12x24"));
    CHECK_EQ(X11FontSize::xlfd_spacing("-misc-fixed-medium-r-normal--13-120-75-75-C-70-iso8859-1"), "c");
    CHECK_EQ(X11FontSize::xlfd_spacing("-adobe-helvetica-medium-r-normal--12-120-75-75-p-67-iso8859-1"), "p");
    CHECK_UNARY_FALSE(X11FontSize::xlfd_spacing("12x24").has_value());
}

TEST_CASE("X11FontSize replaces the size fields of an XLFD")
{
    const std::string xlfd = "-Sony-Fixed-Medium-R-Normal--24-170-100-100-C-120-ISO8859-1";
    CHECK_EQ(X11FontSize::xlfd_with_pixel_size(xlfd, 16), "-Sony-Fixed-Medium-R-Normal--16-*-*-*-C-*-ISO8859-1");
    CHECK_EQ(X11FontSize::xlfd_any_size(xlfd), "-Sony-Fixed-Medium-R-Normal--*-*-*-*-C-*-ISO8859-1");
}

TEST_CASE("X11FontSize keeps the charset of the original font name")
{
    const std::string resolved = "-Misc-Fixed-Medium-R-Normal--18-120-100-100-C-90-ISO8859-1";
    CHECK_EQ(X11FontSize::xlfd_with_charset_of(resolved, "-misc-fixed-medium-r-normal--18-*"), "-Misc-Fixed-Medium-R-Normal--18-120-100-100-C-90-*-*");
    CHECK_EQ(X11FontSize::xlfd_with_charset_of(resolved, "-*-*-medium-r-normal--18-*-*-*-*-*-*-*"), "-Misc-Fixed-Medium-R-Normal--18-120-100-100-C-90-*-*");
    CHECK_EQ(X11FontSize::xlfd_with_charset_of(resolved, "-*-*-medium-r-normal--18-*-*-*-*-*-iso8859-*"), "-Misc-Fixed-Medium-R-Normal--18-120-100-100-C-90-iso8859-*");
    CHECK_EQ(X11FontSize::xlfd_with_charset_of(resolved, "-*-*-medium-r-normal--18-*-*-*-*-*-iso8859-1"), "-Misc-Fixed-Medium-R-Normal--18-120-100-100-C-90-iso8859-1");
    CHECK_EQ(X11FontSize::xlfd_with_charset_of(resolved, "9x18"), "-Misc-Fixed-Medium-R-Normal--18-120-100-100-C-90-*-*");
}

#endif
