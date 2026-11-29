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
#include "main-win/main-win-sound.h"
#include "main-win/main-win-term.h"
#include "main-win/main-win-utils.h"
#include "term/gameterm.h"
#include "util/enum-converter.h"
#include "view/map-tile-layout.h"
#ifdef JP
#include "main-win/main-win-ini-file.h"
#endif
#include <algorithm>
#include <cstring>
#include <fmt/format.h>
#include <string>

// main-win.cpp が定義する。設定の読み書きから参照する。
extern term_data data[MAX_TERM_DATA];
extern POINT normsize;
extern bool win_maximized;
extern std::filesystem::path wallpaper_path;
extern bool keep_subwindows;
extern std::filesystem::path path_ini_file;
extern bg_mode current_bg_mode;

constexpr auto DEFAULT_BG_FILENAME = "bg.bmp";

/*!
 * @brief Write the "prefs" for a single term
 */
static void save_prefs_aux(int i)
{
    term_data *td = &data[i];
    GAME_TEXT sec_name[128];
    char buf[1024];

    if (!td->w) {
        return;
    }

    wsprintfA(sec_name, "Term-%d", i);
    const auto &str_ini_file = path_ini_file.string();
    const auto *ini_file = str_ini_file.data();
    if (i > 0) {
        strcpy(buf, td->visible ? "1" : "0");
        WritePrivateProfileStringA(sec_name, "Visible", buf, ini_file);
    }

    auto pwchar = td->lf.lfFaceName[0] != '\0' ? td->lf.lfFaceName : _(L"ＭＳ ゴシック", L"Courier");
    WritePrivateProfileStringA(sec_name, "Font", to_multibyte(pwchar).c_str(), ini_file);

    wsprintfA(buf, "%d", td->lf.lfWidth);
    WritePrivateProfileStringA(sec_name, "FontWid", buf, ini_file);
    wsprintfA(buf, "%d", td->lf.lfHeight);
    WritePrivateProfileStringA(sec_name, "FontHgt", buf, ini_file);
    wsprintfA(buf, "%d", td->lf.lfWeight);
    WritePrivateProfileStringA(sec_name, "FontWgt", buf, ini_file);

    wsprintfA(buf, "%d", td->tile_wid);
    WritePrivateProfileStringA(sec_name, "TileWid", buf, ini_file);

    wsprintfA(buf, "%d", td->tile_hgt);
    WritePrivateProfileStringA(sec_name, "TileHgt", buf, ini_file);

    WINDOWPLACEMENT lpwndpl{};
    lpwndpl.length = sizeof(WINDOWPLACEMENT);
    GetWindowPlacement(td->w, &lpwndpl);

    RECT rc = lpwndpl.rcNormalPosition;
    if (i == 0) {
        wsprintfA(buf, "%d", normsize.x);
    } else {
        wsprintfA(buf, "%d", td->cols);
    }

    WritePrivateProfileStringA(sec_name, "NumCols", buf, ini_file);

    if (i == 0) {
        wsprintfA(buf, "%d", normsize.y);
    } else {
        wsprintfA(buf, "%d", td->rows);
    }

    WritePrivateProfileStringA(sec_name, "NumRows", buf, ini_file);
    if (i == 0) {
        strcpy(buf, IsZoomed(td->w) ? "1" : "0");
        WritePrivateProfileStringA(sec_name, "Maximized", buf, ini_file);
    }

    GetWindowRect(td->w, &rc);
    wsprintfA(buf, "%d", rc.left);
    WritePrivateProfileStringA(sec_name, "PositionX", buf, ini_file);

    wsprintfA(buf, "%d", rc.top);
    WritePrivateProfileStringA(sec_name, "PositionY", buf, ini_file);
    if (i > 0) {
        strcpy(buf, td->posfix ? "1" : "0");
        WritePrivateProfileStringA(sec_name, "PositionFix", buf, ini_file);
    }
}

#ifdef JP
//! ini を UTF-16LE にできたか。できなければ、BOM の無い ini に UTF-8 を書き込んで CP932 と混ぜないよう、設定を保存しない
static bool is_ini_utf16 = false;
#endif

/*!
 * @brief Write the "prefs"
 * We assume that the windows have all been initialized
 */
