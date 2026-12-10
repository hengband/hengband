/*!
 * @file main-win-window-paint.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief ターミナルのウィンドウを描く
 */

#include "main-win/main-win-window-paint.h"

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
