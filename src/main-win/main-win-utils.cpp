/*!
 * @file main-win-utils.cpp
 * @brief Windows版固有実装(ユーティリティー)
 */

#include "main-win/main-win-utils.h"
#include "cmd-io/cmd-process-screen.h"
#include "locale/language-switcher.h"
#include "main-win/main-win-define.h"
#include "system/angband-version.h"
#include "term/z-util.h"
#include <cstdio>
#include <fmt/format.h>
#include <string>

/*!
 * @brief (Windows固有)変愚蛮怒が起動済かどうかのチェック
 * @details
 * 特定の名前のミューテックスオブジェクトの所有権取得を試みる。
 * 取得できない場合は他に変愚蛮怒のプロセスが起動しているとみなす。
 * 取得したミューテックスのハンドルは明示的な解放は行わず、プロセス終了時にOSが解放する。
 * @return 起動済の変愚蛮怒プロセス有無
 */
bool is_already_running(void)
{
    [[maybe_unused]] HANDLE hMutex = CreateMutexW(NULL, TRUE, to_wchar(VARIANT_NAME).wc_str());
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

/*!
 * @brief (Windows固有)標準エラー出力を確保する
 * @details
 * Windowsアプリケーションは既定でコンソールを持たないため、
 * 診断メッセージを観測できるようコンソールを割り当てて標準エラー出力を接続する。
 * 親プロセスのコンソールがあればそちらを優先して使う。
 * 既に接続済みの場合に呼んでも問題は無い。
 *
 * ただし「Hengband.exe --control-port=9000 2>err.log」のように標準エラー出力の
 * 行き先が明示的に指定されている場合、コンソールで置き換えると診断がログに残らなくなるだけでなく、
 * タスクスケジューラ等コンソールを持たない親から起動した際に不要なコンソールウィンドウが
 * 生成されてしまう。自動化からログを取る運用を妨げないよう、既に有効なハンドルがあれば
 * AttachConsole()/AllocConsole()自体を呼ばずに抜ける。
 * この判定はAttachConsole()/AllocConsole()より前に行う必要がある。
 * これらのAPIはコンソールを持たないプロセスに対して標準ハンドル自体を新規に有効化してしまうため、
 * 呼び出し後に判定すると常に「既に接続済み」と誤認してしまう。
 *
 * この早期returnにより、--debug-console指定時に標準エラー出力が既にリダイレクトされていると
 * create_console()が期待するコンソールが確保されず、標準出力がCONOUT$へ繋がらない場合がある。
 * --debug-consoleは対話デバッグ用途で通常はリダイレクトと併用しないため許容している。
 */
void attach_console()
{
    const auto handle = ::GetStdHandle(STD_ERROR_HANDLE);
    const auto has_redirected_stderr = (handle != nullptr) && (handle != INVALID_HANDLE_VALUE);
    if (has_redirected_stderr) {
        return;
    }

    if (!::AttachConsole(ATTACH_PARENT_PROCESS)) {
        ::AllocConsole();
    }

    FILE *stream = nullptr;
    if (freopen_s(&stream, "CONOUT$", "w", stderr) != 0) {
        // 標準エラー出力が使えず診断メッセージが全て失われるため、デバッガから観測できる経路へ通知する
        ::OutputDebugStringA("hengband: failed to attach stderr\n");
    }
}

/*!
 * @brief (Windows固有)画面をHTMLファイルに保存する
 * @details
 * ファイル保存ダイアログを表示し、指定のファイルに画面内容を保存する。
 * @param hWnd ダイアログの親にするウインドウのハンドル
 */
void save_screen_as_html(HWND hWnd)
{
    std::vector<WCHAR> buf(MAIN_WIN_MAX_PATH + 1);
    OPENFILENAMEW ofnw{};
    ofnw.lStructSize = sizeof(ofnw);
    ofnw.hwndOwner = hWnd;
    ofnw.lpstrFilter = L"HTML Files (*.html)\0*.html\0";
    ofnw.nFilterIndex = 1;
    ofnw.lpstrFile = &buf[0];
    ofnw.nMaxFile = MAIN_WIN_MAX_PATH;
    ofnw.lpstrDefExt = L"html";
    ofnw.lpstrInitialDir = NULL;
    ofnw.lpstrTitle = _(L"HTMLでスクリーンダンプを保存", L"Save screen dump as HTML.");
    ofnw.Flags = OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT;

    if (GetSaveFileNameW(&ofnw)) {
        exe_cmd_save_screen_html(to_multibyte(&buf[0]).c_str(), false);
    }
}

/*!
 * @brief 対象ファイルを選択した状態でエクスプローラーを開く
 * @param path 対象ファイルのパス
 */
void open_dir_in_explorer(const std::filesystem::path &path)
{
    std::wstringstream ss;
    ss << L"/select," << path.wstring();
    ShellExecuteW(NULL, NULL, L"explorer.exe", ss.str().data(), NULL, SW_SHOWNORMAL);
}

/*!
 * @brief GetOpenFileNameW APIのラッパー
 * @param ofn GetOpenFileNameWに指定するOPENFILENAMEW構造体へのポインタ。
 * lpstrFile、nMaxFileメンバの設定は無視される（関数内で上書きするため）。
 * @param path_dir GetOpenFileNameWに指定する初期フォルダパス。
 * @param path_file 初期選択ファイルパス
 * @param max_name_size 選択ファイルパスの最大長
 * @return 選択されたファイルパス。選択をキャンセルした場合はtl::nullopt。
 */
tl::optional<std::filesystem::path> get_open_filename(OPENFILENAMEW *ofn, const std::filesystem::path &path_dir, const std::filesystem::path &path_file, DWORD max_name_size)
{
    std::vector<WCHAR> buf(max_name_size);
    const auto path_file_str = path_file.wstring();
    const auto path_dir_str = path_dir.wstring();

    if (path_file_str.length() < buf.size()) {
        std::copy(path_file_str.begin(), path_file_str.end(), buf.begin());
    }

    ofn->lpstrFile = buf.data();
    ofn->nMaxFile = buf.size();
    ofn->lpstrInitialDir = path_dir_str.empty() ? nullptr : path_dir_str.data();

    if (GetOpenFileNameW(ofn)) {
        return tl::make_optional<std::filesystem::path>(buf.data());
    }

    return tl::nullopt;
}

/*!
 * @brief Validate a file
 */
void validate_file(const std::filesystem::path &s)
{
    if (std::filesystem::is_regular_file(s)) {
        return;
    }

    const auto &file = s.string();
    quit(fmt::format(_("必要なファイル[{}]が見あたりません。", "Cannot find required file:\n{}"), file));
}
