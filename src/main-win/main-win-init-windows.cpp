/*!
 * @file main-win-init-windows.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief 設定を読み、ターミナルのウィンドウを作る
 */

#include "main-win/main-win-init-windows.h"
#include "locale/language-switcher.h"
#include "main-win/main-win-define.h"
#include "main-win/main-win-game-main.h"
#include "main-win/main-win-initialization.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-hook.h"
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-term.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-window-creation.h"
#include "main-win/main-win-window-frame.h"
#include "main-win/main-win-wndclass.h"
#include "main-win/main-win-wndproc.h"
#include "term/term-color-types.h"
#include "term/z-util.h"

/*!
 * @brief 設定を読む前の配置を、各ターミナルへ書く
 */
static void apply_initial_geometry()
{
    for (auto i = 0; i < MAX_TERM_DATA; i++) {
        auto *td = &data[i];
        *td = {};
        const WindowDefaults defaults(i);
        const auto geometry = defaults.geometry();
        td->name = geometry.name;
        td->rows = geometry.rows;
        td->cols = geometry.cols;
        td->visible = geometry.visible;
        td->size_ow1 = geometry.margin;
        td->size_ow2 = geometry.margin;
        td->size_oh1 = geometry.margin;
        td->size_oh2 = geometry.margin;
        td->pos_x = geometry.pos_x;
        td->pos_y = geometry.pos_y;
        td->posfix = geometry.position_fixed;
    }
}

/*!
 * @brief 設定を読んだ後のスタイルを、各ターミナルへ書く
 * @details メインは表示を強制する。サブの表示は変えない
 */
static void apply_window_styles()
{
    for (auto i = 0; i < MAX_TERM_DATA; i++) {
        auto *td = &data[i];
        const WindowDefaults defaults(i);
        const auto style = defaults.style();
        td->dwStyle = style.style;
        td->dwExStyle = style.extended_style;
        if (style.force_visible) {
            td->visible = true;
        }
    }
}

/*!
 * @brief 各ターミナルのフォントを作り、タイル寸法が無ければフォント寸法にする
 * @details この段階では size_hack を立てない
 */
static void prepare_window_fonts()
{
    for (auto i = 0; i < MAX_TERM_DATA; i++) {
        auto *td = &data[i];
        wcsncpy(td->lf.lfFaceName, to_wchar(td->font_want).wc_str(), LF_FACESIZE);
        if (TerminalFont::charset() == TerminalFontCharset::ShiftJis) {
            td->lf.lfCharSet = SHIFTJIS_CHARSET;
        } else {
            td->lf.lfCharSet = DEFAULT_CHARSET;
        }
        td->lf.lfPitchAndFamily = FIXED_PITCH | FF_DONTCARE;
        term_force_font(td);
        const auto tiles = TileSizeFallback(td->tile_wid, td->tile_hgt, td->font_wid, td->font_hgt).pixels();
        td->tile_wid = tiles.width;
        td->tile_hgt = tiles.height;
        term_getsize(td);
        term_window_resize(td);
    }
}

/*!
 * @brief サブウィンドウを1つ作る
 * @param index 1 以上のターミナル番号
 * @details size_hack は寸法を取り直す間だけ立て、その間に表示する
 */
static void create_sub_window(const int index)
{
    auto *td = &data[index];

    my_td = td;
    td->w = CreateWindowExW(
        td->dwExStyle, ANGBAND_WINDOW_CLASS.data(), td->name.data(), td->dwStyle, td->pos_x, td->pos_y, td->size_wid, td->size_hgt, HWND_DESKTOP, NULL, AngbandProcess::get_instance().handle(), NULL);
    my_td = NULL;

    if (td->w == NULL) {
        quit(_("サブウィンドウに作成に失敗しました", "Failed to create sub-window"));
        return; // 静的解析対応.
    }

    td->size_hack = true;
    term_getsize(td);
    term_window_resize(td);

    const auto presentation = SubWindowPresentationPlan(td->visible, td->posfix).presentation();
    if (presentation.show) {
        ShowWindow(td->w, SW_SHOW);
    }
    td->size_hack = false;

    term_data_link(td);
    angband_terms[index] = &td->t;

    if (presentation.activate) {
        /* Activate the window */
        SetActiveWindow(td->w);
    }

    if (presentation.z_order == SubWindowZOrder::Topmost) {
        term_window_pos(td, HWND_TOPMOST);
    } else {
        term_window_pos(td, td->w);
    }
}

/*!
 * @brief メインウィンドウを作る
 * @details size_hack は寸法を取り直す間だけ立て、表示はその後に行う
 */
static void create_main_window()
{
    auto *td = &data[0];
    my_td = td;
    const auto title = MainWindowTitle(td->name).text();
    td->w = CreateWindowExW(
        td->dwExStyle, APPLICATION_NAME.data(), title.data(), td->dwStyle,
        td->pos_x, td->pos_y, td->size_wid, td->size_hgt, HWND_DESKTOP, NULL, AngbandProcess::get_instance().handle(), NULL);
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
    auto &frame = AngbandWindowFrame::get_instance();
    frame.remember_normal_size(td->cols, td->rows);

    if (frame.was_maximized()) {
        ShowWindow(td->w, SW_SHOWMAXIMIZED);
    } else {
        ShowWindow(td->w, SW_SHOW);
    }

    SetWindowPos(td->w, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    AngbandTermColors::get_instance().create_cursor_brush();
    (void)term_xtra_win_flush();
}

/*!
 * @brief ターミナルのウィンドウを作る
 * @details 既定の配置を書いてから ini を読み、スタイルを上書きする。フォントと寸法のあと、
 * サブウィンドウを大きい番号から作り、最後にメインを作る。
 * 通常の表示は SW_SHOW、最大化されたメインは SW_SHOWMAXIMIZED にする。
 */
void init_windows()
{
    apply_initial_geometry();
    load_prefs();
    apply_window_styles();
    prepare_window_fonts();
    const auto order = WindowCreationOrder::indices();
    for (const auto index : order) {
        if (index == 0) {
            create_main_window();
        } else {
            create_sub_window(index);
        }
    }
}
