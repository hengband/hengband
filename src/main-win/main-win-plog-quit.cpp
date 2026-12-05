/*!
 * @file main-win-plog-quit.cpp
 * @brief ウィンドウ初期化後の警告表示と終了処理
 */

#include "main-win/main-win-plog-quit.h"
#include "bot/bot-control-server.h"
#include "locale/language-switcher.h"
#include "main-win/graphics-win.h"
#include "main-win/main-win-bg.h"
#include "main-win/main-win-initialization.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-wndclass.h"
#include <cstdlib>
#define NOMINMAX
#include <windows.h>

/*!
 * @brief 警告をメインウィンドウのオーナーで表示する
 * @param str 表示する文字列。空なら表示しない
 * @details MessageBoxW のオーナーは data[0].w。題は「警告！」。
 */
void hook_plog(std::string_view str)
{
    if (!str.empty()) {
        MessageBoxW(data[0].w, to_wchar(str).wc_str(), _(L"警告！", L"Warning"), MB_ICONEXCLAMATION | MB_OK);
    }
}

/*!
 * @brief エラーを表示してから後始末し、プロセスを終える
 * @param str 表示する文字列。空ならダイアログは出さない
 * @details オーナーは data[0].w。題は「エラー！」。
 * 制御サーバを止め、設定を保存する。ターミナルは大きい番号から、
 * フォントを戻し、font_want を空にし、ウィンドウがあれば破棄してハンドルを 0 にする。
 * 黄色いブラシ、壁紙、グラフィックス、音を片付け、メインのウィンドウクラスとアイコンを解放する。
 */
void hook_quit(std::string_view str)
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
