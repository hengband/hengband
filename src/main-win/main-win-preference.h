#pragma once
/*!
 * @file main-win-preference.h
 * @brief Windows版の ini に書く設定値。ウィンドウや画面の描画は扱わない
 */

#include <filesystem>
#include <string>
#include <string_view>
#include <tl/optional.hpp>

//! main-win.cpp の MAX_TERM_DATA と同じ個数。gameterm.h は angband.h を含むので、ここでは数だけを持つ
constexpr auto INI_PREFERENCE_TERM_COUNT = 8;

//! 保存するとき、ウィンドウから読み取った一つのターミナル
struct TermPreferenceInput {
    bool open = false; //!< ウィンドウが無いターミナルは ini に書かない
    bool visible = false;
    bool position_fixed = false;
    tl::optional<std::string> font; //!< 変換できなければ nullopt。ini の値を消す
    int font_wid = 0;
    int font_hgt = 0;
    int font_wgt = 0;
    int tile_wid = 0;
    int tile_hgt = 0;
    int cols = 0;
    int rows = 0;
    bool maximized = false;
    int position_x = 0;
    int position_y = 0;
};

//! ini の Term-N へ書く内容
struct TermSaveRecord {
    bool write_visible = false;
    bool visible = false;
    tl::optional<std::string> font;
    int font_wid = 0;
    int font_hgt = 0;
    int font_wgt = 0;
    int tile_wid = 0;
    int tile_hgt = 0;
    int cols = 0;
    int rows = 0;
    bool write_maximized = false;
    bool maximized = false;
    int position_x = 0;
    int position_y = 0;
    bool write_position_fixed = false;
    bool position_fixed = false;
};

//! プロファイル API が既定値を埋めたあとの、一つのターミナル
struct TermLoadInput {
    bool visible = false;
    std::string font;
    int font_wid = 0;
    int font_hgt = 0;
    int font_wgt = 0;
    int tile_wid = 0;
    int tile_hgt = 0;
    int cols = 0;
    int rows = 0;
    bool maximized = false;
    int position_x = 0;
    int position_y = 0;
    bool position_fixed = false;
};

//! ターミナルへ戻す内容。apply_* が偽の項目は、今のウィンドウ状態を残す
struct TermLoadResult {
    bool apply_visible = false;
    bool visible = false;
    std::string font;
    int font_wid = 0;
    int font_hgt = 0;
    int font_wgt = 0;
    int tile_wid = 0;
    int tile_hgt = 0;
    int cols = 0;
    int rows = 0;
    bool apply_maximized = false;
    bool maximized = false;
    bool apply_position = false;
    int position_x = 0;
    int position_y = 0;
    bool apply_position_fixed = false;
    bool position_fixed = false;
};

/*!
 * @brief ini のキーと設定値の対応
 * @details ウィンドウハンドル、モニタの列挙、プロファイル API は持たない。
 */
class IniPreferences {
public:
    static constexpr std::string_view default_background_file = "bg.bmp";

    static bool allows_save(bool ini_is_utf16, bool require_utf16);
    static int clamp_index(int value, int last_index);
    static std::string flag(bool value);
    static std::string number(int value);
    static std::string background_file_to_store(const std::filesystem::path &wallpaper);
    static std::string save_file_to_store(std::string_view angband_directory, std::string_view save_path);
    static std::filesystem::path save_file_from_store(const std::filesystem::path &angband_directory, std::string_view stored);
    static tl::optional<TermSaveRecord> term_for_save(int index, const TermPreferenceInput &window, int normal_columns, int normal_rows);

    TermLoadResult interpret_term(int index, const TermLoadInput &input, bool shown_on_monitor);
    int normal_columns() const;
    int normal_rows() const;

private:
    int normal_columns_ = 0;
    int normal_rows_ = 0;
};