void save_prefs()
{
#ifdef JP
    if (!is_ini_utf16) {
        return;
    }

#endif
    const auto &str_ini_file = path_ini_file.string();
    const auto *ini_file = str_ini_file.data();
    char buf[128];
    wsprintfA(buf, "%d", arg_graphics);
    WritePrivateProfileStringA("Angband", "Graphics", buf, ini_file);

    strcpy(buf, arg_bigtile ? "1" : "0");
    WritePrivateProfileStringA("Angband", "Bigtile", buf, ini_file);
    WritePrivateProfileStringA("Angband", "Original32MapZoom", original_tiles::double_map_size ? "1" : "0", ini_file);

    strcpy(buf, arg_sound ? "1" : "0");
    WritePrivateProfileStringA("Angband", "Sound", buf, ini_file);
    WritePrivateProfileStringA("Angband", "SoundVolumeTableIndex", std::to_string(arg_sound_volume_table_index).data(), ini_file);

    strcpy(buf, arg_music ? "1" : "0");
    WritePrivateProfileStringA("Angband", "Music", buf, ini_file);
    strcpy(buf, use_pause_music_inactive ? "1" : "0");
    WritePrivateProfileStringA("Angband", "MusicVolumeTableIndex", std::to_string(arg_music_volume_table_index).data(), ini_file);
    WritePrivateProfileStringA("Angband", "MusicPauseInactive", buf, ini_file);

    wsprintfA(buf, "%d", current_bg_mode);
    WritePrivateProfileStringA("Angband", "BackGround", buf, ini_file);
    const auto &wallpaper_filename = wallpaper_path.string();
    WritePrivateProfileStringA("Angband", "BackGroundBitmap", !wallpaper_path.empty() ? wallpaper_filename.data() : DEFAULT_BG_FILENAME, ini_file);

    auto angband_dir_str = ANGBAND_DIR.string();
    const auto path_length = angband_dir_str.length() - 4; // "\lib" を除く.
    angband_dir_str = angband_dir_str.substr(0, path_length);
    const auto savefile_str = savefile.string();
    const auto savefile_dir_str = savefile_str.substr(0, path_length);
    if (angband_dir_str == savefile_dir_str) {
        const auto relative_path = fmt::format(".\\{}", std::string_view(savefile_str).substr(path_length));
        WritePrivateProfileStringA("Angband", "SaveFile", relative_path.data(), ini_file);
    } else {
        WritePrivateProfileStringA("Angband", "SaveFile", savefile_str.data(), ini_file);
    }

    strcpy(buf, keep_subwindows ? "1" : "0");
    WritePrivateProfileStringA("Angband", "KeepSubwindows", buf, ini_file);

    for (int i = 0; i < MAX_TERM_DATA; ++i) {
        save_prefs_aux(i);
    }
}

/*!
 * @brief callback for EnumDisplayMonitors API
 */
static BOOL CALLBACK monitor_enum_procedure([[maybe_unused]] HMONITOR hMon, [[maybe_unused]] HDC hdcMon, [[maybe_unused]] LPRECT lpMon, LPARAM dwDate)
{
    bool *result = (bool *)dwDate;
    *result = true;
    return false;
}

/*!
 * @brief Load the "prefs" for a single term
 */
