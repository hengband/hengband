/*!
 * @file x11-font-choice.h
 * @date 2026/12/18
 * @author Habu
 * @brief X11 版の設定のメニューで選ぶフォントの一覧と、選んだフォントの名前
 * @details X には依存しない。フォントを探すのは main-x11.cpp が受け持つ。Windows では使わない
 */

#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

/*!
 * @brief 設定のメニューで選ぶフォントの一覧を整え、選んだ書体のフォントの名前を作る
 */
class X11FontChoice {
public:
    static std::vector<std::string> sort_truetype_families(const std::vector<std::string> &families, const std::vector<std::string> &generic_families);
    static std::vector<std::string> sort_bitmap_families(const std::vector<std::string> &xlfds);
    static std::string bitmap_family_pattern(std::string_view family);
    static std::map<int, std::string> fixed_width_spacings(const std::vector<std::string> &xlfds);
    static std::vector<int> sizes_by_nearness(std::vector<int> sizes, int current);
    static bool is_fixed_width(const std::vector<int> &half_advances, const std::vector<int> &full_advances);
    static std::string bitmap_fontset_with_family(std::string_view fontset, std::string_view family, int pixel_size, std::string_view spacing);
};
