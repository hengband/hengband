/*!
 * @file x11-font-size.cpp
 * @date 2026/12/18
 * @author Habu
 * @brief X11 版のフォントの大きさや書体を変えるときの、大きさとフォント名の計算の実装
 * @details X には依存しない。Windows では使わない
 */

#include "main-unix/x11-font-size.h"
#include "util/enum-converter.h"
#include "util/string-processor.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ranges>

namespace {
//! XLFD の欄 (並びの順)
enum class XlfdField : uint8_t {
    FOUNDRY,
    FAMILY,
    WEIGHT,
    SLANT,
    SETWIDTH,
    ADD_STYLE,
    PIXEL_SIZE,
    POINT_SIZE,
    RESOLUTION_X,
    RESOLUTION_Y,
    SPACING,
    AVERAGE_WIDTH,
    REGISTRY,
    ENCODING,
};

//! 大きさで変わる欄。ほかの大きさのフォントを探すときと、大きさを変えるときに置き換える
constexpr std::array<XlfdField, 4> SIZE_DEPENDENT_FIELDS{ XlfdField::POINT_SIZE, XlfdField::RESOLUTION_X, XlfdField::RESOLUTION_Y, XlfdField::AVERAGE_WIDTH };

//! 文字集合を表す欄
constexpr std::array<XlfdField, 2> CHARSET_FIELDS{ XlfdField::REGISTRY, XlfdField::ENCODING };

/*!
 * @brief XLFD を欄に分ける
 * @param xlfd XLFD
 * @return 先頭の '-' を除いて '-' で区切った 14 の欄。XLFD の形でなければ tl::nullopt
 */
tl::optional<std::vector<std::string_view>> split_xlfd(std::string_view xlfd)
{
    if (!xlfd.starts_with('-')) {
        return tl::nullopt;
    }

    std::vector<std::string_view> fields;
    for (const auto field : std::views::split(xlfd.substr(1), '-')) {
        fields.emplace_back(field.begin(), field.end());
    }

    if (fields.size() != static_cast<size_t>(enum2i(XlfdField::ENCODING)) + 1) {
        return tl::nullopt;
    }

    return fields;
}

/*!
 * @brief 欄を '-' でつないで XLFD にする
 * @param fields XLFD の 14 の欄
 * @return XLFD
 */
std::string join_xlfd(const std::vector<std::string_view> &fields)
{
    std::string name;
    for (const auto field : fields) {
        name.append("-").append(field);
    }

    return name;
}

/*!
 * @brief XLFD の大きさの欄を置き換えた名前を作る
 * @param xlfd XLFD (is_xlfd() が true になるもの)
 * @param pixel_size 画素の大きさの欄に入れる値
 * @return 画素の大きさを置き換え、大きさで変わるほかの欄をワイルドカードにした XLFD
 */
std::string replace_size_fields(std::string_view xlfd, std::string_view pixel_size)
{
    auto fields = *split_xlfd(xlfd);
    fields[enum2i(XlfdField::PIXEL_SIZE)] = pixel_size;
    for (const auto field : SIZE_DEPENDENT_FIELDS) {
        fields[enum2i(field)] = "*";
    }

    return join_xlfd(fields);
}
}

/*!
 * @brief TrueType フォントを一段大きく・小さくしたときの大きさを求める
 * @param current 今の大きさ。端数があってもよい
 * @param step 大きくするなら正、小さくするなら負
 * @return 次の整数の大きさ (MIN_SIZE〜MAX_SIZE に収める)。それ以上大きく・小さくできないときは tl::nullopt
 */
tl::optional<int> X11FontSize::next_truetype_size(double current, int step)
{
    const auto next = (step > 0) ? static_cast<int>(std::floor(current)) + 1 : static_cast<int>(std::ceil(current)) - 1;
    const auto clamped = std::clamp(next, MIN_SIZE, MAX_SIZE);
    const auto moves = (step > 0) ? (clamped > current) : (clamped < current);
    if (!moves) {
        return tl::nullopt;
    }

    return clamped;
}

/*!
 * @brief ビットマップフォントを一段大きく・小さくしたときの大きさを求める
 * @param current 今の画素の大きさ
 * @param step 大きくするなら正、小さくするなら負
 * @param available_sizes フォントセットの要素ごとの、フォントがある画素の大きさ。どの大きさでも作れる要素は含めない
 * @return すべての要素にフォントがある、次の大きさ (MIN_SIZE〜MAX_SIZE)。どの要素も制約しないときは 1 ずつ変える。
 * 今の大きさが範囲の外なら、その向きにある範囲の中の大きさを返す。無いときは tl::nullopt
 */
tl::optional<int> X11FontSize::next_bitmap_size(int current, int step, const std::vector<std::vector<int>> &available_sizes)
{
    const auto is_available = [&](int size) {
        return std::ranges::all_of(available_sizes, [size](const auto &sizes) { return std::ranges::contains(sizes, size); });
    };

    const auto direction = (step > 0) ? 1 : -1;
    // 範囲の外の大きさから始めても、範囲の端から探して範囲の中へ戻せるようにする
    const auto start = std::clamp(current + direction, MIN_SIZE, MAX_SIZE);
    for (auto size = start; (size >= MIN_SIZE) && (size <= MAX_SIZE) && ((size - current) * direction > 0); size += direction) {
        if (is_available(size)) {
            return size;
        }
    }

    return tl::nullopt;
}

/*!
 * @brief フォントセットの名前を要素に分ける
 * @param name カンマで区切ったフォントの名前
 * @return 前後の空白を除いた要素。空の要素は含めない
 */
