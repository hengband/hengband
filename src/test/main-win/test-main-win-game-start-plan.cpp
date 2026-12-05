/*!
 * @brief ゲーム開始の判断のテスト
 * @details ファイルは確認せず、画面にも出さない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "main-win/main-win-game-start-plan.h"

#include <doctest/doctest.h>

#include <string>

TEST_CASE("Savefile option ignores an empty path")
{
    const auto choice = SavefileOption("").choice();
    CHECK_EQ(choice.kind, SavefileChoiceKind::Ignore);
    CHECK_UNARY(choice.path.empty());
}

TEST_CASE("Savefile option adopts the given path")
{
    const auto choice = SavefileOption("C:\\Hengband\\save\\hero").choice();
    CHECK_EQ(choice.kind, SavefileChoiceKind::Adopt);
    CHECK_EQ(std::string(choice.path), std::string("C:\\Hengband\\save\\hero"));
}

TEST_CASE("Savefile option keeps a blank path")
{
    const auto choice = SavefileOption(" ").choice();
    CHECK_EQ(choice.kind, SavefileChoiceKind::Adopt);
    CHECK_EQ(std::string(choice.path), std::string(" "));
}

TEST_CASE("File menu prompt stays hidden when not requested")
{
    const auto prompt = FileMenuPromptPlan(false).prompt();
    CHECK_UNARY_FALSE(prompt.show);
}

TEST_CASE("File menu prompt follows the language")
{
    const auto prompt = FileMenuPromptPlan(true).prompt();
    CHECK_UNARY(prompt.show);
    CHECK_EQ(prompt.row, 23);
#ifdef JP
    CHECK_EQ(std::string(prompt.text), std::string("[ファイル] メニューの [新規] または [開く] を選択してください。"));
    CHECK_EQ(prompt.column, 8);
#else
    CHECK_EQ(std::string(prompt.text), std::string("[Choose 'New' or 'Open' from the 'File' menu]"));
    CHECK_EQ(prompt.column, 17);
#endif
}

#endif