static void load_prefs_aux(int i, const char *ini_file)
{
    term_data *td = &data[i];
    GAME_TEXT sec_name[128];
    wsprintfA(sec_name, "Term-%d", i);
    if (i > 0) {
        td->visible = (GetPrivateProfileIntA(sec_name, "Visible", td->visible, ini_file) != 0);
    }

    char tmp[1024]{};
    GetPrivateProfileStringA(sec_name, "Font", _("ＭＳ ゴシック", "Courier"), tmp, 127, ini_file);
    td->font_want = tmp;

    const auto hgt = 15;
    const auto wid = 0;
    td->lf.lfWidth = GetPrivateProfileIntA(sec_name, "FontWid", wid, ini_file);
    td->lf.lfHeight = GetPrivateProfileIntA(sec_name, "FontHgt", hgt, ini_file);
    td->lf.lfWeight = GetPrivateProfileIntA(sec_name, "FontWgt", 0, ini_file);

    td->tile_wid = GetPrivateProfileIntA(sec_name, "TileWid", td->lf.lfWidth, ini_file);
    td->tile_hgt = GetPrivateProfileIntA(sec_name, "TileHgt", td->lf.lfHeight, ini_file);

    td->cols = GetPrivateProfileIntA(sec_name, "NumCols", td->cols, ini_file);
    td->rows = GetPrivateProfileIntA(sec_name, "NumRows", td->rows, ini_file);
    normsize.x = td->cols;
    normsize.y = td->rows;

    if (i == 0) {
        win_maximized = (GetPrivateProfileIntA(sec_name, "Maximized", win_maximized, ini_file) != 0);
    }

    int posx = GetPrivateProfileIntA(sec_name, "PositionX", 0, ini_file);
    int posy = GetPrivateProfileIntA(sec_name, "PositionY", 0, ini_file);
    // 保存座標がモニタ内の領域にあるかチェック
    RECT rect = { posx, posy, posx + 128, posy + 128 };
    bool in_any_monitor = false;
    ::EnumDisplayMonitors(NULL, &rect, monitor_enum_procedure, (LPARAM)&in_any_monitor);
    if (in_any_monitor) {
        // いずれかのモニタに表示可能、ウインドウ位置を復元
        td->pos_x = posx;
        td->pos_y = posy;
    }

    if (i > 0) {
        td->posfix = (GetPrivateProfileIntA(sec_name, "PositionFix", td->posfix, ini_file) != 0);
    }
}

/*!
 * @brief Load the "prefs"
 */
void load_prefs()
{
#ifdef JP
    const auto prepared_ini = prepare_utf16_ini_file(path_ini_file);
    is_ini_utf16 = prepared_ini.is_utf16;
    const auto &str_ini_file = (prepared_ini.reading_copy ? prepared_ini.reading_copy->get_path() : path_ini_file).string();
#else
    const auto &str_ini_file = path_ini_file.string();
#endif
    const auto *ini_file = str_ini_file.data();
    arg_graphics = (byte)GetPrivateProfileIntA("Angband", "Graphics", enum2i(graphics_mode::GRAPHICS_NONE), ini_file);
    arg_bigtile = (GetPrivateProfileIntA("Angband", "Bigtile", false, ini_file) != 0);
    original_tiles::double_map_size = GetPrivateProfileIntA("Angband", "Original32MapZoom", false, ini_file) != 0;
    use_bigtile = arg_bigtile;
    arg_sound = (GetPrivateProfileIntA("Angband", "Sound", 0, ini_file) != 0);
    arg_sound_volume_table_index = std::clamp<int>(GetPrivateProfileIntA("Angband", "SoundVolumeTableIndex", 0, ini_file), 0, SOUND_VOLUME_TABLE.size() - 1);
    arg_music = (GetPrivateProfileIntA("Angband", "Music", 0, ini_file) != 0);
    arg_music_volume_table_index = std::clamp<int>(GetPrivateProfileIntA("Angband", "MusicVolumeTableIndex", 0, ini_file), 0, main_win_music::VOLUME_TABLE.size() - 1);
    use_pause_music_inactive = (GetPrivateProfileIntA("Angband", "MusicPauseInactive", 0, ini_file) != 0);
    current_bg_mode = static_cast<bg_mode>(GetPrivateProfileIntA("Angband", "BackGround", 0, ini_file));
    char wallpaper_buf[1024]{};
    GetPrivateProfileStringA("Angband", "BackGroundBitmap", DEFAULT_BG_FILENAME, wallpaper_buf, 1023, ini_file);
    wallpaper_path = wallpaper_buf;
    char savefile_buf[1024]{};
    GetPrivateProfileStringA("Angband", "SaveFile", "", savefile_buf, 1023, ini_file);
    const auto loaded_save_path = std::filesystem::path(savefile_buf).lexically_normal();
    if (loaded_save_path.is_relative()) {
        const auto angband_path = ANGBAND_DIR.parent_path().parent_path(); // remove "\\lib\\"
        savefile = angband_path / loaded_save_path;
    } else {
        savefile = loaded_save_path;
    }

    keep_subwindows = (GetPrivateProfileIntA("Angband", "KeepSubwindows", 0, ini_file) != 0);
    for (int i = 0; i < MAX_TERM_DATA; ++i) {
        load_prefs_aux(i, ini_file);
    }
}
