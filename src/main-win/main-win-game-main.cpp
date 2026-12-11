/*!
 * @file main-win-game-main.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief ゲームの起動手続きを役割ごとの型で実行する
 * @details 判断は startup-plan と startup-schedule に置く。画面を用意する順も startup-schedule に置く。
 */

#include "main-win/main-win-game-main.h"
#include "bot/bot-control-server.h"
#include "core/game-play.h"
#include "game-option/runtime-arguments.h"
#include "game-option/special-options.h"
#include "io/files-util.h"
#include "main-win/commandline-win.h"
#include "main-win/graphics-mode.h"
#include "main-win/main-win-bg.h"
#include "main-win/main-win-define.h"
#include "main-win/main-win-game-start.h"
#include "main-win/main-win-headless.h"
#include "main-win/main-win-init-stuff.h"
#include "main-win/main-win-init-windows.h"
#include "main-win/main-win-music.h"
#include "main-win/main-win-plog-quit-plan.h"
#include "main-win/main-win-plog-quit.h"
#include "main-win/main-win-sound.h"
#include "main-win/main-win-startup-plan.h"
#include "main-win/main-win-startup-schedule.h"
#include "main-win/main-win-term-hook.h"
#include "main-win/main-win-utils.h"
#include "main-win/main-win-wndclass.h"
#include "system/angband-version.h"
#include "system/player-type-definition.h"
#include "term/z-term.h"
#include "term/z-util.h"
#include <clocale>
#include <cstdlib>
#include <tl/optional.hpp>

AngbandProcess AngbandProcess::instance;

/*!
 * @brief プロセスで唯一のインスタンスハンドルを返す
 * @return WinMain が受け取ったハンドルを持つインスタンス
 */
AngbandProcess &AngbandProcess::get_instance()
{
    return instance;
}

/*!
 * @brief アプリケーションのインスタンスハンドルを返す
 * @return まだ公開していなければ nullptr
 */
HINSTANCE AngbandProcess::handle() const
{
    return this->module;
}

/*!
 * @brief WinMain が受け取ったインスタンスハンドルを覚える
 * @param startup_instance 起動時のインスタンス
 * @details モジュールを取り直さない。ウィンドウとリソースの読み込みが、この値を使う。
 */
void AngbandProcess::publish(const HINSTANCE startup_instance)
{
    this->module = startup_instance;
}

namespace {
/*!
 * @brief プロセスとしての起動準備。ロケールと診断用の名前
 */
class ProcessSetup {
public:
    static void prepare_locale();
    static void note_program_name();
};

/*!
 * @brief C ランタイムのロケールを起動用の名前にする
 */
void ProcessSetup::prepare_locale()
{
#ifdef JP
    // C ランタイムのナローの文字列 (ctype・mbstowcs など) も内部の文字コードの UTF-8 にする (言語と地域は旧版と同じく日本)
    const auto startup_locale = StartupLocale(true);
#else
    const auto startup_locale = StartupLocale(false);
#endif
    const auto preferred_failed = setlocale(LC_ALL, startup_locale.preferred().data()) == nullptr;
    if (startup_locale.fallback_needed(preferred_failed)) {
        setlocale(LC_ALL, startup_locale.fallback().data());
    }
}

/*!
 * @brief 診断メッセージに出すプログラム名を決める
 */
void ProcessSetup::note_program_name()
{
    // コマンドライン引数の解釈中に出力し得る診断メッセージに名前を付けるため、
    // plog()/quit()を呼び得る処理より先に設定する
    program_name = VARIANT_NAME;
}

/*!
 * @brief UTF-8 でない日本語版と、すでに起動しているプロセスを止める
 */
class StartupRefusal {
public:
    static tl::optional<int> refuse_unsupported_code_page();
    static tl::optional<int> refuse_second_instance();
};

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

/*!
 * @brief 多重起動の確認より後にコマンドラインを解釈する
 */
class CommandLaunch {
public:
    static tl::optional<int> start();
};

/*!
 * @brief コマンドラインを解釈し、ヘッドレスならゲームを始める
 * @return ヘッドレス起動の終了コード。ウィンドウを作るときは空
 */
tl::optional<int> CommandLaunch::start()
{
    // handle()は--output-spoilersの処理でinit_angband()まで走らせ得るため、多重起動チェックの後に呼ぶ
    command_line.handle();
    if (arg_headless) {
        return run_headless_game();
    }

    return tl::nullopt;
}

/*!
 * @brief ウィンドウが無い間と、ウィンドウができた後の plog と quit
 */
class StartupHooks {
public:
    static void install_before_windows();
    static void install_after_windows();
};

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

