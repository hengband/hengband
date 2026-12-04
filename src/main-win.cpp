/*!
 * @file main-win.cpp
 * @brief Windows版の固有実装。メインエントリポイントを含む。
 * @date 2026/10/02
 * @author Hengband Team
 *
 * @details
 *
 * 【全体の概要】
 * このファイルは、変愚蛮怒およびそのフォークを Windows 環境で動作させるための Windows 固有部分を実装する。
 * 32ビット Windows API を基盤とする。
 * ゲームエンジンや DirectX のような、現在では一般的となっている描画ライブラリは使用していない。
 * タイルの描画処理など、一部の実装については現在も動作の詳細を調査中である。
 *
 * 【ライセンス条項】
 * Moria/Angband使用許諾
 * Copyright (c) 1997 Ben Harrison, Skirmantas Kligys, and others
 *
 * This software may be copied and distributed for educational, research,
 * and not for profit purposes provided that this copyright and statement
 * are included in all such copies.  Other copyrights may also apply.
 *
 * このソフトウェアは教育や研究のためならば、そして利益を目的としないのならば複写および配布してよい。
 * ただし、配布する全てのコピーにこの著作権表記と使用許諾文章が記載されていなければならない。
 * この表記に加えて別の著作権も適用する事ができる。
 *
 * 【コンパイル】
 * このファイルで変愚蛮怒およびそのフォークをコンパイルするには、MSVCを利用する必要がある。
 * GCC・Clang・Borland 系コンパイラなどでは、Windows API の一部が正しく解釈されない可能性がある (未検証)。
 * 公式のコンパイル環境は、本記事執筆時点で GitHub Runners の仮想環境 Windows Server 2025 / Visual Studio 2026 (18.10) である。
 * この環境には専用のプロジェクトファイル (Hengband.sln) と、プリコンパイル済ヘッダ (stdafx.h) を含む。
 * GitHub Runners は時間と共にバージョンアップされ、また仮想環境定義 (GitHub Actions) もソースコードとは別に保守される。
 * このため、最新のビルド環境は最新の Pull Request マージ記録を確認すること。
 * GitHub リポジトリ：https://github.com/hengband/hengband/
 *
 * 【設定ファイル】
 * "lib/pref/pref-win.prf" には、マクロトリガー (特殊キー) の表記定義 (T:)、マクロの動作 (A:)、そのマクロを呼び出すキー入力パターン (P:) が含まれる。
 * "lib/pref/font-win.prf" には、wall.bmp を使用する際の色と文字の対応関係が定義されている。
 * "lib/pref/graf-win.prf" には、"lib/xtra/graf" で定義されるタイルグラフィックを使用する際の属性値と文字の対応関係が定義されている。
 *
 * 【既知の実装上の注意】
 * term_xtra_win_clear() は、現在のウィンドウを低レベルで直接クリアし、必要に応じて境界線なども再描画するようにした方が、処理効率を改善できる可能性がある。
 * ウィンドウの「タイルサイズ」を選択する方法についても、より単純な実装が必要と考えられる。
 *
 * 各種の警告メッセージは、メインウィンドウ data[0].w が存在することを前提としている。
 * 初期化後の plog / quit は MessageBoxW() のオーナーに data[0].w を渡している。
 * ウィンドウ生成前は、plog_aux / quit_aux がオーナー NULL の MessageBoxW() を使う。
 * 既に起動している場合のエラーも MessageBoxW(NULL, ...) である。
 * NULL は所有ウィンドウを指定しないことを意味し、すべてのウィンドウより前面に表示されることは保証しない。
 * data[0].w の存在確認と、警告を前面に出すこととは、別の条件として扱う必要がある。
 *
 * メインウィンドウをユーザーが非表示にできるようにしてはいけない。
 * メインウィンドウを隠すと、メニューバーも表示されなくなるためである。
 *
 * 【フォーク元の開発者】
 * 原著作者 (Moria; written in VMS Pascal)：(The late) Robert Alan Koeneke, 1983
 * Unix版への移植 (UMoria; written in C)：James E. Wilson, 1987
 * Angband：Alex Cutler, Andy Astrand, 1990
 * PC Angband：Charles Teague, 1993
 * Zangband：Topi Ylinen, Robert Ruehlmann, Paul Sexton, Heino Vander Sanden, and others, 1994
 * Angband Windows版：
 * Ben Harrison (benh@phial.com),
 * Skirmantas Kligys (kligys@scf.usc.edu),
 * Ross E. Becker (beckerr@cis.ohio-state.edu),
 * Chris R. Martin (crm7479@tam2000.tamu.edu), and others, 1997
 */

