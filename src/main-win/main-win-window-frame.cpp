/*!
 * @file main-win-window-frame.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief ウィンドウの寸法、描画、BGM、サブウィンドウの表示
 */

#include "main-win/main-win-window-frame.h"
#include "core/stuff-handler.h"
#include "game-option/runtime-arguments.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-wndproc-decision.h"
#include "system/deferred-update-requests.h"
#include "system/player-type-definition.h"
#include "world/world.h"

AngbandWindowFrame AngbandWindowFrame::instance;

/*!
 * @brief プロセスで唯一のウィンドウ枠の状態を返す
 * @return 通常サイズと最大化
 */
AngbandWindowFrame &AngbandWindowFrame::get_instance()
{
    return instance;
}

/*!
 * @brief 最大化する前の列数と行数を返す
 * @return まだ覚えていなければ 0
 */
const POINT &AngbandWindowFrame::normal_size() const
{
    return this->normal_grid;
}

/*!
 * @brief 最大化する前の列数と行数を覚える
 * @param columns 列数
 * @param rows 行数
 */
void AngbandWindowFrame::remember_normal_size(const LONG columns, const LONG rows)
{
    this->normal_grid.x = columns;
    this->normal_grid.y = rows;
}

/*!
 * @brief 前回、メインウィンドウが最大化されていたかを返す
 * @return 最大化されていたなら true
 */
bool AngbandWindowFrame::was_maximized() const
{
    return this->maximized;
}

/*!
 * @brief 前回の最大化を覚える
 * @param zoomed 最大化されていたなら true
 */
void AngbandWindowFrame::remember_maximized(const bool zoomed)
{
    this->maximized = zoomed;
}

SubwindowVisibility SubwindowVisibility::instance;

/*!
 * @brief プロセスで唯一のサブウィンドウ表示を返す
 * @return 残すかと、表示の操作
 */
SubwindowVisibility &SubwindowVisibility::get_instance()
{
    return instance;
}

/*!
 * @brief フォーカスが無くてもサブウィンドウを表示するかを返す
 * @return 表示するなら true
 */
bool SubwindowVisibility::keeps_subwindows() const
{
    return this->keep_subwindows;
}

/*!
 * @brief フォーカスが無くてもサブウィンドウを表示するかを覚える
 * @param keep 表示するなら true
 */
void SubwindowVisibility::remember_subwindows(const bool keep)
{
    this->keep_subwindows = keep;
}

/*!
 * @brief サブウィンドウを残すかを反転する
 */
void SubwindowVisibility::toggle_subwindows()
{
    this->keep_subwindows = !this->keep_subwindows;
}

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
            AngbandWindowFrame::get_instance().remember_normal_size(td->cols, td->rows);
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

/*!
 * @brief 更新領域を描く
 * @param hwnd 描くウィンドウ
 * @param td 描くターミナル。未接続のときは黒で塗らない
 * @param validate_after 真のときは、描いたあと更新領域を処理済みにする
 * @details ターミナルを描けないときは、更新領域を黒で塗る。
 */
void WindowPaint::paint(const HWND hwnd, term_data *td, const bool validate_after)
{
    PAINTSTRUCT ps;
    const auto hdc = BeginPaint(hwnd, &ps);
    if (td) {
        if (!td->render(ps.rcPaint)) {
            SetBkColor(hdc, RGB(0, 0, 0));
            ExtTextOut(hdc, 0, 0, ETO_OPAQUE, &ps.rcPaint, NULL, 0, NULL);
        }
    }
    EndPaint(hwnd, &ps);
    if (validate_after) {
        ValidateRect(hwnd, NULL);
    }
}

/*!
 * @brief アクティブの変化を、BGM の停止と再開へ反映する
 * @param hwnd 変化したウィンドウ
 * @param message ウィンドウメッセージ
 * @param wparam アクティブになったかどうか
 */
void WindowMusicFocus::apply(const HWND hwnd, const UINT message, const WPARAM wparam)
{
    auto iconic = false;
    if (message == WM_WINDOWPOSCHANGING) {
        iconic = IsIconic(hwnd) != FALSE;
    }

    const MusicFocusChange change{ AngbandMusic::get_instance().pauses_when_inactive(), static_cast<int>(message), wparam != 0, iconic };
    switch (change.effect()) {
    case MusicFocus::Resume:
        AngbandMusic::get_instance().resume();
        return;
    case MusicFocus::Pause:
        AngbandMusic::get_instance().pause();
        return;
    case MusicFocus::Keep:
        return;
    }
}

/*!
 * @brief 位置を固定していないサブウィンドウを、メインに合わせて前面へ出す
 * @param owner 基準にするメインウィンドウ
 */
void SubwindowVisibility::activate(const HWND owner)
{
    for (int i = 1; i < MAX_TERM_DATA; i++) {
        if (!data[i].posfix) {
            term_window_pos(&data[i], owner);
        }
    }
    SetFocus(owner);
}

/*!
 * @brief 見えているサブウィンドウを、アプリのアクティブに合わせて出すか隠す
 * @param active アプリがアクティブ
 */
void SubwindowVisibility::show_or_hide(const bool active)
{
    for (int i = 1; i < MAX_TERM_DATA; i++) {
        if (data[i].visible) {
            if (active) {
                ShowWindow(data[i].w, SW_SHOWNA);
            } else {
                ShowWindow(data[i].w, SW_HIDE);
            }
        }
    }
}

/*!
 * @brief ウィンドウが無効になったとき、見えているサブウィンドウを戻す
 * @param enabled_state 有効なら真。WM_ENABLE の wParam
 * @details サブウィンドウを残す設定のときだけ戻す。
 */
void SubwindowVisibility::restore_when_disabled(const WPARAM enabled_state)
{
    if (enabled_state == FALSE && SubwindowVisibility::get_instance().keeps_subwindows()) {
        for (int i = 1; i < MAX_TERM_DATA; i++) {
            if (data[i].visible) {
                ShowWindow(data[i].w, SW_SHOWNA);
            }
        }
    }
}

/*!
 * @brief キャプションの閉じるボタンとシステムメニューで、サブウィンドウを隠す
 * @param td 隠すサブウィンドウ
 * @param hit 非クライアント領域の当たり
 * @return 閉じる操作として処理したときは真
 */
bool SubwindowVisibility::hide_from_caption(term_data *td, const WPARAM hit)
{
    auto caption_hit = hit;
    if (caption_hit == HTCLOSE) {
        caption_hit = HTSYSMENU;
    }
    if (caption_hit != HTSYSMENU) {
        return false;
    }

    if (td->visible) {
        td->visible = false;
        ShowWindow(td->w, SW_HIDE);
    }
    return true;
}
