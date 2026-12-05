#pragma once
/*!
 * @file main-win-startup-plan.h
 * @brief 起動時のロケール、起動を止める応答、開始待ち、ゲームの始め方
 * @details windows.h はここには置かない。setlocale、ダイアログ、メッセージループ、play_game は呼び出し側に残す。
 */

#include <string_view>

//! 起動時に CRT へ渡すロケール名
class StartupLocale {
public:
    explicit StartupLocale(const bool is_japanese);

    std::string_view preferred() const;
    bool has_fallback() const;
    bool fallback_needed(const bool preferred_failed) const;
    std::string_view fallback() const;

private:
    bool japanese_build;
};

//! 起動を止めるとき、コンソールへ書いて終えるか、ダイアログを出して戻るか
enum class StartupFailureKind {
    HeadlessQuit,
    Dialog,
};

//! コードページまたは多重起動で止めるときの応答。ダイアログの文字列は Windows API へ .data() で渡す
struct StartupFailure {
    StartupFailureKind kind{};
    int dialog_exit_code = 0;
    std::string_view headless_message{};
    std::wstring_view dialog_message{};
    std::wstring_view dialog_title{};
};

//! UTF-8 でないときの止め方
class CodePageFailure {
public:
    explicit CodePageFailure(const bool headless_requested);

    StartupFailure response() const;

private:
    bool headless;
};

//! すでに起動しているときの止め方
class AlreadyRunningFailure {
public:
    explicit AlreadyRunningFailure(const bool headless_requested);

    StartupFailure response() const;

private:
    bool headless;
};

//! ユーザーがゲーム開始を選ぶまで待つループを終えるか
class StartupWait {
public:
    StartupWait(const bool game_begun, const bool movie_begun);

    bool finished() const;

private:
    bool game_started;
    bool movie_started;
};

//! play_game へ渡す、新規かムービー再生か
struct GameStartCall {
    bool new_game = false;
    bool browsing_movie = false;
};

//! ムービー、新規、選択したセーブファイルのどれで始めるか
class GameStartSelection {
public:
    GameStartSelection(const bool movie_begun, const bool savefile_absent);

    GameStartCall call() const;

private:
    bool movie_started;
    bool savefile_missing;
};