#include "bot/bot-control-server.h"
#include "cmd-io/cmd-save.h"
#include "cmd-visual/cmd-draw.h"
#include "core/game-play.h"
#include "core/player-processor.h"
#include "core/score-file.h"
#include "core/scores.h"
#include "core/special-internal-keys.h"
#include "core/stuff-handler.h"
#include "core/visuals-reseter.h"
#include "game-option/runtime-arguments.h"
#include "game-option/special-options.h"
#include "headless-term/headless-term.h"
#include "io/files-util.h"
#include "io/input-key-acceptor.h"
#include "io/record-play-movie.h"
#include "io/screen-util.h"
#include "io/signal-handlers.h"
#include "io/write-diary.h"
#include "locale/multibyte-char.h"
#include "main-win/commandline-win.h"
#include "main-win/graphics-win.h"
#include "main-win/main-win-bg.h"
#include "main-win/main-win-exception.h"
#include "main-win/main-win-initialization.h"
#include "main-win/main-win-mci.h"
#include "main-win/main-win-menu.h"
#include "main-win/main-win-menuitem.h"
#include "main-win/main-win-module-path.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-term.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-wndproc.h"
#include "main/angband-initializer.h"
#include "main/sound-of-music.h"
#include "save/save.h"
#include "system/angband-version.h"
#include "system/angband.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "term/term-color-types.h"
#include "term/tile-layout.h"
#include "term/z-util.h"
#include "util/angband-files.h"
#include "util/bit-flags-calculator.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "view/display-scores.h"
#include "view/map-tile-layout.h"
#include "view/original-item-catalog.h"
#include "view/original-monster-catalog.h"
#include "view/original-player-tiles.h"
#include "view/original-symbol-tiles.h"
#include "view/original-tiles.h"
#include "wizard/spoiler-util.h"
#include "wizard/wizard-spoiler.h"
#include "world/world.h"
#include <algorithm>
#include <commdlg.h>
#include <cstdio>
#include <cstdlib>
#include <direct.h>
#include <filesystem>
#include <fmt/format.h>
#include <locale>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/*
 * Window names
 */
LPCWSTR win_term_name[] = { L"Hengband", L"Term-1", L"Term-2", L"Term-3", L"Term-4", L"Term-5", L"Term-6", L"Term-7" };

/*
 * An icon
 */
static HICON hIcon;

/*
 * Name of sub-window type
 */
static LPCWSTR AngList = L"AngList";

/*
 * Hack -- initialization list for "special_key"
 */
static byte special_key_list[] = {
    VK_CLEAR, VK_PAUSE, VK_CAPITAL, VK_KANA, VK_JUNJA, VK_FINAL, VK_KANJI, VK_CONVERT, VK_NONCONVERT, VK_ACCEPT, VK_MODECHANGE, VK_PRIOR, VK_NEXT, VK_END,
    VK_HOME, VK_LEFT, VK_UP, VK_RIGHT, VK_DOWN, VK_SELECT, VK_PRINT, VK_EXECUTE, VK_SNAPSHOT, VK_INSERT, VK_DELETE, VK_HELP, VK_APPS, VK_NUMPAD0, VK_NUMPAD1,
    VK_NUMPAD2, VK_NUMPAD3, VK_NUMPAD4, VK_NUMPAD5, VK_NUMPAD6, VK_NUMPAD7, VK_NUMPAD8, VK_NUMPAD9, VK_MULTIPLY, VK_ADD, VK_SEPARATOR, VK_SUBTRACT, VK_DECIMAL,
    VK_DIVIDE, VK_F1, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6, VK_F7, VK_F8, VK_F9, VK_F10, VK_F11, VK_F12, VK_F13, VK_F14, VK_F15, VK_F16, VK_F17, VK_F18, VK_F19,
    VK_F20, VK_F21, VK_F22, VK_F23, VK_F24, VK_NUMLOCK, VK_SCROLL, VK_ATTN, VK_CRSEL, VK_EXSEL, VK_EREOF, VK_PLAY, VK_ZOOM, VK_NONAME, VK_PA1,
    0 /* End of List */
};

