/*!
 * @file main-win-window-resize.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief ウィンドウのリサイズをターミナルの寸法へ反映する
 */

#include "main-win/main-win-window-resize.h"
#include "core/stuff-handler.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-wndproc-decision.h"
#include "system/deferred-update-requests.h"
#include "system/player-type-definition.h"
#include "world/world.h"

namespace {

bool is_main_term(term_data *td)
{
    return td == &data[0];
}

/*!
 * @brief ターミナルのサイズをウィンドウのクライアント領域に合わせる
 * @param td 合わせるターミナル
 * @param recalc_window_size 真のときは、行列数からウィンドウサイズを計算し直す
 */
void fit_term_size(term_data *td, const bool recalc_window_size)
{
    RECT rc;
    ::GetClientRect(td->w, &rc);
    const int width = rc.right - rc.left;
    const int height = rc.bottom - rc.top;
    const TermClientGrid grid{ width, height, static_cast<int>(td->size_ow1), static_cast<int>(td->size_ow2), static_cast<int>(td->size_oh1), static_cast<int>(td->size_oh2), td->tile_wid, td->tile_hgt };

    const TERM_LEN cols = grid.columns();
    const TERM_LEN rows = grid.rows();
    if ((td->cols != cols) || (td->rows != rows)) {
        td->cols = cols;
        td->rows = rows;
        if (is_main_term(td) && !IsZoomed(td->w) && !IsIconic(td->w)) {
            normsize.x = td->cols;
            normsize.y = td->rows;
        }

        rebuild_term(td, recalc_window_size);

        if (!is_main_term(td) && AngbandWorld::get_instance().character_dungeon) {
            DeferredUpdateRequests::get_instance().fill_up_sub_flags();
            handle_stuff(p_ptr);
        }
    }
}

/*!
 * @brief 追跡できる最小のウィンドウ寸法を書く
 * @param td 最小寸法を決めるターミナル
 * @param lparam MINMAXINFO
 * @return メッセージを処理した
 */
bool apply_minimum_client(term_data *td, const LPARAM lparam)
{
    const TermMinimumClient minimum{ is_main_term(td), td->tile_wid, td->tile_hgt, static_cast<int>(td->size_ow1), static_cast<int>(td->size_ow2), static_cast<int>(td->size_oh1), static_cast<int>(td->size_oh2) };
    RECT rc{ 0, 0, minimum.width(), minimum.height() };
    AdjustWindowRectEx(&rc, td->dwStyle, TRUE, td->dwExStyle);

    MINMAXINFO *lpmmi = (MINMAXINFO *)lparam;
    lpmmi->ptMinTrackSize.x = rc.right - rc.left;
    lpmmi->ptMinTrackSize.y = rc.bottom - rc.top;
    return true;
}

/*!
 * @brief 見えているサブウィンドウを隠す
 * @return メッセージを処理した
 */
bool hide_subwindows()
{
    for (int i = 1; i < MAX_TERM_DATA; i++) {
        if (data[i].visible) {
            ShowWindow(data[i].w, SW_HIDE);
        }
    }
    return true;
}

/*!
 * @brief メインの寸法を合わせ、見えているサブウィンドウを表示する
 * @param td 寸法を合わせるメインのターミナル
 * @return メッセージを処理した
 */
bool refit_and_show_subwindows(term_data *td)
{
    fit_term_size(td, false);

    // ShowWindow が寸法のメッセージを再入するので、その間は再計算しない
    td->size_hack = true;
    for (int i = 1; i < MAX_TERM_DATA; i++) {
        if (data[i].visible) {
            ShowWindow(data[i].w, SW_SHOWNA);
        }
    }
    td->size_hack = false;
    return true;
}

}

/*!
 * @brief リサイズのメッセージを反映する
 * @param td メッセージを受け取ったターミナル。未接続のときは nullptr
 * @param message ウィンドウメッセージ
 * @param wparam サイズの種類
 * @param lparam 位置情報、または MINMAXINFO
 * @return メッセージを処理したときは真
 */
bool WindowResizeAction::apply(term_data *td, const UINT message, const WPARAM wparam, const LPARAM lparam)
{
    unsigned position_flags = 0;
    if (td && td->w && !td->size_hack && message == WM_WINDOWPOSCHANGED) {
        position_flags = reinterpret_cast<WINDOWPOS *>(lparam)->flags;
    }

    WindowResize resize;
    resize.has_terminal = td != nullptr;
    resize.has_window = td && td->w;
    resize.size_hack = td && td->size_hack;
    resize.message = static_cast<int>(message);
    resize.size_kind = static_cast<int>(wparam);
    resize.position_flags = position_flags;
    switch (resize.step()) {
    case WindowResizeStep::ApplyMinimum:
        return apply_minimum_client(td, lparam);
    case WindowResizeStep::RefitAndResizeWindow:
        fit_term_size(td, true);
        return true;
    case WindowResizeStep::Refit:
        fit_term_size(td, false);
        return true;
    case WindowResizeStep::HideSubwindows:
        return hide_subwindows();
    case WindowResizeStep::RefitAndShowSubwindows:
        return refit_and_show_subwindows(td);
    case WindowResizeStep::Ignore:
        return false;
    }
    return false;
}
