/*!
 * @file x11-font-size.h
 * @date 2026/12/18
 * @author Habu
 * @brief X11 版のフォントの大きさや書体を変えるときの、大きさとフォント名の計算
 * @details X には依存しない。Windows では使わない
 */

#pragma once

#include <string>
#include <string_view>
#include <tl/optional.hpp>
#include <vector>

/*!
 * @brief フォントを一段大きく・小さくするときの、次の大きさと名前を求める
 * @details ビットマップフォントの名前は XLFD (-foundry-family-weight-slant-setwidth-style-pixel-point-resx-resy-spacing-width-registry-encoding)
 * をカンマで並べたフォントセットとして扱う
 */
class X11FontSize {
public:
    static constexpr int MIN_SIZE = 6; //!< 変えられる大きさの下限 (TrueType はポイント、ビットマップは画素)
    static constexpr int MAX_SIZE = 72; //!< 変えられる大きさの上限 (TrueType はポイント、ビットマップは画素)

    static tl::optional<int> next_truetype_size(double current, int step);
    static tl::optional<int> next_bitmap_size(int current, int step, const std::vector<std::vector<int>> &available_sizes);
    static std::vector<std::string> split_fontset(std::string_view name);
    static bool is_xlfd(std::string_view name);
    static tl::optional<int> xlfd_pixel_size(std::string_view xlfd);
    static bool is_scaled_xlfd(std::string_view xlfd);
    static std::string xlfd_with_pixel_size(std::string_view xlfd, int pixel_size);
    static std::string xlfd_any_size(std::string_view xlfd);
    static std::string xlfd_with_charset_of(std::string_view resolved, std::string_view pattern);
    static tl::optional<std::string> xlfd_family(std::string_view xlfd);
    static bool is_fixed_width_xlfd(std::string_view xlfd);
    static tl::optional<std::string> xlfd_spacing(std::string_view xlfd);
};
