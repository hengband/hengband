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
#include <algorithm>
#include <cstring>
#include <fmt/format.h>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

// Debug 構成は未参照の関数をリンクから外さない。単体テストが ini の変換だけを呼んでも、
// 同じ翻訳単位の save_prefs / load_prefs が参照する user32 を解決する。
#pragma comment(lib, "user32.lib")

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

#ifdef JP
constexpr std::string_view UTF16LE_BOM = "\xff\xfe"; //!< UTF-16LE の BOM
constexpr std::string_view UTF16BE_BOM = "\xfe\xff"; //!< UTF-16BE の BOM
constexpr std::string_view UTF8_BOM = "\xef\xbb\xbf"; //!< UTF-8 の BOM

/*!
 * @brief ini ファイルの中身を読む
 * @param path ini ファイルのパス
 * @return ini の中身。ini が無ければ空。ini があっても読めなければ (ほかのプロセスが開いているなど) tl::nullopt
 */
tl::optional<std::string> read_ini_bytes(const std::filesystem::path &path)
{
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        if (ec) {
            return tl::nullopt;
        }

        return std::string();
    }

    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) {
        return tl::nullopt;
    }

    std::string bytes(std::istreambuf_iterator<char>(ifs), {});
    if (ifs.bad()) {
        return tl::nullopt;
    }

    return bytes;
}

/*!
 * @brief ini ファイルの中身を UTF-16 に変換する
 * @param text ini の中身 (BOM を除く)
 * @param code_page text のコードページ
 * @param flags MultiByteToWideChar() のフラグ
 * @return UTF-16 の中身。変換できない・NUL を含む (壊れている) なら tl::nullopt
 * @details 変換した文字列は NUL で切れるので、NUL の後ろを失って元の ini を上書きしないよう、NUL を含む ini は変換しない。
 */
tl::optional<std::wstring> decode_ini_text(std::string_view text, UINT code_page, DWORD flags)
{
    if (text.empty()) {
        return std::wstring();
    }

    if (text.find('\0') != std::string_view::npos) {
        return tl::nullopt;
    }

    to_wchar wide_text(text, code_page, flags);
    if (wide_text.wc_str() == nullptr) {
        return tl::nullopt;
    }

    return std::wstring(wide_text.wc_str());
}

/*!
 * @brief UTF-16LE (BOM 付き) の ini ファイルを書く
 * @param path 書くファイルのパス
 * @param wide ini の中身
 * @return 書けたら true
 */
bool write_utf16_ini_file(const std::filesystem::path &path, std::wstring_view wide)
{
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    ofs.write(UTF16LE_BOM.data(), UTF16LE_BOM.length());
    ofs.write(reinterpret_cast<const char *>(wide.data()), wide.length() * sizeof(wchar_t));
    ofs.close();
    return !ofs.fail();
}

/*!
 * @brief ini ファイルを UTF-16LE の中身で置き換える
 * @param path ini ファイルのパス
 * @param wide ini の中身
 * @return 置き換えられたら true
 * @details 失敗したときに設定を失わないよう、一時ファイルに書いてから置き換える。
 */
bool replace_with_utf16_ini_file(const std::filesystem::path &path, std::wstring_view wide)
{
    auto tmp_path = path;
    tmp_path += L".tmp";
    std::error_code ec;
    if (!write_utf16_ini_file(tmp_path, wide) || !MoveFileExW(tmp_path.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        std::filesystem::remove(tmp_path, ec);
        return false;
    }

    return true;
}

/*!
 * @brief UTF-16LE にできなかった ini を読むための写しを、一時フォルダに作る
 * @param wide ini の中身
 * @return 写し。中身が空か、作れなければ nullptr
 */
std::unique_ptr<TempFile> make_ini_reading_copy(std::wstring_view wide)
{
    if (wide.empty()) {
        return nullptr;
    }

    auto copy = std::make_unique<TempFile>();
    copy->close(); // 中身は write_utf16_ini_file() で書くので、TempFile のストリームは使わない (開けなかったことも問わない)
    if (copy->get_path().empty() || !write_utf16_ini_file(copy->get_path(), wide)) {
        return nullptr;
    }

    return copy;
}

/*!
 * @brief ini ファイルを UTF-16LE (BOM 付き) にする
 * @param path ini ファイルのパス
 * @details 日本語版は内部の文字コードが UTF-8 で、マニフェストで ANSI のコードページを UTF-8 にしているので、
 * A 版のプロファイルの API は BOM の無い ini の中身も UTF-8 として読み書きする。
 * そのままでは、旧版の日本語版が CP932 で書いた ini (フォント名など) を読めず、UTF-8 で書いた ini を旧版で読めない。
 * UTF-16LE の ini なら、A 版の API は ini の中身とプロセスの ANSI のコードページの間で変換するので、旧版でも今の版でも読み書きできる。
 * そこで、ini が無ければ BOM だけの ini を作り、BOM の無い ini は UTF-16LE に一度だけ変換する。
 * UTF-8 の BOM の付いた ini (エディタで UTF-8 で保存したもの) は UTF-8 として、BOM の無い ini は CP932 として読む
 * (旧版の日本語版は、ANSI のコードページが CP932 の日本語の Windows を前提にしていた)。
 * BOM の無い ini を UTF-8 として読めるかで決めないのは、CP932 の半角カナの並び (「ﾃｩ」の C3 A9 など) が UTF-8 としても読めるため。
 * 読めないバイトのある ini は、置き換えて元のバイト列を失わないよう、変換せずに残す (MB_ERR_INVALID_CHARS)。
 * UTF-16LE にできなかった ini (読めないバイトがある、読み取り専用で置き換えられないなど) は、
 * A 版の API で UTF-8 として読むとフォント名などが化けるので、UTF-16LE に変換した写しを一時フォルダに作って読む
 * (読めないバイトは置き換える)。
 * @return ini を UTF-16LE にできたか、と読むための写し。ini を開けない・UTF-16BE (エディタで保存したもの)・NUL を含むなら、写しを作らずに残す
 */
PreparedIniFile prepare_utf16_ini_file(const std::filesystem::path &path)
{
    // ini があっても読めなければ (ほかのプロセスが開いているなど)、設定を消さないよう何もしない
    const auto bytes = read_ini_bytes(path);
    if (!bytes) {
        return {};
    }

    if (bytes->starts_with(UTF16LE_BOM)) {
        return PreparedIniFile(true);
    }

    // UTF-16BE の ini はエディタで保存したもので、プロファイルの API では読めないが、読み替えずに残す
    if (bytes->starts_with(UTF16BE_BOM)) {
        return {};
    }

    const auto is_utf8 = bytes->starts_with(UTF8_BOM);
    const auto text = std::string_view(*bytes).substr(is_utf8 ? UTF8_BOM.length() : 0);
    const auto code_page = is_utf8 ? CP_UTF8 : SHIFT_JIS_CODE_PAGE;
    if (const auto wide = decode_ini_text(text, code_page, MB_ERR_INVALID_CHARS)) {
        if (replace_with_utf16_ini_file(path, *wide)) {
            return PreparedIniFile(true);
        }

        return PreparedIniFile(false, make_ini_reading_copy(*wide));
    }

    // 読めないバイトのある ini は、元の ini を上書きしないよう変換せずに残し、置き換えを許した写しを読む
    const auto wide = decode_ini_text(text, code_page, 0);
    return PreparedIniFile(false, wide ? make_ini_reading_copy(*wide) : nullptr);
}
#endif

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
