/*!
 * @file main-win-startup-hooks.cpp
 * @brief ウィンドウの前後で警告と終了処理を切り替える
 */

#include "main-win/main-win-startup-hooks.h"
#include "main-win/main-win-plog-quit-plan.h"
#include "main-win/main-win-plog-quit.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-wndclass.h"
#include "term/z-util.h"
#include <cstdlib>
#define NOMINMAX
#include <windows.h>

/*!
 * @brief ウィンドウが無い間の警告とエラーを、オーナー無しのダイアログにする
 */
void StartupHooks::install_before_windows()
{
    // before term_data initialize
    plog_aux = [](std::string_view str) {
        const auto dialog = StatusDialogPlan(str).warning();
        if (dialog.show) {
            MessageBoxW(NULL, to_wchar(dialog.message).wc_str(), dialog.title.data(), MB_ICONEXCLAMATION | MB_OK);
        }
    };
    quit_aux = [](std::string_view str) {
        const auto dialog = StatusDialogPlan(str).error();
        if (dialog.show) {
            MessageBoxW(NULL, to_wchar(dialog.message).wc_str(), dialog.title.data(), MB_ICONEXCLAMATION | MB_OK | MB_ICONSTOP);
        }

        UnregisterClassW(APPLICATION_NAME.data(), hInstance);
        if (hIcon != nullptr) {
            DestroyIcon(hIcon);
        }

        exit(0);
    };
    core_aux = quit_aux;
}

/*!
 * @brief ウィンドウができた後の警告と終了処理へ切り替える
 */
void StartupHooks::install_after_windows()
{
    // after term_data initialize
    plog_aux = hook_plog;
    quit_aux = hook_quit;
    core_aux = hook_quit;
}
