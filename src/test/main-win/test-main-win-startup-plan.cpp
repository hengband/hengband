/*!
 * @brief 起動の判断のテスト
 * @details ロケールは設定せず、ダイアログも出さない。ゲームも始めない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-startup-plan.h"

#include <doctest/doctest.h>

#include <string>

TEST_CASE("Startup locale on Japanese prefers UTF-8 and falls back")
{
    const auto locale = StartupLocale(true);
    CHECK_EQ(std::string(locale.preferred()), std::string("ja_JP.UTF-8"));
    CHECK_UNARY(locale.has_fallback());
    CHECK_EQ(std::string(locale.fallback()), std::string(".UTF-8"));
}

TEST_CASE("Startup locale on English uses ja_JP once")
{
    const auto locale = StartupLocale(false);
    CHECK_EQ(std::string(locale.preferred()), std::string("ja_JP"));
    CHECK_UNARY_FALSE(locale.has_fallback());
    CHECK_UNARY(locale.fallback().empty());
}

TEST_CASE("Startup locale needs a fallback when the Japanese preferred name fails")
{
    CHECK_UNARY(StartupLocale(true).fallback_needed(true));
}

TEST_CASE("Startup locale keeps the preferred name when Japanese succeeds")
{
    CHECK_UNARY_FALSE(StartupLocale(true).fallback_needed(false));
}

TEST_CASE("Startup locale does not need a fallback when the English preferred name fails")
{
    CHECK_UNARY_FALSE(StartupLocale(false).fallback_needed(true));
}

TEST_CASE("Startup locale does not need a fallback when the English preferred name succeeds")
{
    CHECK_UNARY_FALSE(StartupLocale(false).fallback_needed(false));
}

TEST_CASE("Startup code page failure quits on the console when headless")
{
    const auto failure = CodePageFailure(true).response();
    CHECK_EQ(failure.kind, StartupFailureKind::HeadlessQuit);
    CHECK_EQ(failure.dialog_exit_code, 1);
    CHECK_EQ(std::string(failure.headless_message), std::string("This version of Hengband requires Windows 10 version 1903 or later."));
    CHECK_EQ(std::wstring(failure.dialog_message), std::wstring(L"このバージョンの変愚蛮怒は Windows 10 バージョン 1903 以降で動きます。"));
    CHECK_EQ(std::wstring(failure.dialog_title), std::wstring(L"エラー！"));
}

TEST_CASE("Startup code page failure shows a dialog and returns 1")
{
    const auto failure = CodePageFailure(false).response();
    CHECK_EQ(failure.kind, StartupFailureKind::Dialog);
    CHECK_EQ(failure.dialog_exit_code, 1);
    CHECK_EQ(std::wstring(failure.dialog_message), std::wstring(L"このバージョンの変愚蛮怒は Windows 10 バージョン 1903 以降で動きます。"));
    CHECK_EQ(std::wstring(failure.dialog_title), std::wstring(L"エラー！"));
}

TEST_CASE("Startup already running quits on the console when headless")
{
    const auto failure = AlreadyRunningFailure(true).response();
    CHECK_EQ(failure.kind, StartupFailureKind::HeadlessQuit);
    CHECK_EQ(failure.dialog_exit_code, 0);
    CHECK_EQ(std::string(failure.headless_message), std::string("Hengband is already running."));
}

TEST_CASE("Startup already running shows a dialog and returns 0")
{
    const auto failure = AlreadyRunningFailure(false).response();
    CHECK_EQ(failure.kind, StartupFailureKind::Dialog);
    CHECK_EQ(failure.dialog_exit_code, 0);
    CHECK_EQ(std::string(failure.headless_message), std::string("Hengband is already running."));
#ifdef JP
    CHECK_EQ(std::wstring(failure.dialog_message), std::wstring(L"変愚蛮怒はすでに起動しています。"));
    CHECK_EQ(std::wstring(failure.dialog_title), std::wstring(L"エラー！"));
#else
    CHECK_EQ(std::wstring(failure.dialog_message), std::wstring(L"Hengband is already running."));
    CHECK_EQ(std::wstring(failure.dialog_title), std::wstring(L"Error"));
#endif
}

TEST_CASE("Startup wait continues while nothing has started")
{
    CHECK_UNARY_FALSE(StartupWait(false, false).finished());
}

TEST_CASE("Startup wait finishes when a game starts")
{
    CHECK_UNARY(StartupWait(true, false).finished());
}

TEST_CASE("Startup wait finishes when a movie starts")
{
    CHECK_UNARY(StartupWait(false, true).finished());
}

TEST_CASE("Startup wait finishes when a game and a movie have both started")
{
    CHECK_UNARY(StartupWait(true, true).finished());
}

TEST_CASE("Startup game plays a movie ahead of a save file")
{
    const auto call = GameStartSelection(true, false).call();
    CHECK_UNARY_FALSE(call.new_game);
    CHECK_UNARY(call.browsing_movie);
}

TEST_CASE("Startup game plays a movie when no save file is selected")
{
    const auto call = GameStartSelection(true, true).call();
    CHECK_UNARY_FALSE(call.new_game);
    CHECK_UNARY(call.browsing_movie);
}

TEST_CASE("Startup game begins a new game when no save file is selected")
{
    const auto call = GameStartSelection(false, true).call();
    CHECK_UNARY(call.new_game);
    CHECK_UNARY_FALSE(call.browsing_movie);
}

TEST_CASE("Startup game loads the selected save file")
{
    const auto call = GameStartSelection(false, false).call();
    CHECK_UNARY_FALSE(call.new_game);
    CHECK_UNARY_FALSE(call.browsing_movie);
}

#endif