std::vector<std::string> X11FontSize::split_fontset(std::string_view name)
{
    auto elements = str_split(name, ',', true);
    std::erase_if(elements, [](const auto &element) { return element.empty(); });
    return elements;
}

/*!
 * @brief 名前が XLFD の形 (先頭が '-' で、14 の欄がある) かを調べる
 * @param name フォントの名前
 * @return XLFD の形なら true。別名 (fixed や 12x24 など) は false
 */
bool X11FontSize::is_xlfd(std::string_view name)
{
    return split_xlfd(name).has_value();
}

/*!
 * @brief XLFD の画素の大きさを読む
 * @param xlfd XLFD
 * @return 画素の大きさ。XLFD でないとき、欄が数でないとき (ワイルドカードなど)、0 (拡大縮小できるフォント) のときは tl::nullopt
 */
tl::optional<int> X11FontSize::xlfd_pixel_size(std::string_view xlfd)
{
    const auto fields = split_xlfd(xlfd);
    if (!fields) {
        return tl::nullopt;
    }

    const auto size = str_to_num<int>((*fields)[enum2i(XlfdField::PIXEL_SIZE)]);
    if (!size || (*size <= 0)) {
        return tl::nullopt;
    }

    return size;
}

/*!
 * @brief 拡大縮小できるフォントから作る XLFD かを調べる
 * @param xlfd XLFD
 * @return 平均の幅が 0 なら true
 * @details XListFonts() は、拡大縮小できるフォントを大きさ 0 の名前のほか、既定の大きさで作った名前
 * (12 ポイント・100 dpi の 17 画素など) でも返す。どちらも平均の幅が 0 になる
 */
bool X11FontSize::is_scaled_xlfd(std::string_view xlfd)
{
    const auto fields = split_xlfd(xlfd);
    return fields && ((*fields)[enum2i(XlfdField::AVERAGE_WIDTH)] == "0");
}

/*!
 * @brief XLFD の画素の大きさを変えた名前を作る
 * @param xlfd XLFD (is_xlfd() が true になるもの)
 * @param pixel_size 画素の大きさ
 * @return 画素の大きさを置き換えた XLFD。大きさで変わるポイントの大きさ・解像度・平均の幅はワイルドカードにする
 */
std::string X11FontSize::xlfd_with_pixel_size(std::string_view xlfd, int pixel_size)
{
    return replace_size_fields(xlfd, std::to_string(pixel_size));
}

/*!
 * @brief 開いたフォントの XLFD に、元の名前の文字集合の指定を写す
 * @param resolved 開いたフォントの XLFD (is_xlfd() が true になるもの)
 * @param pattern 元の名前
 * @return 文字集合 (registry と encoding の欄) を元の名前のものにした XLFD
 * @details 文字集合を省いたり、ワイルドカードにした名前は、フォントセットではロケールが使う文字集合ごとにフォントを選ぶ。
 * 別名 (12x24 など) も、Xlib はそのフォントの XLFD の文字集合をワイルドカードにして選ぶ。
 * 開いた 1 つのフォントの文字集合に固定すると、ほかの文字集合のフォントが欠けるので、元の指定に戻す。
 * 別名と欄を省いた XLFD は、文字集合をワイルドカードとみなす
 */
std::string X11FontSize::xlfd_with_charset_of(std::string_view resolved, std::string_view pattern)
{
    auto fields = *split_xlfd(resolved);
    const auto pattern_fields = split_xlfd(pattern);
    for (const auto field : CHARSET_FIELDS) {
        fields[enum2i(field)] = pattern_fields ? (*pattern_fields)[enum2i(field)] : std::string_view("*");
    }

    return join_xlfd(fields);
}

/*!
 * @brief XLFD の大きさをワイルドカードにした名前を作る
 * @param xlfd XLFD (is_xlfd() が true になるもの)
 * @return 画素とポイントの大きさ・解像度・平均の幅をワイルドカードにした XLFD。同じ書体のほかの大きさを探すのに使う
 */
std::string X11FontSize::xlfd_any_size(std::string_view xlfd)
{
    return replace_size_fields(xlfd, "*");
}

/*!
 * @brief XLFD の書体の部分を取り出す
 * @param xlfd XLFD
 * @return 先頭から幅の種類 (setwidth) までの "-foundry-family-weight-slant-setwidth"。XLFD でなければ tl::nullopt
 */
tl::optional<std::string> X11FontSize::xlfd_family(std::string_view xlfd)
{
    const auto fields = split_xlfd(xlfd);
    if (!fields) {
        return tl::nullopt;
    }

    const std::vector<std::string_view> family_fields(fields->begin(), fields->begin() + enum2i(XlfdField::ADD_STYLE));
    return join_xlfd(family_fields);
}

/*!
 * @brief 文字の幅がそろった XLFD かを調べる
 * @param xlfd XLFD
 * @return 文字の間隔 (spacing) が c (文字のセル) か m (等幅) なら true
 */
bool X11FontSize::is_fixed_width_xlfd(std::string_view xlfd)
{
    const auto spacing = xlfd_spacing(xlfd);
    return spacing && ((*spacing == "c") || (*spacing == "m"));
}

/*!
 * @brief XLFD の文字の間隔 (spacing) を読む
 * @param xlfd XLFD
 * @return 文字の間隔を小文字にしたもの (p・m・c)。XLFD でないときは tl::nullopt
 */
tl::optional<std::string> X11FontSize::xlfd_spacing(std::string_view xlfd)
{
    const auto fields = split_xlfd(xlfd);
    if (!fields) {
        return tl::nullopt;
    }

    return str_tolower((*fields)[enum2i(XlfdField::SPACING)]);
}
