/*!
 * @file main-win-initialization.cpp
 * @brief Windows版固有実装(設定ファイルの読み書き)
 */

#include "main-win/main-win-initialization.h"
#include "game-option/runtime-arguments.h"
#include "game-option/special-options.h"
#include "io/files-util.h"
#include "main-win/graphics-win.h"
#include "main-win/main-win-bg.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-preference.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-window-frame.h"
#include "term/gameterm.h"
#include "util/enum-converter.h"
#include "view/map-tile-layout.h"
#ifdef JP
#include "main-win/main-win-ini-file.h"
#endif
#include <fmt/format.h>
#include <string>

AngbandIni AngbandIni::instance;

/*!
 * @brief プロセスで唯一の ini を返す
 * @return ANGBAND.INI のパスと読み書きを持つインスタンス
 */
AngbandIni &AngbandIni::get_instance()
{
    return instance;
}

/*!
 * @brief ANGBAND.INI のフルパスを覚える
 * @param file 実行ファイルの場所から決めたパス
 * @details ファイルは開かない。読み書きは load_prefs() と save_prefs() が行う。
 */
void AngbandIni::remember_path(const std::filesystem::path &file)
{
    this->path = file;
}

/*!
 * @brief ウィンドウとモニタから設定を読み、ターミナルへ戻す
 * @details 値の対応は IniPreferences が持つ。こちらは HWND とプロファイル API だけを扱う。
 */
class WindowPreferenceSource {
public:
    static TermPreferenceInput capture(int index);
    static bool shown_on_monitor(int x, int y);
    static void apply_term(int index, const TermLoadResult &loaded);

private:
    static BOOL CALLBACK monitor_enum_procedure(HMONITOR monitor, HDC dc, LPRECT rect, LPARAM parameter);
};

/*!
 * @brief ウィンドウが開いていれば、ini に書く材料を読む
 * @param index ターミナル番号
 * @return open が偽なら、サイズや座標は読まない
 */
TermPreferenceInput WindowPreferenceSource::capture(int index)
{
    const auto &td = data[index];
    TermPreferenceInput input;
    input.open = td.w != nullptr;
    if (!input.open) {
        return input;
    }

    input.visible = td.visible;
    input.position_fixed = td.posfix;
    const auto *face = td.lf.lfFaceName[0] != '\0' ? td.lf.lfFaceName : _(L"ＭＳ ゴシック", L"Courier");
    to_multibyte font(face);
    if (const auto *text = font.c_str()) {
        input.font = text;
    }

    input.font_wid = static_cast<int>(td.lf.lfWidth);
    input.font_hgt = static_cast<int>(td.lf.lfHeight);
    input.font_wgt = static_cast<int>(td.lf.lfWeight);
    input.tile_wid = td.tile_wid;
    input.tile_hgt = td.tile_hgt;
    input.cols = td.cols;
    input.rows = td.rows;

    WINDOWPLACEMENT placement{};
    placement.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(td.w, &placement);
    input.maximized = IsZoomed(td.w) != FALSE;
    RECT rect = placement.rcNormalPosition;
    GetWindowRect(td.w, &rect);
    input.position_x = static_cast<int>(rect.left);
    input.position_y = static_cast<int>(rect.top);
    return input;
}

/*!
 * @brief 座標を含む 128 ドット四方の矩形が、いずれかのモニタにあるか
 */
bool WindowPreferenceSource::shown_on_monitor(int x, int y)
{
    RECT rect{ x, y, x + 128, y + 128 };
    auto in_any_monitor = false;
    ::EnumDisplayMonitors(nullptr, &rect, monitor_enum_procedure, reinterpret_cast<LPARAM>(&in_any_monitor));
    return in_any_monitor;
}

/*!
 * @brief EnumDisplayMonitors が矩形を渡したら、モニタ内だと記録して列挙を止める
 */
BOOL CALLBACK WindowPreferenceSource::monitor_enum_procedure([[maybe_unused]] HMONITOR monitor, [[maybe_unused]] HDC dc, [[maybe_unused]] LPRECT rect, LPARAM parameter)
{
    auto *result = reinterpret_cast<bool *>(parameter);
    *result = true;
    return FALSE;
}

/*!
 * @brief 読み込んだターミナルの設定を、ウィンドウの状態へ戻す
 */
void WindowPreferenceSource::apply_term(int index, const TermLoadResult &loaded)
{
    auto &td = data[index];
    if (loaded.apply_visible) {
        td.visible = loaded.visible;
    }

    td.font_want = loaded.font;
    td.lf.lfWidth = loaded.font_wid;
    td.lf.lfHeight = loaded.font_hgt;
    td.lf.lfWeight = loaded.font_wgt;
    td.tile_wid = loaded.tile_wid;
    td.tile_hgt = loaded.tile_hgt;
    td.cols = loaded.cols;
    td.rows = loaded.rows;
    if (loaded.apply_maximized) {
        AngbandWindowFrame::get_instance().remember_maximized(loaded.maximized);
    }

    if (loaded.apply_position) {
        td.pos_x = loaded.position_x;
        td.pos_y = loaded.position_y;
    }

    if (loaded.apply_position_fixed) {
        td.posfix = loaded.position_fixed;
    }
}

