#pragma once
/*!
 * @file commandline-win.h
 * @brief Windows版固有実装(コマンドライン)ヘッダ
 */

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

/*!
 * @brief コマンドライン情報管理
 */
class CommandLine {
public:
    CommandLine() = default;
    ~CommandLine() = default;
    void operator=(const CommandLine &) = delete;

    /*!
     * @brief コマンドラインオプション処理
     * @details
     * コマンドラインオプションは以下の通り。
     * オプション | 内容
     * ---------- | ----
     * --debug-console | デバッグ用コンソール表示を行う
     * --output-spoilers | 全スポイラー出力を行う
     * 「-」で始まらない最初のオプション | セーブファイルパス
     */
    void handle();

    /*!
     * @brief セーブファイル名取得
     * @details 事前にhandle()を呼び出していること。
     * @return コマンドラインで指定されているセーブファイル名。設定されていなければ空文字列を返す。
     */
    const std::string &get_savefile_option();

private:
    std::string savefile_option;
};

//! 引数の並びから --headless の有無を決める。先頭はプログラム名として除く
class HeadlessLaunchRequest {
public:
    explicit HeadlessLaunchRequest(const std::span<const std::wstring_view> command_arguments);

    bool requested() const;

private:
    std::span<const std::wstring_view> arguments;
};

/*!
 * @brief コマンドライン引数を覚える
 * @param command_arguments CommandLineToArgvW が返す並び。先頭はプログラム名
 */
inline HeadlessLaunchRequest::HeadlessLaunchRequest(const std::span<const std::wstring_view> command_arguments)
    : arguments(command_arguments)
{
}

/*!
 * @brief --headless が指定されているか
 * @return プログラム名より後に、完全一致の L"--headless" があるとき true
 * @details 値の検証はしない。--headless-term-count のような別のオプションは一致しない。
 */
inline bool HeadlessLaunchRequest::requested() const
{
    for (auto index = std::size_t{ 1 }; index < this->arguments.size(); ++index) {
        if (this->arguments[index] == L"--headless") {
            return true;
        }
    }

    return false;
}

/*!
 * コマンドライン情報管理
 */
extern CommandLine command_line;
