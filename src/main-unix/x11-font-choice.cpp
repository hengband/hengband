/*!
 * @file x11-font-choice.cpp
 * @date 2026/12/18
 * @author Habu
 * @brief X11 版の設定のメニューで選ぶフォントの一覧と、選んだフォントの名前の実装
 * @details X には依存しない。Windows では使わない
 */

#include "main-unix/x11-font-choice.h"
#include "main-unix/x11-font-size.h"
#include "util/string-processor.h"
#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <fmt/format.h>
#include <iterator>
#include <set>
#include <utility>

namespace {
/*!
 * @brief 名前を大文字と小文字を区別せずに並べ、重なりを除く
 * @param names 名前
 * @param excluded 除く名前 (大文字と小文字を区別しない)
 * @return 並べた名前。大文字と小文字だけが違う名前は、先に現れたものを残す
 */
std::vector<std::string> sort_unique_ignoring_case(const std::vector<std::string> &names, const std::set<std::string> &excluded)
{
    std::set<std::string> seen = excluded;
    std::vector<std::string> sorted;
    for (const auto &name : names) {
        if (name.empty() || !seen.insert(str_tolower(name)).second) {
            continue;
        }

        sorted.push_back(name);
    }

    std::ranges::stable_sort(sorted, {}, [](const std::string &name) { return str_tolower(name); });
    return sorted;
}
}

/*!
 * @brief TrueType フォントのファミリの一覧を整える
 * @param families fontconfig で見つけたファミリ
 * @param generic_families 先頭に置く別名 (monospace など)。見つけたファミリに無くても置く
 * @return 別名を指定の順に置き、続けて残りのファミリを大文字と小文字を区別せずに並べた一覧。重なりは除く
 */
std::vector<std::string> X11FontChoice::sort_truetype_families(const std::vector<std::string> &families, const std::vector<std::string> &generic_families)
{
    std::set<std::string> excluded;
    for (const auto &family : generic_families) {
        excluded.insert(str_tolower(family));
    }

    auto sorted = generic_families;
    std::ranges::copy(sort_unique_ignoring_case(families, excluded), std::back_inserter(sorted));
    return sorted;
}

/*!
 * @brief ビットマップフォントの書体の一覧を作る
 * @param xlfds XListFonts() で見つけたフォントの XLFD
 * @return 文字の幅がそろったフォントの書体 ("-foundry-family-weight-slant-setwidth") を、大文字と小文字を区別せずに並べた一覧。
 * 拡大縮小で作るフォントしか無い書体は除く (ビットマップを引き伸ばして粗くなるため)
 */
std::vector<std::string> X11FontChoice::sort_bitmap_families(const std::vector<std::string> &xlfds)
{
    std::vector<std::string> families;
    for (const auto &xlfd : xlfds) {
        if (!X11FontSize::is_fixed_width_xlfd(xlfd) || X11FontSize::is_scaled_xlfd(xlfd) || !X11FontSize::xlfd_pixel_size(xlfd)) {
            continue;
        }

        if (auto family = X11FontSize::xlfd_family(xlfd); family) {
            families.push_back(std::move(*family));
        }
    }

    return sort_unique_ignoring_case(families, {});
}

/*!
 * @brief ビットマップフォントの書体の、ASCII を含むフォントを探す名前を作る
 * @param family 書体 ("-foundry-family-weight-slant-setwidth")
 * @return 大きさと文字の間隔をワイルドカードにし、文字集合を iso8859-1 にした XLFD
 */
std::string X11FontChoice::bitmap_family_pattern(std::string_view family)
{
    return fmt::format("{}-*-*-*-*-*-*-*-iso8859-1", family);
}

/*!
 * @brief 書体のフォントのうち、文字の幅がそろった版がある大きさと、その文字の間隔を求める
 * @param xlfds 書体のフォントの XLFD
 * @return 画素の大きさごとの文字の間隔 (c か m)。拡大縮小で作るフォントは数えない
 * @details 同じ書体でもプロポーショナルの版にしか無い大きさを選ぶと桁がそろわないので、その大きさは含めない
 */