static byte ignore_key_list[] = {
    VK_ESCAPE, VK_TAB, VK_SPACE, 'F', 'W', 'O', /*'H',*/ /* these are menu characters.*/
    VK_SHIFT, VK_CONTROL, VK_MENU, VK_LWIN, VK_RWIN, VK_LSHIFT, VK_RSHIFT, VK_LCONTROL, VK_RCONTROL, VK_LMENU, VK_RMENU, 0 /* End of List */
};

/*!
 * @brief Validate a directory
 */
static void validate_dir(const std::filesystem::path &s, bool vital)
{
    if (std::filesystem::is_directory(s)) {
        return;
    }

    const auto &dir = s.string();
    if (vital) {
        quit(fmt::format(_("必要なディレクトリ[{}]が見あたりません。", "Cannot find required directory:\n{}"), dir));
    } else if (mkdir(dir.data())) {
        quit(fmt::format("Unable to create directory:\n{}", dir));
    }
}

/*!
 * @brief Windows版ユーザ設定項目実装部(実装必須) /Interact with the User
 */
static errr term_user_win(int n)
{
    (void)n;
    return 0;
}

/*!
 * @brief カラーパレットの変更？
 */
static void refresh_color_table()
{
    for (int i = 0; i < 256; i++) {
        byte rv = angband_color_table[i][1];
        byte gv = angband_color_table[i][2];
        byte bv = angband_color_table[i][3];
        win_clr[i] = PALETTERGB(rv, gv, bv);
    }
}

/*!
 * @brief グラフィクスのモード変更
 */
static void change_graphics_mode(graphics_mode mode)
{
    graphics_mode ret = graphic.change_graphics(mode);
    if (ret != mode) {
        plog(_("グラフィクスを初期化できません!", "Cannot initialize graphics!"));
    }
    arg_graphics = static_cast<byte>(ret);
    use_graphics = (arg_graphics > 0);
    if (ret == graphics_mode::GRAPHICS_ORIGINAL_TERRAIN && original_tiles::double_map_size) {
        arg_bigtile = use_bigtile = true;
    }
}

/*!
 * @brief React to global changes
 */
static errr term_xtra_win_react(PlayerType *player_ptr)
{
    refresh_color_table();

    const byte current_mode = static_cast<byte>(graphic.get_mode());
    const auto was_zoomed = current_mode == enum2i(graphics_mode::GRAPHICS_ORIGINAL_TERRAIN) && original_tiles::double_map_size && use_bigtile;
    if (current_mode != arg_graphics) {
        change_graphics_mode(static_cast<graphics_mode>(arg_graphics));
        reset_visuals(player_ptr);
    }
    const auto now_zoomed = graphic.get_mode() == graphics_mode::GRAPHICS_ORIGINAL_TERRAIN && original_tiles::double_map_size && use_bigtile;
    if (was_zoomed != now_zoomed && AngbandWorld::get_instance().character_dungeon) {
        auto *previous = game_term;
        term_activate(&data[0].t);
        resize_map();
        term_activate(previous);
    }

    for (int i = 0; i < MAX_TERM_DATA; i++) {
        term_data *td = &data[i];
        if ((td->cols != td->t.wid) || (td->rows != td->t.hgt)) {
            rebuild_term(td);
        }
    }

    return 0;
}

/*!
 * @brief Hack -- clear the screen
 * @details
 * Make this more efficient
 */
static errr term_xtra_win_clear()
{
    term_data *td = (term_data *)(game_term->data);

    RECT rc;
    GetClientRect(td->w, &rc);

    HDC hdc = td->get_hdc();
    SetBkColor(hdc, RGB(0, 0, 0));
    SelectObject(hdc, td->font_id);
    ExtTextOut(hdc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);

    if (current_bg_mode != bg_mode::BG_NONE) {
        rc.left = 0;
        rc.top = 0;
        draw_bg(hdc, &rc);
    }

    td->refresh();
    return 0;
}

/*!
 * @brief Hack -- make a noise
 */
static errr term_xtra_win_noise()
{
    MessageBeep(MB_ICONASTERISK);
    return 0;
}

/*!
 * @brief Hack -- make a sound
 */
static errr term_xtra_win_sound(int v)
{
    if (!use_sound) {
        return 1;
    }
    return play_sound(v, SOUND_VOLUME_TABLE[arg_sound_volume_table_index]);
}

/*!
 * @brief Hack -- play a music
 */
