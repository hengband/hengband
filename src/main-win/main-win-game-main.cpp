/*!
 * @file main-win-game-main.cpp
 * @brief ゲームのメインルーチン
 */

#include "main-win/main-win-game-main.h"
#include "bot/bot-control-server.h"
#include "main-win/main-win-audio-startup.h"
#include "main-win/main-win-command-launch.h"
#include "main-win/main-win-display-startup.h"
#include "main-win/main-win-game-session.h"
#include "main-win/main-win-game-start.h"
#include "main-win/main-win-process-setup.h"
#include "main-win/main-win-startup-hooks.h"
#include "main-win/main-win-startup-refusal.h"
#include "main-win/main-win-startup-schedule.h"
#include "main-win/main-win-wndclass.h"
#include <tl/optional.hpp>

namespace {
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
        ProcessSetup(this->instance).prepare_locale();
        return tl::nullopt;
    case StartupPhase::Instance:
        ProcessSetup(this->instance).publish_instance();
        return tl::nullopt;
    case StartupPhase::ProgramName:
        ProcessSetup(this->instance).note_program_name();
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
