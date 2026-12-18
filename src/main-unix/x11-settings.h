/*!
 * @file x11-settings.h
 * @date 2026/12/19
 * @author Habu
 * @brief X11 版のウィンドウの設定 (x11.json) の読み書きと重ね合わせ
 * @details X には依存しない。Windows では使わない
 */

#pragma once

#include "system/gamevalue.h"
#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <tl/expected.hpp>
#include <tl/optional.hpp>

//! タイルの種類
enum class X11Graphics : uint8_t {
    NONE, //!< タイルを使わず文字で描く
    ORIGINAL, //!< 8x8 のタイル
    ADAM_BOLT, //!< 16x16 のタイル
    ORIGINAL_TERRAIN, //!< Original32 のタイル
};

//! 1 つのターミナルのウィンドウの設定。指定の無い項目は tl::nullopt
struct X11TermSettings {
    tl::optional<std::string> truetype_font{}; //!< TrueType フォント (Xft) の名前
    tl::optional<std::string> bitmap_font{}; //!< ビットマップフォント (フォントセット) の名前
    tl::optional<int> cols{}; //!< 列数
    tl::optional<int> rows{}; //!< 行数
    tl::optional<int> x{}; //!< ウィンドウの枠の左端 (画面の画素)
    tl::optional<int> y{}; //!< ウィンドウの枠の上端 (画面の画素)
    tl::optional<int> inner_border_x{}; //!< 文字の左右の余白 (画素)
    tl::optional<int> inner_border_y{}; //!< 文字の上下の余白 (画素)
    tl::optional<bool> visible{}; //!< ウィンドウを表示するか (メインのウィンドウは常に表示する)
    tl::optional<bool> use_common_font{}; //!< 共通のフォント (X11Settings::common_font) を使うか
};

//! 共通のフォントの設定。指定の無い種類は tl::nullopt
struct X11FontNames {
    tl::optional<std::string> truetype_font{}; //!< TrueType フォント (Xft) の名前
    tl::optional<std::string> bitmap_font{}; //!< ビットマップフォント (フォントセット) の名前
};

/*!
 * @brief 使う種類のフォントの欄を返す
 * @param term ターミナルの設定
 * @param use_truetype TrueType フォントを使うか
 * @return TrueType なら truetype_font、ビットマップなら bitmap_font の欄
 */
inline tl::optional<std::string> &font_slot(X11TermSettings &term, bool use_truetype)
{
    return use_truetype ? term.truetype_font : term.bitmap_font;
}

/*!
 * @brief 使う種類のフォントの欄を返す (読むだけ)
 * @param term ターミナルの設定
 * @param use_truetype TrueType フォントを使うか
 * @return TrueType なら truetype_font、ビットマップなら bitmap_font の欄
 */
inline const tl::optional<std::string> &font_slot(const X11TermSettings &term, bool use_truetype)
{
    return use_truetype ? term.truetype_font : term.bitmap_font;
}

/*!
 * @brief 使う種類の共通のフォントの欄を返す
 * @param fonts 共通のフォントの設定
 * @param use_truetype TrueType フォントを使うか
 * @return TrueType なら truetype_font、ビットマップなら bitmap_font の欄
 */
inline tl::optional<std::string> &font_slot(X11FontNames &fonts, bool use_truetype)
{
    return use_truetype ? fonts.truetype_font : fonts.bitmap_font;
}

/*!
 * @brief 使う種類の共通のフォントの欄を返す (読むだけ)
 * @param fonts 共通のフォントの設定
 * @param use_truetype TrueType フォントを使うか
 * @return TrueType なら truetype_font、ビットマップなら bitmap_font の欄
 */
inline const tl::optional<std::string> &font_slot(const X11FontNames &fonts, bool use_truetype)
{
    return use_truetype ? fonts.truetype_font : fonts.bitmap_font;
}

//! X11 版の設定。指定の無い項目は tl::nullopt
struct X11Settings {
    tl::optional<bool> use_truetype{}; //!< フォントの種類。TrueType フォントなら true、ビットマップフォントなら false
    tl::optional<int> term_count{}; //!< 表示するターミナルの数 (先頭から数える)。ターミナルごとの visible が無いときに使う
    X11FontNames common_font{}; //!< 共通のフォント。use_common_font のターミナルが使う
    tl::optional<X11Graphics> graphics{}; //!< タイルの種類
    tl::optional<bool> bigtile{}; //!< ビッグタイル (2 倍幅のタイル) で描くか
    tl::optional<bool> double_map_size{}; //!< Original32 のタイルで地図を 2 倍に拡大するか
    tl::optional<bool> sound{}; //!< 効果音を鳴らすか
    tl::optional<bool> music{}; //!< BGM を鳴らすか
    std::array<X11TermSettings, MAX_TERM_DATA> terms{};
};

//! 設定を既定値で補った、ウィンドウの配置
struct X11WindowLayout {
    int cols; //!< 列数
    int rows; //!< 行数
    tl::optional<int> x{}; //!< 枠の左端。x と y の両方があるときだけ置く位置を決める
    tl::optional<int> y{}; //!< 枠の上端
    int inner_border_x; //!< 文字の左右の余白
    int inner_border_y; //!< 文字の上下の余白
};

//! 環境変数を読む関数。無い環境変数は tl::nullopt を返す
using X11EnvironmentLookup = std::function<tl::optional<std::string>(std::string_view)>;

/*!
 * @brief 設定ファイル (x11.json) の読み書き
 */
class X11SettingsFile {
public:
    static constexpr std::string_view FILE_NAME = "x11.json";

    //! サブウィンドウの列数・行数の上限 (大きさのヒント WM_NORMAL_HINTS の最大の大きさ)
    static constexpr int MAX_TERM_LENGTH = 256;

    //! メインのウィンドウの列数・行数の上限 (大きさのヒントの最大の大きさ)
    static constexpr int MAX_MAIN_TERM_LENGTH = 255;

    /*!
     * @brief ターミナルの列数・行数の上限を返す
     * @param is_main メインのウィンドウか
     * @return メインのウィンドウなら MAX_MAIN_TERM_LENGTH、サブウィンドウなら MAX_TERM_LENGTH
     */
    static constexpr int max_term_length(bool is_main)
    {
        return is_main ? MAX_MAIN_TERM_LENGTH : MAX_TERM_LENGTH;
    }

    static tl::optional<X11Settings> parse(std::string_view text);
    static std::string dump(const X11Settings &settings);
    static tl::expected<X11Settings, std::string> load(const std::filesystem::path &path);
    static bool save(const std::filesystem::path &path, const X11Settings &settings);
};

/*!
 * @brief 設定の重ね合わせと、既定値で補った配置
 */
class X11SettingsResolver {
public:
    static X11Settings read_environment(const X11EnvironmentLookup &lookup, bool use_truetype);
    static bool has_environment_font(const X11EnvironmentLookup &lookup);
    static bool resolve_use_truetype(const X11Settings &file_settings, const X11Settings &command_line_settings, bool has_environment_font, bool default_use_truetype);
    static X11Settings overlay(const X11Settings &lower, const X11Settings &upper);
    static X11WindowLayout layout(const X11TermSettings &term, bool is_main);
    static std::array<bool, MAX_TERM_DATA> visibility(const X11Settings &settings, int default_term_count);
    static bool uses_common_font(const X11TermSettings &file_term, const X11TermSettings &environment_term, bool has_own_default_font);
};