static bool term_xtra_win_music(int n, int v)
{
    if (!use_music) {
        return false;
    }

    return main_win_music::play_music(n, v);
}

/*!
 * @brief Hack -- play a music matches a situation
 */
static bool term_xtra_win_scene(int v)
{
    // TODO 場面に合った壁紙変更対応
    if (!use_music) {
        return false;
    }

    main_win_music::play_music_scene(v);
    return true;
}

/*!
 * @brief Delay for "x" milliseconds
 */
static int term_xtra_win_delay(int v)
{
    Sleep(v);
    return 0;
}

/*!
 * @brief Do a "special thing"
 * @todo z-termに影響があるのでPlayerTypeの追加は保留
 */
static errr term_xtra_win(int n, int v)
{
    switch (n) {
    case TERM_XTRA_NOISE: {
        return term_xtra_win_noise();
    }
    case TERM_XTRA_FRESH: {
        term_data *td = (term_data *)(game_term->data);
        if (td->w) {
            UpdateWindow(td->w);
        }
        return 0;
    }
    case TERM_XTRA_MUSIC_BASIC:
    case TERM_XTRA_MUSIC_DUNGEON:
    case TERM_XTRA_MUSIC_QUEST:
    case TERM_XTRA_MUSIC_TOWN:
    case TERM_XTRA_MUSIC_MONSTER: {
        return term_xtra_win_music(n, v) ? 0 : 1;
    }
    case TERM_XTRA_MUSIC_MUTE:
        main_win_music::stop_music();
        return 0;
    case TERM_XTRA_SCENE: {
        return term_xtra_win_scene(v) ? 0 : 1;
    }
    case TERM_XTRA_SOUND: {
        return term_xtra_win_sound(v);
    }
    case TERM_XTRA_BORED: {
        return term_xtra_win_event(0);
    }
    case TERM_XTRA_EVENT: {
        return term_xtra_win_event(v);
    }
    case TERM_XTRA_FLUSH: {
        return term_xtra_win_flush();
    }
    case TERM_XTRA_CLEAR: {
        return term_xtra_win_clear();
    }
    case TERM_XTRA_REACT: {
        return term_xtra_win_react(p_ptr);
    }
    case TERM_XTRA_DELAY: {
        return term_xtra_win_delay(v);
    }
    }

    return 1;
}

/*!
 * @brief Create and initialize a "term_data" given a title
 */
static void term_data_link(term_data *td)
{
    term_type *t = &td->t;
    term_init(t, td->cols, td->rows, FILE_READ_BUFF_SIZE);
    t->soft_cursor = true;
    t->higher_pict = true;
    t->attr_blank = TERM_WHITE;
    t->char_blank = ' ';
    t->user_hook = term_user_win;
    t->xtra_hook = term_xtra_win;
    t->curs_hook = term_curs_win;
    t->bigcurs_hook = term_bigcurs_win;
    t->wipe_hook = term_wipe_win;
    // 文章のフックは const char * を渡す。描画関数は string_view なので、ここで作って渡す。
    // 日本語版は終端まで。英語版はマス数ぶん。
    t->text_hook = [](TERM_LEN column, TERM_LEN row, int cell_count, TERM_COLOR color, concptr text) -> errr {
#ifdef JP
        return term_text_win(column, row, cell_count, color, std::string_view(text));
#else
        return term_text_win(column, row, cell_count, color, std::string_view(text, static_cast<size_t>(cell_count)));
#endif
    };
    t->pict_hook = term_pict_win;
    t->data = (vptr)(td);
}

/*!
 * @brief Create the windows
 * @details
 * First, instantiate the "default" values, then read the "ini_file"
 * to over-ride selected values, then create the windows, and fonts.
 *
 * Must use SW_SHOW not SW_SHOWNA, since on 256 color display
 * must make active to realize the palette.
 */