/*!
 * @brief ini の一つのキーへ文字列を書く
 */
static void write_ini_value(const char *section, const char *key, const std::string &value, const char *ini_file)
{
    WritePrivateProfileStringA(section, key, value.data(), ini_file);
}

/*!
 * @brief 一つのターミナルを ini の Term-N へ書く
 */
static void write_term_record(int index, const TermSaveRecord &record, const char *ini_file)
{
    const auto section = fmt::format("Term-{}", index);
    const auto *section_name = section.data();
    if (record.write_visible) {
        write_ini_value(section_name, "Visible", IniPreferences::flag(record.visible), ini_file);
    }

    WritePrivateProfileStringA(section_name, "Font", record.font ? record.font->data() : nullptr, ini_file);
    write_ini_value(section_name, "FontWid", IniPreferences::number(record.font_wid), ini_file);
    write_ini_value(section_name, "FontHgt", IniPreferences::number(record.font_hgt), ini_file);
    write_ini_value(section_name, "FontWgt", IniPreferences::number(record.font_wgt), ini_file);
    write_ini_value(section_name, "TileWid", IniPreferences::number(record.tile_wid), ini_file);
    write_ini_value(section_name, "TileHgt", IniPreferences::number(record.tile_hgt), ini_file);
    write_ini_value(section_name, "NumCols", IniPreferences::number(record.cols), ini_file);
    write_ini_value(section_name, "NumRows", IniPreferences::number(record.rows), ini_file);
    if (record.write_maximized) {
        write_ini_value(section_name, "Maximized", IniPreferences::flag(record.maximized), ini_file);
    }

    write_ini_value(section_name, "PositionX", IniPreferences::number(record.position_x), ini_file);
    write_ini_value(section_name, "PositionY", IniPreferences::number(record.position_y), ini_file);
    if (record.write_position_fixed) {
        write_ini_value(section_name, "PositionFix", IniPreferences::flag(record.position_fixed), ini_file);
    }
}

/*!
 * @brief 開いているウィンドウの設定を ANGBAND.INI へ書く
 * @details ウィンドウは初期化済みである。日本語版では、ini が UTF-16LE でないときは書かない。
 */
void AngbandIni::save_prefs()
{
#ifdef JP
    if (!IniPreferences::allows_save(this->utf16, true)) {
        return;
    }

#endif
    const auto ini_path = this->path.string();
    const auto *ini_file = ini_path.data();
    write_ini_value("Angband", "Graphics", IniPreferences::number(arg_graphics), ini_file);
    write_ini_value("Angband", "Bigtile", IniPreferences::flag(arg_bigtile), ini_file);
    write_ini_value("Angband", "Original32MapZoom", IniPreferences::flag(original_tiles::double_map_size), ini_file);
    write_ini_value("Angband", "Sound", IniPreferences::flag(arg_sound), ini_file);
    write_ini_value("Angband", "SoundVolumeTableIndex", IniPreferences::number(arg_sound_volume_table_index), ini_file);
    write_ini_value("Angband", "Music", IniPreferences::flag(arg_music), ini_file);
    write_ini_value("Angband", "MusicVolumeTableIndex", IniPreferences::number(arg_music_volume_table_index), ini_file);
    write_ini_value("Angband", "MusicPauseInactive", IniPreferences::flag(AngbandMusic::get_instance().pauses_when_inactive()), ini_file);
    const auto &wallpaper = AngbandWallpaper::get_instance();
    write_ini_value("Angband", "BackGround", IniPreferences::number(enum2i(wallpaper.get_mode())), ini_file);
    write_ini_value("Angband", "BackGroundBitmap", IniPreferences::background_file_to_store(wallpaper.get_path()), ini_file);
    write_ini_value("Angband", "SaveFile", IniPreferences::save_file_to_store(ANGBAND_DIR.string(), savefile.string()), ini_file);
    write_ini_value("Angband", "KeepSubwindows", IniPreferences::flag(SubwindowVisibility::get_instance().keeps_subwindows()), ini_file);
    const auto &normal = AngbandWindowFrame::get_instance().normal_size();

    for (auto i = 0; i < MAX_TERM_DATA; ++i) {
        const auto record = IniPreferences::term_for_save(i, WindowPreferenceSource::capture(i), normal.x, normal.y);
        if (!record) {
            continue;
        }

        write_term_record(i, *record, ini_file);
    }
}

/*!
 * @brief プロファイルから一つのターミナルを読む。既定値は、今のターミナルの状態
 */
