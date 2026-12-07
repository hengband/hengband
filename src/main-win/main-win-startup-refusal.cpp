/*!
 * @file main-win-startup-refusal.cpp
 * @brief コードページと多重起動で起動を止める
 */

#include "main-win/main-win-startup-refusal.h"
#include "main-win/main-win-headless.h"
#include "main-win/main-win-startup-plan.h"
#include "main-win/main-win-utils.h"
#include "term/z-util.h"
#define NOMINMAX
#include <windows.h>

/*!
 * @brief UTF-8 でない日本語版を止める
 * @return ダイアログを出したときの終了コード。続けられるときは空。ヘッドレスでは quit する
 */
tl::optional<int> StartupRefusal::refuse_unsupported_code_page()
{
#ifdef JP
    // ANSI のコードページを UTF-8 にするマニフェストは Windows 10 1903 より前では効かず、
    // ファイル名や A 版の API の文字列を取り違えるので、起動しない
    if (GetACP() != CP_UTF8) {
        const auto failure = CodePageFailure(is_headless_launch_requested()).response();
        if (failure.kind == StartupFailureKind::HeadlessQuit) {
            attach_console();
            quit(failure.headless_message);
        }

        MessageBoxW(NULL, failure.dialog_message.data(), failure.dialog_title.data(), MB_ICONEXCLAMATION | MB_OK | MB_ICONSTOP);
        return failure.dialog_exit_code;
    }
#endif
    return tl::nullopt;
}

/*!
 * @brief すでに起動しているプロセスがあれば止める
 * @return ダイアログを出したときの終了コード。続けられるときは空。ヘッドレスでは quit する
 */
tl::optional<int> StartupRefusal::refuse_second_instance()
{
    if (is_already_running()) {
        const auto failure = AlreadyRunningFailure(is_headless_launch_requested()).response();
        if (failure.kind == StartupFailureKind::HeadlessQuit) {
            // モーダルダイアログは非対話環境で応答不能のままハングするため、
            // ヘッドレス起動時は標準エラー出力への通知と非ゼロ終了で応答する
            attach_console();
            quit(failure.headless_message);
        }

        MessageBoxW(NULL, failure.dialog_message.data(), failure.dialog_title.data(), MB_ICONEXCLAMATION | MB_OK | MB_ICONSTOP);
        return failure.dialog_exit_code;
    }

    return tl::nullopt;
}