static void init_windows()
{
    term_data *td;
    td = &data[0];
    *td = {};
    td->name = win_term_name[0];

    td->rows = MAIN_TERM_MIN_ROWS;
    td->cols = MAIN_TERM_MIN_COLS;
    td->visible = true;
    td->size_ow1 = 2;
    td->size_ow2 = 2;
    td->size_oh1 = 2;
    td->size_oh2 = 2;
    td->pos_x = 7 * 30;
    td->pos_y = 7 * 20;
    td->posfix = false;

    for (int i = 1; i < MAX_TERM_DATA; i++) {
        td = &data[i];
        *td = {};
        td->name = win_term_name[i];
        td->rows = TERM_DEFAULT_ROWS;
        td->cols = TERM_DEFAULT_COLS;
        td->visible = false;
        td->size_ow1 = 1;
        td->size_ow2 = 1;
        td->size_oh1 = 1;
        td->size_oh2 = 1;
        td->pos_x = (7 - i) * 30;
        td->pos_y = (7 - i) * 20;
        td->posfix = false;
    }

    load_prefs();

    /* Atrributes of main window */
    td = &data[0];
    td->dwStyle = (WS_OVERLAPPED | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_CAPTION | WS_VISIBLE);
    td->dwExStyle = 0;
    td->visible = true;

    /* Attributes of sub windows */
    for (int i = 1; i < MAX_TERM_DATA; i++) {
        td = &data[i];
        td->dwStyle = (WS_OVERLAPPED | WS_THICKFRAME | WS_SYSMENU);
        td->dwExStyle = (WS_EX_TOOLWINDOW);
    }

    /* Font of each window */
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        td = &data[i];
        wcsncpy(td->lf.lfFaceName, to_wchar(td->font_want).wc_str(), LF_FACESIZE);
        td->lf.lfCharSet = _(SHIFTJIS_CHARSET, DEFAULT_CHARSET);
        td->lf.lfPitchAndFamily = FIXED_PITCH | FF_DONTCARE;
        term_force_font(td);
        if (!td->tile_wid) {
            td->tile_wid = td->font_wid;
        }
        if (!td->tile_hgt) {
            td->tile_hgt = td->font_hgt;
        }
        term_getsize(td);
        term_window_resize(td);
    }

    /* Create sub windows */
    for (int i = MAX_TERM_DATA - 1; i >= 1; --i) {
        td = &data[i];

        my_td = td;
        td->w = CreateWindowExW(
            td->dwExStyle, AngList, td->name, td->dwStyle, td->pos_x, td->pos_y, td->size_wid, td->size_hgt, HWND_DESKTOP, NULL, hInstance, NULL);
        my_td = NULL;

        if (td->w == NULL) {
            quit(_("サブウィンドウに作成に失敗しました", "Failed to create sub-window"));
            return; // 静的解析対応.
        }

        td->size_hack = true;
        term_getsize(td);
        term_window_resize(td);

        if (td->visible) {
            ShowWindow(td->w, SW_SHOW);
        }
        td->size_hack = false;

        term_data_link(td);
        angband_terms[i] = &td->t;

        if (td->visible) {
            /* Activate the window */
            SetActiveWindow(td->w);
        }

        if (td->posfix) {
            term_window_pos(td, HWND_TOPMOST);
        } else {
            term_window_pos(td, td->w);
        }
    }

    /* Create main window */
    td = &data[0];
    my_td = td;
    td->w = CreateWindowExW(
        td->dwExStyle, AppName, _(L"変愚蛮怒", td->name), td->dwStyle,
        td->pos_x, td->pos_y, td->size_wid, td->size_hgt, HWND_DESKTOP, NULL, hInstance, NULL);
    my_td = NULL;

    if (td->w == NULL) {
        quit(_("メインウィンドウの作成に失敗しました", "Failed to create main window"));
        return; // 静的解析対応.
    }

    /* Resize */
    td->size_hack = true;
    term_getsize(td);
    term_window_resize(td);
    td->size_hack = false;

    term_data_link(td);
    angband_terms[0] = &td->t;
    normsize.x = td->cols;
    normsize.y = td->rows;

    if (win_maximized) {
        ShowWindow(td->w, SW_SHOWMAXIMIZED);
    } else {
        ShowWindow(td->w, SW_SHOW);
    }

    SetWindowPos(td->w, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    hbrYellow = CreateSolidBrush(win_clr[TERM_YELLOW]);
    (void)term_xtra_win_flush();
}

/*!
 * @brief Check for double clicked (or dragged) savefile
 * @details
 * Apparently, Windows copies the entire filename into the first
 * piece of the "command line string".  Perhaps we should extract
 * the "basename" of that filename and append it to the "save" dir.
 * @param savefile_option savefile path
 */
static void check_for_save_file(const std::string &savefile_option)
{
    if (savefile_option.empty()) {
        return;
    }

    savefile = savefile_option;
    validate_file(savefile);
    game_in_progress = true;
}

/*!
 * @brief Display warning message (see "z-util.c")
 */
