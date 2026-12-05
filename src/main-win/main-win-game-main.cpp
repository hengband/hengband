/*!
 * @file main-win-game-main.cpp
 * @brief ゲームのメインルーチン
 */

#include "main-win/main-win-game-main.h"
#include "bot/bot-control-server.h"
#include "core/game-play.h"
#include "game-option/runtime-arguments.h"
#include "game-option/special-options.h"
#include "io/files-util.h"
#include "locale/language-switcher.h"
#include "main-win/commandline-win.h"
#include "main-win/graphics-mode.h"
#include "main-win/main-win-bg.h"
#include "main-win/main-win-game-start.h"
#include "main-win/main-win-headless.h"
#include "main-win/main-win-init-stuff.h"
#include "main-win/main-win-init-windows.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-plog-quit.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-state.h"
#include "main-win/main-win-term-hook.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-wndclass.h"
#include "system/angband-version.h"
#include "system/player-type-definition.h"
#include "term/z-term.h"
#include "term/z-util.h"
#include <cstdlib>
#include <locale>
#include <string_view>

/*!
 * @brief ゲームのメインルーチン
 */
int WINAPI game_main(_In_ HINSTANCE hInst)
{
#ifdef JP
    // C ランタイムのナローの文字列 (ctype・mbstowcs など) も内部の文字コードの UTF-8 にする (言語と地域は旧版と同じく日本)
    if (setlocale(LC_ALL, "ja_JP.UTF-8") == nullptr) {
        setlocale(LC_ALL, ".UTF-8");
    }
#else
    setlocale(LC_ALL, "ja_JP");
#endif
    hInstance = hInst;
    // コマンドライン引数の解釈中に出力し得る診断メッセージに名前を付けるため、
    // plog()/quit()を呼び得る処理より先に設定する
    program_name = VARIANT_NAME;
#ifdef JP
    // ANSI のコードページを UTF-8 にするマニフェストは Windows 10 1903 より前では効かず、
    // ファイル名や A 版の API の文字列を取り違えるので、起動しない
    if (GetACP() != CP_UTF8) {
        if (is_headless_launch_requested()) {
            attach_console();
            quit("This version of Hengband requires Windows 10 version 1903 or later.");
        }

        constexpr auto mes = L"このバージョンの変愚蛮怒は Windows 10 バージョン 1903 以降で動きます。";
        MessageBoxW(NULL, mes, L"エラー！", MB_ICONEXCLAMATION | MB_OK | MB_ICONSTOP);
        return 1;
    }
#endif
    if (is_already_running()) {
        if (is_headless_launch_requested()) {
            // モーダルダイアログは非対話環境で応答不能のままハングするため、
            // ヘッドレス起動時は標準エラー出力への通知と非ゼロ終了で応答する
            attach_console();
            quit("Hengband is already running.");
        }

        constexpr auto mes = _(L"変愚蛮怒はすでに起動しています。", L"Hengband is already running.");
        constexpr auto caption = _(L"エラー！", L"Error");
        MessageBoxW(NULL, mes, caption, MB_ICONEXCLAMATION | MB_OK | MB_ICONSTOP);
        return 0;
    }

    // handle()は--output-spoilersの処理でinit_angband()まで走らせ得るため、多重起動チェックの後に呼ぶ
    command_line.handle();
    if (arg_headless) {
        return run_headless_game();
    }

    register_wndclass();

    // before term_data initialize
    plog_aux = [](std::string_view str) {
        if (!str.empty()) {
            MessageBoxW(NULL, to_wchar(str).wc_str(), _(L"警告！", L"Warning"), MB_ICONEXCLAMATION | MB_OK);
        }
    };
    quit_aux = [](std::string_view str) {
        if (!str.empty()) {
            MessageBoxW(NULL, to_wchar(str).wc_str(), _(L"エラー！", L"Error"), MB_ICONEXCLAMATION | MB_OK | MB_ICONSTOP);
        }

        UnregisterClassW(AppName, hInstance);
        if (hIcon) {
            DestroyIcon(hIcon);
        }

        exit(0);
    };
    core_aux = quit_aux;

    init_stuff();
    refresh_color_table();
    init_windows();
    change_graphics_mode(static_cast<GraphicsMode>(arg_graphics));
    change_bg_mode(current_bg_mode, true);

    // after term_data initialize
    plog_aux = hook_plog;
    quit_aux = hook_quit;
    core_aux = hook_quit;

    prepare_game_start(true);

    change_sound_mode(arg_sound);
    use_music = arg_music;
    if (use_music) {
        init_music();
    }

    // 端末が揃った後、最初のキー入力待ちより前に待ち受けを始める。
    // 次のループは自前のメッセージループでキー入力待ちではないため、
    // クライアントへの応答が始まるのはゲームが開始した後になる
    init_bot_control_server();

    // ユーザーがゲーム開始を選択するまで待つループ
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
        if (game_in_progress || movie_in_progress) {
            break;
        }
    }

    term_flush();
    if (movie_in_progress) {
        // selected movie
        play_game(p_ptr, false, true);
    } else if (savefile.empty()) {
        // new game
        play_game(p_ptr, true, false);
    } else {
        // selected savefile
        play_game(p_ptr, false, false);
    }

    quit("");
#ifdef WIN_DEBUG
    return 0;
#endif
}