std::map<int, std::string> X11FontChoice::fixed_width_spacings(const std::vector<std::string> &xlfds)
{
    std::map<int, std::string> spacings;
    for (const auto &xlfd : xlfds) {
        if (!X11FontSize::is_fixed_width_xlfd(xlfd) || X11FontSize::is_scaled_xlfd(xlfd)) {
            continue;
        }

        if (const auto pixel_size = X11FontSize::xlfd_pixel_size(xlfd); pixel_size) {
            spacings.try_emplace(*pixel_size, *X11FontSize::xlfd_spacing(xlfd));
        }
    }

    return spacings;
}

/*!
 * @brief 大きさを、今の大きさに近い順に並べる
 * @param sizes 選べる大きさ
 * @param current 今の大きさ
 * @return 今の大きさとの差が小さい順。差が同じなら小さい方を先にする
 */
std::vector<int> X11FontChoice::sizes_by_nearness(std::vector<int> sizes, int current)
{
    std::ranges::sort(sizes, [current](int a, int b) {
        const auto distance_a = std::abs(a - current);
        const auto distance_b = std::abs(b - current);
        return (distance_a < distance_b) || ((distance_a == distance_b) && (a < b));
    });
    return sizes;
}

/*!
 * @brief 測った文字の送り幅から、文字の幅がそろったフォントかを判断する
 * @param half_advances 半角の文字の送り幅 (画素)。フォントに無い文字は 0
 * @param full_advances 全角の文字の送り幅 (画素)。フォントに無い文字は 0。全角の文字を使わないときは空
 * @return 半角の文字の送り幅がすべて同じで、全角の文字がその 2 倍 (丸めの違いの 1 画素まで許す) なら true
 */
bool X11FontChoice::is_fixed_width(const std::vector<int> &half_advances, const std::vector<int> &full_advances)
{
    if (half_advances.empty() || (half_advances.front() <= 0)) {
        return false;
    }

    const auto half = half_advances.front();
    if (!std::ranges::all_of(half_advances, [half](int advance) { return advance == half; })) {
        return false;
    }

    return std::ranges::all_of(full_advances, [half](int advance) { return std::abs(advance - half * 2) <= 1; });
}

/*!
 * @brief フォントセットの最初の要素を、選んだ書体にした名前を作る
 * @param fontset 今のフォントセットの名前
 * @param family 選んだ書体 ("-foundry-family-weight-slant-setwidth")
 * @param pixel_size 画素の大きさ
 * @param spacing 文字の間隔 (c か m)。同じ書体のプロポーショナルの版を選ばないよう指定する
 * @return 最初の要素を、選んだ書体のその大きさで文字集合をワイルドカードにした XLFD に替え、
 * 残りの XLFD の要素も同じ大きさにしたフォントセットの名前。別名などの要素はそのまま残す
 * @details 文字集合をワイルドカードにして、ロケールが使うほかの文字集合もその書体から選べるようにする。
 * 残りの要素 (日本語版の既定の JIS X 0208 のフォントなど) は、その書体に無い文字集合の代わりに使う
 */
std::string X11FontChoice::bitmap_fontset_with_family(std::string_view fontset, std::string_view family, int pixel_size, std::string_view spacing)
{
    auto name = fmt::format("{}-*-{}-*-*-*-{}-*-*-*", family, pixel_size, spacing);
    const auto elements = X11FontSize::split_fontset(fontset);
    for (size_t i = 1; i < elements.size(); i++) {
        const auto &element = elements[i];
        name.append(",").append(X11FontSize::is_xlfd(element) ? X11FontSize::xlfd_with_pixel_size(element, pixel_size) : element);
    }

    return name;
}
