/*!
 * @brief 警告と終了の判断のテスト
 * @details ダイアログは出さず、ウィンドウも破棄しない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-plog-quit-plan.h"
#include "system/gamevalue.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>

TEST_CASE("Status dialog hides an empty notice")
{
    const StatusDialogPlan plan("");
    const auto warning = plan.warning();
    const auto error = plan.error();
    CHECK_UNARY_FALSE(warning.show);
    CHECK_EQ(warning.style, StatusDialogStyle::None);
    CHECK_UNARY_FALSE(error.show);
    CHECK_EQ(error.style, StatusDialogStyle::None);
}

TEST_CASE("Status dialog warning follows the language")
{
    const auto dialog = StatusDialogPlan("Save failed").warning();
    CHECK_UNARY(dialog.show);
    CHECK_EQ(std::string(dialog.message), std::string("Save failed"));
    CHECK_EQ(dialog.style, StatusDialogStyle::Warning);
#ifdef JP
    CHECK_EQ(std::wstring(dialog.title), std::wstring(L"警告！"));
#else
    CHECK_EQ(std::wstring(dialog.title), std::wstring(L"Warning"));
#endif
}

TEST_CASE("Status dialog error follows the language")
{
    const auto dialog = StatusDialogPlan("Save failed").error();
    CHECK_UNARY(dialog.show);
    CHECK_EQ(std::string(dialog.message), std::string("Save failed"));
    CHECK_EQ(dialog.style, StatusDialogStyle::Error);
#ifdef JP
    CHECK_EQ(std::wstring(dialog.title), std::wstring(L"エラー！"));
#else
    CHECK_EQ(std::wstring(dialog.title), std::wstring(L"Error"));
#endif
}

TEST_CASE("Terminal shutdown order closes higher numbers first")
{
    const auto order = TerminalShutdownOrder::indices();
    CHECK_EQ(order.size(), static_cast<size_t>(MAX_TERM_DATA));
    for (auto step = 0; step < MAX_TERM_DATA; ++step) {
        CHECK_EQ(order[static_cast<size_t>(step)], MAX_TERM_DATA - 1 - step);
    }
    CHECK_EQ(order.back(), 0);
}

TEST_CASE("Terminal close actions restore the font before clearing the handle")
{
    const auto actions = TerminalShutdownOrder::actions();
    REQUIRE_EQ(actions.size(), size_t{ 4 });
    CHECK_EQ(actions[0], TerminalCloseAction::RestoreFont);
    CHECK_EQ(actions[1], TerminalCloseAction::ClearFontRequest);
    CHECK_EQ(actions[2], TerminalCloseAction::DestroyWindow);
    CHECK_EQ(actions[3], TerminalCloseAction::ClearHandle);
}

#endif
