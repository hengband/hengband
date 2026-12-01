/*!
 * @file main-win-preference.cpp
 * @brief ini のキーと設定値の対応
 */

#include "main-win/main-win-preference.h"
#include <algorithm>
#include <fmt/format.h>

/*!
 * @brief 設定を ini へ書いてよいか
 * @param ini_is_utf16 ini が UTF-16LE になっている
 * @param require_utf16 日本語版のように、UTF-16LE でない ini へは書かない
 * @return 書いてよければ true
 */
bool IniPreferences::allows_save(bool ini_is_utf16, bool require_utf16)
{
    if (!require_utf16) {
        return true;
    }

    return ini_is_utf16;
}

/*!
 * @brief 音量テーブルの添字を、テーブルの範囲へ収める
 * @param value ini から読んだ添字
 * @param last_index テーブルの最後の添字
 * @return 0 以上 last_index 以下の添字
 */
int IniPreferences::clamp_index(int value, int last_index)
{
    return std::clamp(value, 0, last_index);
}

/*!
 * @brief フラグを ini の "1" / "0" にする
 */
std::string IniPreferences::flag(bool value)
{
    return value ? "1" : "0";
}

/*!
 * @brief 整数を ini の十進表記にする
 */
std::string IniPreferences::number(int value)
{
    return fmt::format("{}", value);
}

/*!
 * @brief 壁紙のパスを ini に書くファイル名にする
 * @param wallpaper 空なら既定の bg.bmp
 * @return ini の BackGroundBitmap
 */
std::string IniPreferences::background_file_to_store(const std::filesystem::path &wallpaper)
{
    if (wallpaper.empty()) {
        return std::string(default_background_file);
    }

    return wallpaper.string();
}

/*!
 * @brief セーブファイルのパスを ini に書く形にする
 * @param angband_directory ANGBAND_DIR の文字列。末尾の "\\lib" 4 文字を比較から外す
 * @param save_path セーブファイルのパス
 * @return 変愚蛮怒のディレクトリ配下なら ".\\" からの相対パス。そうでなければそのまま
 * @details パスの正規化はしない。従来の文字列比較のままにする。
 */
std::string IniPreferences::save_file_to_store(std::string_view angband_directory, std::string_view save_path)
{
    const auto path_length = angband_directory.length() - 4;
    const auto angband_prefix = angband_directory.substr(0, path_length);
    const auto save_prefix = save_path.substr(0, path_length);
    if (angband_prefix == save_prefix) {
        return fmt::format(".\\{}", save_path.substr(path_length));
    }

    return std::string(save_path);
}

/*!
 * @brief ini に書いてあったセーブファイルのパスを、開くパスにする
 * @param angband_directory ANGBAND_DIR。相対パスは、その親の親へ繋ぐ
 * @param stored ini の SaveFile
 * @return 開くパス
 */
std::filesystem::path IniPreferences::save_file_from_store(const std::filesystem::path &angband_directory, std::string_view stored)
{
    const auto loaded = std::filesystem::path(stored).lexically_normal();
    if (loaded.is_relative()) {
        return angband_directory.parent_path().parent_path() / loaded;
    }

    return loaded;
}

/*!
 * @brief 一つのターミナルを ini に書く形へする
 * @param index ターミナル番号。0 がメインウィンドウ
 * @param window ウィンドウから読んだ値。open が偽なら書かない
 * @param normal_columns メインウィンドウの列数。サブウィンドウでは使わない
 * @param normal_rows メインウィンドウの行数。サブウィンドウでは使わない
 * @return 書く内容。ウィンドウが無ければ nullopt
 */
tl::optional<TermSaveRecord> IniPreferences::term_for_save(int index, const TermPreferenceInput &window, int normal_columns, int normal_rows)
{
    if (!window.open) {
        return tl::nullopt;
    }

    TermSaveRecord record;
    record.write_visible = index > 0;
    record.visible = window.visible;
    record.font = window.font;
    record.font_wid = window.font_wid;
    record.font_hgt = window.font_hgt;
    record.font_wgt = window.font_wgt;
    record.tile_wid = window.tile_wid;
    record.tile_hgt = window.tile_hgt;
    if (index == 0) {
        record.cols = normal_columns;
        record.rows = normal_rows;
    } else {
        record.cols = window.cols;
        record.rows = window.rows;
    }

    record.write_maximized = index == 0;
    record.maximized = window.maximized;
    record.position_x = window.position_x;
    record.position_y = window.position_y;
    record.write_position_fixed = index > 0;
    record.position_fixed = window.position_fixed;
    return record;
}

/*!
 * @brief プロファイルから読んだ一つのターミナルを、ウィンドウへ戻す形にする
 * @param index ターミナル番号。0 がメインウィンドウ
 * @param input プロファイル API が既定値を埋めた値
 * @param shown_on_monitor 保存座標を含む矩形が、いずれかのモニタにある
 * @return 戻す内容。列と行は、呼ぶたびに通常サイズとして覚え、最後のターミナルが残る
 */
TermLoadResult IniPreferences::interpret_term(int index, const TermLoadInput &input, bool shown_on_monitor)
{
    TermLoadResult result;
    result.apply_visible = index > 0;
    result.visible = input.visible;
    result.font = input.font;
    result.font_wid = input.font_wid;
    result.font_hgt = input.font_hgt;
    result.font_wgt = input.font_wgt;
    result.tile_wid = input.tile_wid;
    result.tile_hgt = input.tile_hgt;
    result.cols = input.cols;
    result.rows = input.rows;
    result.apply_maximized = index == 0;
    result.maximized = input.maximized;
    result.apply_position = shown_on_monitor;
    result.position_x = input.position_x;
    result.position_y = input.position_y;
    result.apply_position_fixed = index > 0;
    result.position_fixed = input.position_fixed;
    this->normal_columns_ = input.cols;
    this->normal_rows_ = input.rows;
    return result;
}

/*!
 * @brief 読み込んだターミナルのうち、最後の列数
 */
int IniPreferences::normal_columns() const
{
    return this->normal_columns_;
}

/*!
 * @brief 読み込んだターミナルのうち、最後の行数
 */
int IniPreferences::normal_rows() const
{
    return this->normal_rows_;
}
