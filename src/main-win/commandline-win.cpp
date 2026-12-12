/*!
 * @file commandline-win.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief Windows版のコマンドライン。スポイラー出力もここから行う
 */

#include "main-win/commandline-win.h"
#include "game-option/runtime-arguments.h"
#include "main-win/main-win-init-stuff.h"
#include "main-win/main-win-utils.h"
#include "main/angband-initializer.h"
#include "system/player-type-definition.h"
#include "term/z-util.h"
#include "wizard/spoiler-util.h"
#include "wizard/wizard-spoiler.h"
#include <cstdio>
#include <fmt/format.h>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

#define NOMINMAX
#include <windows.h>

// interface object
CommandLine command_line{};

namespace {

/*!
 * @brief デバッグ用コンソールへ繋いだ標準出力
 * @details コンソールのストリームと、戻すための以前のバッファを持つ。
 * メンバは宣言の逆順で破棄される。先に標準出力を戻し、そのあとコンソールのストリームを捨てる。
 */
class DebugConsoleOutput {
public:
    DebugConsoleOutput() = default;
    DebugConsoleOutput(const DebugConsoleOutput &) = delete;
    DebugConsoleOutput(DebugConsoleOutput &&) = delete;
    DebugConsoleOutput &operator=(const DebugConsoleOutput &) = delete;
    DebugConsoleOutput &operator=(DebugConsoleOutput &&) = delete;
    ~DebugConsoleOutput() = default;

    bool connect();

private:
    struct RestoreBuffer {
        void operator()(std::streambuf *buffer) const;
    };

    std::unique_ptr<std::ofstream> console;
    std::unique_ptr<std::streambuf, RestoreBuffer> previous;
};

void DebugConsoleOutput::RestoreBuffer::operator()(std::streambuf *buffer) const
{
    if (buffer == nullptr) {
        return;
    }

    std::cout.rdbuf(buffer);
}

/*!
 * @brief 標準出力をデバッグ用コンソールへ繋ぐ
 * @return コンソールへ繋いだら true
 * @details 開けたときだけバッファを差し替える。破棄するときに元のバッファへ戻す。
 */
bool DebugConsoleOutput::connect()
{
    if (!this->console) {
        this->console = std::make_unique<std::ofstream>();
    }

    if (!this->console->is_open()) {
        this->console->open("CONOUT$");
    }

    if (!this->console->is_open()) {
        return false;
    }

    if (this->previous) {
        std::cout.rdbuf(this->console->rdbuf());
        return true;
    }

    this->previous.reset(std::cout.rdbuf(this->console->rdbuf()));
    return true;
}

DebugConsoleOutput &debug_console_output()
{
    static DebugConsoleOutput output;
    return output;
}

/*!
 * @brief プラットフォームに依存しない長いコマンドライン引数を解釈する
 * @param option コマンドライン引数
 * @return 実行時オプションとして解釈した場合TRUE
 * @details
 * オプションの綴りと値の解釈をUnix版と共有するため、ワイド文字列をマルチバイトへ変換して
 * parse_runtime_argument()に委譲する。値が不正な場合はその旨を通知して終了する。
 *
 * 本関数はコンソールもquit_aux/plog_auxも用意されていない起動直後に呼ばれるため、
 * 終了する前に自前でコンソールを確保する。これを怠るとquit()のメッセージが出力先を失い、
 * 何も表示されないまま終了してしまう。
 */
bool parse_runtime_option(const std::wstring_view option)
{
    auto converted = to_multibyte(option.data());
    if (converted.c_str() == nullptr) {
        return false;
    }

    const std::string_view narrow_option(converted.c_str());
    if (!narrow_option.starts_with("--")) {
        return false;
    }

    switch (parse_runtime_argument(narrow_option.substr(2))) {
    case RuntimeArgumentResult::HANDLED:
        return true;
    case RuntimeArgumentResult::INVALID:
        attach_console();
        quit(fmt::format("Invalid value in '{}'", narrow_option));
        return true;
    case RuntimeArgumentResult::NOT_HANDLED:
        break;
    }

    return false;
}

/*!
 * @brief 全スポイラー出力を行う
 * @details スポイラー出力処理の成功、失敗に関わらずプロセスを終了する。
 */
void create_debug_spoiler()
{
    init_stuff();
    init_angband(p_ptr, true);

    // デバッグコンソールは std::cout だけを繋ぐ。成功はその経路で出す。
    // 失敗は標準エラーへ出す。fmt::print() はコンソールが無いと例外になるので使わない。
    switch (output_all_spoilers()) {
    case SpoilerOutputResultType::SUCCESSFUL:
        std::cout << "Successfully created a spoiler file." << std::flush;
        break;
    case SpoilerOutputResultType::FILE_OPEN_FAILED:
        std::fputs("Cannot create spoiler file.", stderr);
        break;
    case SpoilerOutputResultType::FILE_CLOSE_FAILED:
        std::fputs("Cannot close spoiler file.", stderr);
        break;
    default:
        break;
    }

    quit("");
}
}

/*!
 * @brief デバッグ用のコンソールを作成する
 * @details
 * attach_console()が繋ぐ標準エラー出力に加えて、標準出力もコンソールへ繋ぐ。
 */
static void create_console()
{
    attach_console();
    // コンソールが無いときに書いた失敗は wcerr に残る。繋いだあとで消す
    std::wcerr.clear();
    if (!debug_console_output().connect()) {
        return;
    }

    // 付け替え前の失敗で failbit が立っていても、バナーは出す
    std::cout.clear();
    std::cout << "Hengband debug console" << std::endl;
}

void CommandLine::handle()
{
    int argc;
    auto *argv = ::CommandLineToArgvW(::GetCommandLineW(), &argc);
    if (argv == nullptr) {
        // GUI アプリはコンソールを持たないことがあり、fmt::print() は書き込みに失敗すると例外を投げるので、例外を出さない標準出力へ書く
        std::cout << "CommandLineToArgvW failed.";
        quit("");
        return;
    }

    // 0番目の引数は実行ファイル名なので、1番目以降を解釈する.
    for (auto i = 1; i < argc; i++) {
        const std::wstring_view option(argv[i]);
        // 引数ダンプは診断用。--bot-json-output=- は標準出力をJSONLの排他的な出力先として使うため、標準エラーへ出す
        std::wcerr << L"argv[" << i << L"] : " << option << L'\n';
        if (option == L"-o") {
            arg_force_original = true;
            continue;
        }

        if (option == L"-r") {
            arg_force_roguelike = true;
            continue;
        }

        if (option == L"--debug-console") {
            create_console();
            continue;
        }

        if (option == L"--output-spoilers") {
            create_debug_spoiler();
            continue;
        }

        if (parse_runtime_option(option) || option.starts_with(L'-')) {
            continue;
        }

        // "-"で始まらない最初のオプションをセーブファイル名とみなす
        if (this->savefile_option.empty()) {
            this->savefile_option = to_multibyte(option.data()).c_str();
        }
    }

    ::LocalFree(argv);
}

const std::string &CommandLine::get_savefile_option(void)
{
    return this->savefile_option;
}
