/*!
 * @file main-win-wndclass.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief メインウィンドウとサブウィンドウのウィンドウクラス
 */

#include "main-win/main-win-wndclass.h"
#include "main-win/main-win-define.h"
#include "main-win/main-win-game-main.h"
#include "main-win/main-win-wndproc.h"
#include <cstdlib>

HICON hIcon;

/*!
 * @brief メインウィンドウとサブウィンドウのウィンドウクラスを登録する
 * @details メインのクラス名は AppName、手続きは main_window_procedure。サブのクラス名は ANGBAND_WINDOW_CLASS、手続きは sub_window_procedure。
 * アイコンは AppName から読み、hIcon に残す。どちらかを登録できなければ終了する。
 */
void register_wndclass()
{
    WNDCLASSW wc{};
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = main_window_procedure;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 4;
    const auto module = AngbandProcess::get_instance().handle();
    wc.hInstance = module;
    constexpr auto app_name = APPLICATION_NAME.data();
    wc.hIcon = hIcon = LoadIconW(module, app_name);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszMenuName = app_name;
    wc.lpszClassName = app_name;

    if (!RegisterClassW(&wc)) {
        std::exit(1);
    }

    wc.lpfnWndProc = sub_window_procedure;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = ANGBAND_WINDOW_CLASS.data();

    if (!RegisterClassW(&wc)) {
        std::exit(2);
    }
}