static TermLoadInput read_term_input(int index, const char *ini_file)
{
    const auto &td = data[index];
    const auto section = fmt::format("Term-{}", index);
    const auto *section_name = section.data();
    TermLoadInput input;
    if (index > 0) {
        input.visible = GetPrivateProfileIntA(section_name, "Visible", td.visible, ini_file) != 0;
    }

    char font[1024]{};
    GetPrivateProfileStringA(section_name, "Font", _("ＭＳ ゴシック", "Courier"), font, 127, ini_file);
    input.font = font;
    input.font_wid = static_cast<int>(GetPrivateProfileIntA(section_name, "FontWid", 0, ini_file));
    input.font_hgt = static_cast<int>(GetPrivateProfileIntA(section_name, "FontHgt", 15, ini_file));
    input.font_wgt = static_cast<int>(GetPrivateProfileIntA(section_name, "FontWgt", 0, ini_file));
    input.tile_wid = static_cast<int>(GetPrivateProfileIntA(section_name, "TileWid", input.font_wid, ini_file));
    input.tile_hgt = static_cast<int>(GetPrivateProfileIntA(section_name, "TileHgt", input.font_hgt, ini_file));
    input.cols = static_cast<int>(GetPrivateProfileIntA(section_name, "NumCols", td.cols, ini_file));
    input.rows = static_cast<int>(GetPrivateProfileIntA(section_name, "NumRows", td.rows, ini_file));
    if (index == 0) {
        input.maximized = GetPrivateProfileIntA(section_name, "Maximized", AngbandWindowFrame::get_instance().was_maximized(), ini_file) != 0;
    }

    input.position_x = static_cast<int>(GetPrivateProfileIntA(section_name, "PositionX", 0, ini_file));
    input.position_y = static_cast<int>(GetPrivateProfileIntA(section_name, "PositionY", 0, ini_file));
    if (index > 0) {
        input.position_fixed = GetPrivateProfileIntA(section_name, "PositionFix", td.posfix, ini_file) != 0;
    }

    return input;
}

/*!
 * @brief ANGBAND.INI から設定を読む
 * @details パスは remember_path() が覚えたものを使う。日本語版では、読む前に UTF-16LE へ揃える。
 */
void AngbandIni::load_prefs()
{
    const auto &ini_location = this->path;
#ifdef JP
    const auto prepared_ini = prepare_utf16_ini_file(ini_location);
    this->utf16 = prepared_ini.is_utf16;
    const auto ini_path = (prepared_ini.reading_copy ? prepared_ini.reading_copy->get_path() : ini_location).string();
#else
    const auto ini_path = ini_location.string();
#endif
    const auto *ini_file = ini_path.data();
    arg_graphics = static_cast<byte>(GetPrivateProfileIntA("Angband", "Graphics", enum2i(GraphicsMode::NONE), ini_file));
    arg_bigtile = GetPrivateProfileIntA("Angband", "Bigtile", false, ini_file) != 0;
    original_tiles::double_map_size = GetPrivateProfileIntA("Angband", "Original32MapZoom", false, ini_file) != 0;
    use_bigtile = arg_bigtile;
    arg_sound = GetPrivateProfileIntA("Angband", "Sound", 0, ini_file) != 0;
    arg_sound_volume_table_index = IniPreferences::clamp_index(static_cast<int>(GetPrivateProfileIntA("Angband", "SoundVolumeTableIndex", 0, ini_file)), static_cast<int>(SOUND_VOLUME_TABLE.size() - 1));
    arg_music = GetPrivateProfileIntA("Angband", "Music", 0, ini_file) != 0;
    arg_music_volume_table_index = IniPreferences::clamp_index(static_cast<int>(GetPrivateProfileIntA("Angband", "MusicVolumeTableIndex", 0, ini_file)), static_cast<int>(main_win_music::VOLUME_TABLE.size() - 1));
    AngbandMusic::get_instance().set_pauses_when_inactive(GetPrivateProfileIntA("Angband", "MusicPauseInactive", 0, ini_file) != 0);
    auto &background = AngbandWallpaper::get_instance();
    background.set_mode(static_cast<BackgroundMode>(GetPrivateProfileIntA("Angband", "BackGround", 0, ini_file)));
    char wallpaper[1024]{};
    GetPrivateProfileStringA("Angband", "BackGroundBitmap", std::string(IniPreferences::default_background_file).data(), wallpaper, 1023, ini_file);
    background.set_path(wallpaper);
    char save_file[1024]{};
    GetPrivateProfileStringA("Angband", "SaveFile", "", save_file, 1023, ini_file);
    savefile = IniPreferences::save_file_from_store(ANGBAND_DIR, save_file);
    SubwindowVisibility::get_instance().remember_subwindows(GetPrivateProfileIntA("Angband", "KeepSubwindows", 0, ini_file) != 0);

    IniPreferences preferences;
    for (auto i = 0; i < MAX_TERM_DATA; ++i) {
        const auto input = read_term_input(i, ini_file);
        const auto loaded = preferences.interpret_term(i, input, WindowPreferenceSource::shown_on_monitor(input.position_x, input.position_y));
        WindowPreferenceSource::apply_term(i, loaded);
    }

    AngbandWindowFrame::get_instance().remember_normal_size(preferences.normal_columns(), preferences.normal_rows());
}
