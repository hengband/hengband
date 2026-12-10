/*!
 * @file test-main-win-window-close.cpp
 * @date 2026/12/10
 * @author Hourier
 * @brief メインウィンドウを閉じる判断のテスト
 * @details 終了と緊急セーブの実行は含めない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-window-close.h"

#include <doctest/doctest.h>

TEST_CASE("Closing the window quits before a character exists")
{
    CHECK_EQ(GameWindowClose(false, false).close(true), WindowCloseAction::QUIT_NOW);
    CHECK_EQ(GameWindowClose(false, true).close(true), WindowCloseAction::QUIT_NOW);
    CHECK_EQ(GameWindowClose(true, false).close(false), WindowCloseAction::QUIT_NOW);
}

TEST_CASE("Closing the window refuses when saving is not allowed")
{
    CHECK_EQ(GameWindowClose(true, true).close(false), WindowCloseAction::REFUSE);
}

TEST_CASE("Closing the window asks the game to quit when saving is allowed")
{
    CHECK_EQ(GameWindowClose(true, true).close(true), WindowCloseAction::REQUEST_QUIT_KEY);
}

TEST_CASE("Ending the session panic-saves only after a character exists")
{
    CHECK_EQ(GameWindowClose(false, true).end_session(), SessionEndAction::QUIT_NOW);
    CHECK_EQ(GameWindowClose(true, false).end_session(), SessionEndAction::QUIT_NOW);
    CHECK_EQ(GameWindowClose(true, true).end_session(), SessionEndAction::PANIC_SAVE);
}

#endif