        UnregisterClassW(APPLICATION_NAME.data(), AngbandProcess::get_instance().handle());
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

/*!
 * @brief 画面の起動。順は DisplayStartupOrder が持つ
 */
class DisplayStartup {
public:
    static void initialize();
};

/*!
 * @brief 資料を読み、色とウィンドウとタイルと壁紙を用意する
 * @details 順は DisplayStartupOrder が持つ。
 */
void DisplayStartup::initialize()
{
    for (const auto step : DisplayStartupOrder::steps()) {
        switch (step) {
        case DisplayStartupStep::Library:
            init_stuff();
            break;
        case DisplayStartupStep::Colors:
            refresh_color_table();
            break;
        case DisplayStartupStep::Windows:
            init_windows();
            break;
        case DisplayStartupStep::Graphics:
            change_graphics_mode(static_cast<GraphicsMode>(arg_graphics));
            break;
        case DisplayStartupStep::Background: {
            auto &wallpaper = AngbandWallpaper::get_instance();
            wallpaper.change_mode(wallpaper.get_mode(), true);
            break;
        }
        }
    }
}

/*!
 * @brief 起動時の効果音と音楽。コマンドラインの指定を反映する
 */
class AudioStartup {
public:
    static void apply();
};

/*!
 * @brief 効果音と音楽の設定を反映する
 * @details 音楽は指定があるときだけ初期化する。
 */
void AudioStartup::apply()
{
    AngbandSound::get_instance().change_mode(arg_sound);
    use_music = arg_music;
    if (use_music) {
        AngbandMusic::get_instance().init();
    }
}

/*!
 * @brief ユーザーが開始を選んだ後のゲーム
 */
class GameSession {
public:
    static void wait();
    static void play();
    static void finish();
};

/*!
 * @brief ユーザーがゲーム開始を選ぶまでメッセージを処理する
 */
void GameSession::wait()
{
    // ユーザーがゲーム開始を選択するまで待つループ
    const auto &session = AngbandSession::get_instance();
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
        if (StartupWait(session.game_in_progress(), session.movie_in_progress()).finished()) {
            break;
        }
    }
}

/*!
 * @brief ムービー、新規、選択したセーブファイルのどれかを始める
 */
void GameSession::play()
{
    term_flush();
    const auto start = GameStartSelection(AngbandSession::get_instance().movie_in_progress(), savefile.empty()).call();
    play_game(p_ptr, start.new_game, start.browsing_movie);
}

/*!
 * @brief 空のメッセージで終了する
 */
void GameSession::finish()
{
    quit("");
}

/*!
 * @brief Windows でゲームを起動する順を実行する
 * @details 順は StartupSchedule が持つ。各段階は役割ごとの型が行う。
 */
class GameMain {
public:
    explicit GameMain(const HINSTANCE startup_instance);

    int run() const;

private:
    tl::optional<int> perform(const StartupPhase phase) const;

    HINSTANCE instance;
};

/*!
 * @brief 起動時のインスタンスハンドルを覚える
 * @param startup_instance WinMain が受け取ったインスタンス
 */
GameMain::GameMain(const HINSTANCE startup_instance)
    : instance(startup_instance)
{
}

/*!
 * @brief 起動の一段階を実行する
 * @param phase 実行する段階
 * @return 起動を止めたときの終了コード。続けるときは空
 * @details コードページ、多重起動、ヘッドレス起動だけが終了コードを返す。
 */
tl::optional<int> GameMain::perform(const StartupPhase phase) const
{
    switch (phase) {
    case StartupPhase::Locale:
        ProcessSetup::prepare_locale();
        return tl::nullopt;
    case StartupPhase::Instance:
        AngbandProcess::get_instance().publish(this->instance);
        return tl::nullopt;
    case StartupPhase::ProgramName:
        ProcessSetup::note_program_name();
        return tl::nullopt;
    case StartupPhase::CodePage:
        return StartupRefusal::refuse_unsupported_code_page();
    case StartupPhase::AlreadyRunning:
        return StartupRefusal::refuse_second_instance();
    case StartupPhase::CommandLine:
        return CommandLaunch::start();
    case StartupPhase::WindowClass:
        register_wndclass();
        return tl::nullopt;
    case StartupPhase::PreWindowHooks:
        StartupHooks::install_before_windows();
        return tl::nullopt;
    case StartupPhase::Display:
        DisplayStartup::initialize();
        return tl::nullopt;
    case StartupPhase::GameHooks:
        StartupHooks::install_after_windows();
        return tl::nullopt;
    case StartupPhase::GameStartPrompt:
        prepare_game_start(true);
        return tl::nullopt;
    case StartupPhase::Audio:
        AudioStartup::apply();
        return tl::nullopt;
    case StartupPhase::BotServer:
        // 端末が揃った後、最初のキー入力待ちより前に待ち受けを始める。
        // 次のループは自前のメッセージループでキー入力待ちではないため、
        // クライアントへの応答が始まるのはゲームが開始した後になる
        init_bot_control_server();
        return tl::nullopt;
    case StartupPhase::WaitForStart:
        GameSession::wait();
        return tl::nullopt;
    case StartupPhase::Play:
        GameSession::play();
        return tl::nullopt;
    case StartupPhase::Quit:
        GameSession::finish();
        return tl::nullopt;
    }

    return tl::nullopt;
}

/*!
 * @brief 起動手続きを順に実行する
 * @return 起動を止めたときの終了コード。手続きを終えたあとは 0 を返す
 * @details 起動順は StartupSchedule が持つ。スポイラーの出力や、ヘッドレス起動の拒否など、終了コードを返す段階がある。
 */
int GameMain::run() const
{
    for (const auto phase : StartupSchedule::phases()) {
        // optional の真偽は値の有無。終了コード 0 でも起動は終わる
        if (const auto exit_code = this->perform(phase); exit_code) {
            return *exit_code;
        }
    }

    return 0;
}
}

/*!
 * @brief ゲームのメインルーチン
 */
int WINAPI game_main(_In_ HINSTANCE hInst)
{
    return GameMain(hInst).run();
}