static void hook_plog(std::string_view str)
{
    if (!str.empty()) {
        MessageBoxW(data[0].w, to_wchar(str).wc_str(), _(L"警告！", L"Warning"), MB_ICONEXCLAMATION | MB_OK);
    }
}

/*!
 * @brief Display error message and quit (see "z-util.c")
 */
static void hook_quit(std::string_view str)
{
    if (!str.empty()) {
        MessageBoxW(data[0].w, to_wchar(str).wc_str(), _(L"エラー！", L"Error"), MB_ICONEXCLAMATION | MB_OK | MB_ICONSTOP);
    }

    shutdown_bot_control_server();
    save_prefs();
    for (int i = MAX_TERM_DATA - 1; i >= 0; --i) {
        term_force_font(&data[i]);
        data[i].font_want = "";
        if (data[i].w) {
            DestroyWindow(data[i].w);
        }

        data[i].w = 0;
    }

    DeleteObject(hbrYellow);
    finalize_bg();
    graphic.finalize();
    finalize_sound();

    UnregisterClassW(AppName, hInstance);
    if (hIcon) {
        DestroyIcon(hIcon);
    }

    std::exit(0);
}

/*!
 * @brief Init some stuff
 */
static void init_stuff()
{
    char path[MAIN_WIN_MAX_PATH];
    const DWORD path_len = GetModuleFileNameA(hInstance, path, MAIN_WIN_MAX_PATH);
    const ModulePath module_path(std::string_view(path, path_len));
    path_ini_file = module_path.ini_file();

    const std::string lib_directory = module_path.lib_directory();
    validate_dir(lib_directory, true);
    init_file_paths(lib_directory);
    validate_dir(ANGBAND_DIR_APEX, false);
    validate_dir(ANGBAND_DIR_BONE, false);
    if (!is_directory(ANGBAND_DIR_EDIT)) {
        validate_dir(ANGBAND_DIR_DATA, true);
    } else {
        validate_dir(ANGBAND_DIR_DATA, false);
    }

    validate_dir(ANGBAND_DIR_FILE, true);
    validate_dir(ANGBAND_DIR_HELP, false);
    validate_dir(ANGBAND_DIR_INFO, false);
    validate_dir(ANGBAND_DIR_PREF, true);
    validate_dir(ANGBAND_DIR_SAVE, false);
    validate_dir(ANGBAND_DIR_USER, true);
    validate_dir(ANGBAND_DIR_XTRA, true);
    const auto path_news = path_build(ANGBAND_DIR_FILE, _("news_j.txt", "news.txt"));
    validate_file(path_news);

    ANGBAND_DIR_XTRA_GRAF = path_build(ANGBAND_DIR_XTRA, "graf");
    validate_dir(ANGBAND_DIR_XTRA_GRAF, true);

    ANGBAND_DIR_XTRA_SOUND = path_build(ANGBAND_DIR_XTRA, "sound");
    validate_dir(ANGBAND_DIR_XTRA_SOUND, false);

    ANGBAND_DIR_XTRA_MUSIC = path_build(ANGBAND_DIR_XTRA, "music");
    validate_dir(ANGBAND_DIR_XTRA_MUSIC, false);

    for (int i = 0; special_key_list[i]; ++i) {
        special_key[special_key_list[i]] = true;
    }

    for (int i = 0; ignore_key_list[i]; ++i) {
        ignore_key[ignore_key_list[i]] = true;
    }

    ANGBAND_SYS = "win";
    if (7 != GetKeyboardType(0)) {
        ANGBAND_KEYBOARD = "0";
    } else {
        switch (GetKeyboardType(1)) {
        case 0x0D01:
        case 0x0D02:
        case 0x0D03:
        case 0x0D04:
        case 0x0D05:
        case 0x0D06:
            /* NEC PC-98x1 */
            ANGBAND_KEYBOARD = "NEC98";
            break;
        default:
            /* PC/AT */
            ANGBAND_KEYBOARD = "JAPAN";
        }
    }
}

/*!
 * @brief 全スポイラー出力を行う
 * Create Spoiler files
 * @details スポイラー出力処理の成功、失敗に関わらずプロセスを終了する。
 */
