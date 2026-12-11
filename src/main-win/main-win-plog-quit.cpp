/*!
 * @file main-win-plog-quit.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief ウィンドウ初期化後の警告表示と終了処理
 */

#include "main-win/main-win-plog-quit.h"
#include "bot/bot-control-server.h"
#include "main-win/graphics-win.h"
#include "main-win/main-win-bg.h"
#include "main-win/main-win-define.h"
#include "main-win/main-win-game-main.h"
#include "main-win/main-win-initialization.h"
#include "main-win/main-win-plog-quit-plan.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-window.h"
#include "main-win/main-win-term.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-wndclass.h"
#include <cstdlib>
#define NOMINMAX
#include <windows.h>

/*!
 * @brief ダイアログの種類から、MessageBoxW のフラグを決める
 * @param style 警告またはエラー
 * @return エラーは注意と停止。それ以外は注意と OK
 */
static UINT message_box_flags(const StatusDialogStyle style)
{
    if (style == StatusDialogStyle::Error) {
        return MB_ICONEXCLAMATION | MB_OK | MB_ICONSTOP;
    }

    return MB_ICONEXCLAMATION | MB_OK;
}

/*!
 * @brief 警告をメインウィンドウのオーナーで表示する
 * @param str 表示する文字列。空なら表示しない
 * @details MessageBoxW のオーナーは data[0].w。題は「警告！」。
 */
void hook_plog(std::string_view str)
{
    const auto dialog = StatusDialogPlan(str).warning();
    if (!dialog.show) {
        return;
    }

    MessageBoxW(data[0].w, to_wchar(dialog.message).wc_str(), dialog.title.data(), message_box_flags(dialog.style));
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
    const auto dialog = StatusDialogPlan(str).error();
    if (dialog.show) {
        MessageBoxW(data[0].w, to_wchar(dialog.message).wc_str(), dialog.title.data(), message_box_flags(dialog.style));
    }

    shutdown_bot_control_server();
    save_prefs();
    const auto order = TerminalShutdownOrder::indices();
    const auto actions = TerminalShutdownOrder::actions();
    for (const auto index : order) {
        const auto window_open = data[index].w != nullptr;
        for (const auto action : actions) {
            switch (action) {
            case TerminalCloseAction::RestoreFont:
                term_force_font(&data[index]);
                break;
            case TerminalCloseAction::ClearFontRequest:
                data[index].font_want = "";
                break;
            case TerminalCloseAction::DestroyWindow:
                if (window_open) {
                    DestroyWindow(data[index].w);
                }
                break;
            case TerminalCloseAction::ClearHandle:
                data[index].w = 0;
                break;
            }
        }
    }

    AngbandTermColors::get_instance().finalize();
    AngbandWallpaper::get_instance().finalize();
    Graphics::get_instance().finalize();
    AngbandSound::get_instance().finalize();

    UnregisterClassW(APPLICATION_NAME.data(), AngbandProcess::get_instance().handle());
    if (hIcon != nullptr) {
        DestroyIcon(hIcon);
    }

    std::exit(0);
}
