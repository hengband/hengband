/*!
 * @file main-win-window-visibility.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief サブウィンドウの表示と、キャプションからの非表示
 */

#include "main-win/main-win-window-visibility.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-window.h"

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
    if (enabled_state == FALSE && keep_subwindows) {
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