void create_debug_spoiler()
{
    init_stuff();
    init_angband(p_ptr, true);

    // GUI アプリはコンソールを持たないことがあり、fmt::print() は書き込みに失敗すると例外を投げるので、std::fputs() で出力する
    switch (output_all_spoilers()) {
    case SpoilerOutputResultType::SUCCESSFUL:
        std::fputs("Successfully created a spoiler file.", stdout);
        break;
    case SpoilerOutputResultType::FILE_OPEN_FAILED:
        std::fputs("Cannot create spoiler file.", stderr);
        break;
    case SpoilerOutputResultType::FILE_CLOSE_FAILED:
        std::fputs("Cannot close spoiler file.", stderr);
        break;
    default:
        break;
    }

    quit("");
}

/*!
 * @brief メインウインドウ、サブウインドウのウインドウクラス登録
 */
static void register_wndclass()
{
    WNDCLASSW wc{};
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = main_window_procedure;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 4;
    wc.hInstance = hInstance;
    wc.hIcon = hIcon = LoadIconW(hInstance, AppName);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszMenuName = AppName;
    wc.lpszClassName = AppName;

    if (!RegisterClassW(&wc)) {
        std::exit(1);
    }

    wc.lpfnWndProc = sub_window_procedure;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = AngList;

    if (!RegisterClassW(&wc)) {
        std::exit(2);
    }
}

/*!
 * @brief 端末の準備が済んだ後に共通して行うゲームの初期化
 * @param shows_file_menu_prompt [ファイル]メニューの操作を促すメッセージを表示するか否か
 * @details
 * ウィンドウ版とヘッドレス版で共通の手順。TermCenteredOffsetSetterの寿命に
 * 依存するため、メッセージ表示までを1つの関数にまとめている。
 */
static void prepare_game_start(bool shows_file_menu_prompt)
{
    signals_init();
    term_activate(term_screen);
    TermCenteredOffsetSetter tcos(MAIN_TERM_MIN_COLS, MAIN_TERM_MIN_ROWS);

    init_angband(p_ptr, false);
    initialized = true;

    check_for_save_file(command_line.get_savefile_option());
    if (shows_file_menu_prompt) {
        prt(_("[ファイル] メニューの [新規] または [開く] を選択してください。", "[Choose 'New' or 'Open' from the 'File' menu]"), 23, _(8, 17));
        term_fresh();
    }
}

/*!
 * @brief コマンドライン全体を軽く走査し、--headless の指定があるかどうかだけを調べる
 * @details
 * is_already_running()のチェックはcommand_line.handle()（ひいてはarg_headlessの確定）より
 * 前にあるため、多重起動時の応答（ダイアログを出すかどうか）を分岐するには、フルの
 * オプション解釈を待たずに--headlessの有無だけを知る必要がある。値の妥当性検証は行わず、
 * 通常どおりcommand_line.handle()内のparse_runtime_option()に委ねる。
 */
static bool is_headless_launch_requested()
{
    int argc = 0;
    LPWSTR *argv = ::CommandLineToArgvW(::GetCommandLineW(), &argc);
    if (argv == nullptr) {
        return false;
    }

    const auto found = std::any_of(argv + 1, argv + argc, [](LPWSTR arg) {
        return std::wstring_view(arg) == L"--headless";
    });
    ::LocalFree(argv);
    return found;
}

/*!
 * @brief ヘッドレス端末でゲームを実行する
 * @return 正常に開始した場合0、端末の初期化に失敗した場合1
 * @details
 * ウィンドウもメッセージループも作らず、直ちにゲームを開始する。
 * plog/quit/coreの出力先はinit_headless_term()が標準エラー出力へ差し替えるため、
 * ここでは設定しない。
 *
 * ウィンドウ版と異なり[ファイル]メニューを経由しないため、開始するゲームは
 * コマンドラインで渡されたセーブファイルの有無で決まる。
 */
static int run_headless_game()
{
    // init_headless_term()が差し替えるplog()の出力先を確保する
    attach_console();
    init_stuff();

    // init_stuff()が設定したANGBAND_SYSはinit_headless_term()が上書きする
    if (init_headless_term() != 0) {
        return 1;
    }

    init_bot_control_server();
    prepare_game_start(false);
    play_game(p_ptr, savefile.empty(), false);
    quit("");
    return 0;
}

/*!
 * @brief ゲームのメインルーチン
 */
