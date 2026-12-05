/*!
 * @file main-win-startup-plan.cpp
 * @brief 起動時のロケール、起動を止める応答、開始待ち、ゲームの始め方
 */

#include "main-win/main-win-startup-plan.h"
#include "locale/language-switcher.h"

/*!
 * @brief 日本語版かどうかを覚える
 * @param is_japanese 日本語版のビルドなら真
 */
StartupLocale::StartupLocale(const bool is_japanese)
    : japanese_build(is_japanese)
{
}

/*!
 * @brief 最初に試すロケール名を返す
 * @return 日本語版は ja_JP.UTF-8。英語版は ja_JP
 */
std::string_view StartupLocale::preferred() const
{
    if (this->japanese_build) {
        return "ja_JP.UTF-8";
    }

    return "ja_JP";
}

/*!
 * @brief 最初のロケール設定に失敗したとき、別の名前を試すかを返す
 * @return 日本語版だけ真
 */
bool StartupLocale::has_fallback() const
{
    return this->japanese_build;
}

/*!
 * @brief 次のロケール名を試すかを返す
 * @param preferred_failed 最初の setlocale が失敗した
 * @return 日本語版で、最初の設定に失敗したときだけ真
 */
bool StartupLocale::fallback_needed(const bool preferred_failed) const
{
    return preferred_failed && this->has_fallback();
}

/*!
 * @brief 次に試すロケール名を返す
 * @return 日本語版は .UTF-8。英語版は空
 */
std::string_view StartupLocale::fallback() const
{
    if (!this->japanese_build) {
        return {};
    }

    return ".UTF-8";
}

/*!
 * @brief ヘッドレス起動かどうかを覚える
 * @param headless_requested ウィンドウを作らない起動なら真
 */
CodePageFailure::CodePageFailure(const bool headless_requested)
    : headless(headless_requested)
{
}

/*!
 * @brief UTF-8 でないときの応答を返す
 * @return ヘッドレスならコンソールへ英語の文を書いて終える。そうでなければ日本語のダイアログを出し、戻り値は 1
 */
StartupFailure CodePageFailure::response() const
{
    StartupFailure failure;
    failure.dialog_exit_code = 1;
    failure.headless_message = "This version of Hengband requires Windows 10 version 1903 or later.";
    failure.dialog_message = L"このバージョンの変愚蛮怒は Windows 10 バージョン 1903 以降で動きます。";
    failure.dialog_title = L"エラー！";
    failure.kind = this->headless ? StartupFailureKind::HeadlessQuit : StartupFailureKind::Dialog;
    return failure;
}

/*!
 * @brief ヘッドレス起動かどうかを覚える
 * @param headless_requested ウィンドウを作らない起動なら真
 */
AlreadyRunningFailure::AlreadyRunningFailure(const bool headless_requested)
    : headless(headless_requested)
{
}

/*!
 * @brief すでに起動しているときの応答を返す
 * @return ヘッドレスならコンソールへ英語の文を書いて終える。そうでなければダイアログを出し、戻り値は 0
 */
StartupFailure AlreadyRunningFailure::response() const
{
    StartupFailure failure;
    failure.dialog_exit_code = 0;
    failure.headless_message = "Hengband is already running.";
    failure.dialog_message = _(L"変愚蛮怒はすでに起動しています。", L"Hengband is already running.");
    failure.dialog_title = _(L"エラー！", L"Error");
    failure.kind = this->headless ? StartupFailureKind::HeadlessQuit : StartupFailureKind::Dialog;
    return failure;
}

/*!
 * @brief ゲームかムービーが始まっているかを覚える
 * @param game_begun ゲームの開始後
 * @param movie_begun ムービーの再生中
 */
StartupWait::StartupWait(const bool game_begun, const bool movie_begun)
    : game_started(game_begun)
    , movie_started(movie_begun)
{
}

/*!
 * @brief 開始待ちを終えるかを返す
 * @return ゲームかムービーのどちらかが始まっていれば真
 */
bool StartupWait::finished() const
{
    return this->game_started || this->movie_started;
}

/*!
 * @brief ムービーとセーブファイルの有無を覚える
 * @param movie_begun ムービーの再生を選んでいる
 * @param savefile_absent セーブファイルが選ばれていない
 */
GameStartSelection::GameStartSelection(const bool movie_begun, const bool savefile_absent)
    : movie_started(movie_begun)
    , savefile_missing(savefile_absent)
{
}

/*!
 * @brief play_game へ渡すフラグを返す
 * @return ムービーを優先する。ムービーでなければ、セーブファイルが空のとき新規、あるときはそのファイル
 */
GameStartCall GameStartSelection::call() const
{
    GameStartCall call;
    if (this->movie_started) {
        call.browsing_movie = true;
        return call;
    }

    if (this->savefile_missing) {
        call.new_game = true;
    }

    return call;
}