static int WINAPI game_main(_In_ HINSTANCE hInst)
{
#ifdef JP
    // C ランタイムのナローの文字列 (ctype・mbstowcs など) も内部の文字コードの UTF-8 にする (言語と地域は旧版と同じく日本)
    if (setlocale(LC_ALL, "ja_JP.UTF-8") == nullptr) {
        setlocale(LC_ALL, ".UTF-8");
    }
#else
    setlocale(LC_ALL, "ja_JP");
#endif
    hInstance = hInst;
    // コマンドライン引数の解釈中に出力し得る診断メッセージに名前を付けるため、
    // plog()/quit()を呼び得る処理より先に設定する
    program_name = VARIANT_NAME;
#ifdef JP
    // ANSI のコードページを UTF-8 にするマニフェストは Windows 10 1903 より前では効かず、
    // ファイル名や A 版の API の文字列を取り違えるので、起動しない
    if (GetACP() != CP_UTF8) {
        if (is_headless_launch_requested()) {
            attach_console();
            quit("This version of Hengband requires Windows 10 version 1903 or later.");
        }

        constexpr auto mes = L"このバージョンの変愚蛮怒は Windows 10 バージョン 1903 以降で動きます。";
        MessageBoxW(NULL, mes, L"エラー！", MB_ICONEXCLAMATION | MB_OK | MB_ICONSTOP);
        return 1;
    }
#endif
    if (is_already_running()) {
        if (is_headless_launch_requested()) {
            // モーダルダイアログは非対話環境で応答不能のままハングするため、
            // ヘッドレス起動時は標準エラー出力への通知と非ゼロ終了で応答する
            attach_console();
            quit("Hengband is already running.");
        }

        constexpr auto mes = _(L"変愚蛮怒はすでに起動しています。", L"Hengband is already running.");
        constexpr auto caption = _(L"エラー！", L"Error");
        MessageBoxW(NULL, mes, caption, MB_ICONEXCLAMATION | MB_OK | MB_ICONSTOP);
        return 0;
    }

    // handle()は--output-spoilersの処理でinit_angband()まで走らせ得るため、多重起動チェックの後に呼ぶ
    command_line.handle();
    if (arg_headless) {
        return run_headless_game();
    }

    register_wndclass();

    // before term_data initialize
    plog_aux = [](std::string_view str) {
        if (!str.empty()) {
            MessageBoxW(NULL, to_wchar(str).wc_str(), _(L"警告！", L"Warning"), MB_ICONEXCLAMATION | MB_OK);
        }
    };
    quit_aux = [](std::string_view str) {
        if (!str.empty()) {
            MessageBoxW(NULL, to_wchar(str).wc_str(), _(L"エラー！", L"Error"), MB_ICONEXCLAMATION | MB_OK | MB_ICONSTOP);
        }

        UnregisterClassW(AppName, hInstance);
        if (hIcon) {
            DestroyIcon(hIcon);
        }

        exit(0);
    };
    core_aux = quit_aux;

    init_stuff();
    refresh_color_table();
    init_windows();
    change_graphics_mode(static_cast<graphics_mode>(arg_graphics));
    change_bg_mode(current_bg_mode, true);

    // after term_data initialize
    plog_aux = hook_plog;
    quit_aux = hook_quit;
    core_aux = hook_quit;

    prepare_game_start(true);

    change_sound_mode(arg_sound);
    use_music = arg_music;
    if (use_music) {
        init_music();
    }

    // 端末が揃った後、最初のキー入力待ちより前に待ち受けを始める。
    // 次のループは自前のメッセージループでキー入力待ちではないため、
    // クライアントへの応答が始まるのはゲームが開始した後になる
    init_bot_control_server();

    // ユーザーがゲーム開始を選択するまで待つループ
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
        if (game_in_progress || movie_in_progress) {
            break;
        }
    }

    term_flush();
    if (movie_in_progress) {
        // selected movie
        play_game(p_ptr, false, true);
    } else if (savefile.empty()) {
        // new game
        play_game(p_ptr, true, false);
    } else {
        // selected savefile
        play_game(p_ptr, false, false);
    }

    quit("");
#ifdef WIN_DEBUG
    return 0;
#endif
}

/*!
 * @brief (Windows固有)Windowsアプリケーションとしてのエントリポイント
 */
int WINAPI WinMain(
    _In_ HINSTANCE hInst, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int)
{
#ifdef WIN_DEBUG
    return game_main(hInst);
#else
    try {
        return game_main(hInst);
    } catch (const std::exception &e) {
        handle_unexpected_exception(e);
        return 1;
    }
#endif
}
