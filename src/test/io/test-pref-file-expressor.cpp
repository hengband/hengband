/*!
 * @file test-pref-file-expressor.cpp
 * @brief 設定ファイルの条件式の解析のテスト
 *
 * io/pref-file-expressor.h の process_pref_file_expr() を検証する。
 * 構文の解析は evaluate_condition_expression() に任せているので、そのテストで確かめる。
 * 「$」で始まらない語や、語だけを使う条件式はプレイヤーの情報を使わないので、プレイヤーには nullptr を渡す。
 */

#include "io/pref-file-expressor.h"

#include "autopick/autopick-dirty-flags.h"
#include "autopick/autopick-drawer.h"
#include "autopick/autopick-text-body.h"
#include "io/files-util.h"
#include "io/interpret-pref-file.h"
#include "io/read-pref-file.h"
#include "system/player-type-definition.h"
#include "test/definitions-reader/scoped-reader-state.h"
#include "test/temporary-json-files.h"
#include "util/angband-files.h"
#include "util/finalizer.h"

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#ifdef SET_UID
#include <pwd.h>
#include <unistd.h>
#endif

namespace {

/*!
 * @brief 条件式を1つ解析する
 * @param expr 条件式
 * @return 解析の結果
 * @details 文字列の終端を越えて読むと AddressSanitizer で検出できるよう、
 * 条件式だけが入る大きさの (終端の NUL の無い) バッファに置いてから解析する。
 */
std::string parse(std::string_view expr)
{
    const std::vector<char> buf(expr.begin(), expr.end());
    return process_pref_file_expr(nullptr, std::string_view(buf.data(), buf.size()));
}

}

TEST_CASE("process_pref_file_expr returns a plain word as is")
{
    CHECK_EQ(parse("abc"), "abc");
}

TEST_CASE("process_pref_file_expr compares words with EQU")
{
    CHECK_EQ(parse("[EQU abc abc]"), "1");
    CHECK_EQ(parse("[EQU abc abd]"), "0");
}

TEST_CASE("process_pref_file_expr rejects an unknown variable")
{
    CHECK_EQ(parse("$FOO"), "0");
}

TEST_CASE("process_pref_file_expr_checked distinguishes errors from a false condition")
{
    const auto valid = process_pref_file_expr_checked(nullptr, "[EQU a b]");
    REQUIRE_UNARY(valid.has_value());
    CHECK_EQ(*valid, "0");
    const auto invalid = process_pref_file_expr_checked(nullptr, "[LEQ 0 2O]");
    REQUIRE_UNARY_FALSE(invalid.has_value());
    CHECK_EQ(invalid.error(), ConditionExpressionError::INVALID_NUMBER);
}

TEST_CASE("preference file readers stop and return an error for an invalid condition")
{
    test::TemporaryJsonFiles files;
    test::ScopedReaderState messages;
    const auto restore = util::make_finalizer([directory = ANGBAND_DIR_USER, history = histpref_buf] {
        ANGBAND_DIR_USER = directory;
        histpref_buf = history;
    });
    ANGBAND_DIR_USER = files.directory;
    auto player_unique = std::make_unique<PlayerType>();
    auto *const player_ptr = player_unique.get();
    const ScopedLevels scoped_levels(10, 10);
    for (const auto expression : { "[GEQ $LEVEL 2O]", "[IOR 1 [EQU $TYPO x]]", "[FOO a]", "[EQU a a" }) {
        files.write_raw("condition.prf", std::string("# first line\n?:") + expression + "\n?:1\nH:after\n");
        for (auto mode = 0; mode < 3; ++mode) {
            CAPTURE(expression);
            CAPTURE(mode);
            histpref_buf = "before";
            const auto result = mode == 0   ? process_pref_file(player_ptr, "condition.prf", true)
                                : mode == 1 ? process_autopick_file(player_ptr, "condition.prf")
                                            : process_histpref_file(player_ptr, "condition.prf");
            CHECK_GT(result, 0);
            REQUIRE_UNARY(histpref_buf.has_value());
            CHECK_EQ(*histpref_buf, "before");
        }
    }
    files.write_raw("parent.prf", "%:child.prf\nH:after\n");
    files.write_raw("child.prf", "?:[LEQ 0 abc]\n");
    for (auto mode = 0; mode < 3; ++mode) {
        CAPTURE(mode);
        histpref_buf = "before";
        const auto result = mode == 0   ? process_pref_file(player_ptr, "parent.prf", true)
                            : mode == 1 ? process_autopick_file(player_ptr, "parent.prf")
                                        : process_histpref_file(player_ptr, "parent.prf");
        CHECK_GT(result, 0);
        REQUIRE_UNARY(histpref_buf.has_value());
        CHECK_EQ(*histpref_buf, "before");
    }
    files.write_raw("condition.prf", "?:[GEQ $LEVEL +10]\nH:accepted\n?:[EQU a b]\nH:skipped\n");
    histpref_buf = "";
    CHECK_EQ(process_pref_file(player_ptr, "condition.prf", true), 0);
    REQUIRE_UNARY(histpref_buf.has_value());
    CHECK_EQ(*histpref_buf, "accepted");
}

TEST_CASE("autopick editor keeps lines after a condition error inactive until it is fixed")
{
    AutopickTextBody atb(0, 0);
    atb.set_lines({ "?:[FOO a]", "apple", "?:1", "banana" });

    atb.dirty_flags = DIRTY_EXPRESSION;
    update_autopick_expression_states(nullptr, atb);
    for (auto line = 0; line < 4; ++line) {
        CAPTURE(line);
        CHECK_UNARY((atb.lines[line].state.has(AutopickEntryStatus::BYPASS)));
        CHECK_UNARY((atb.lines[line].state.has(AutopickEntryStatus::EXPRESSION_ERROR)));
    }
    atb.lines[0].line = "?:0";
    update_autopick_expression_states(nullptr, atb);
    CHECK_UNARY((atb.lines[1].state.has(AutopickEntryStatus::BYPASS)));
    CHECK_EQ((atb.lines[3].state.has(AutopickEntryStatus::BYPASS)), false);
    for (auto line = 0; line < 4; ++line) {
        CHECK_EQ((atb.lines[line].state.has(AutopickEntryStatus::EXPRESSION_ERROR)), false);
    }
}

TEST_CASE("autopick editor checks included conditions without changing settings")
{
    test::TemporaryJsonFiles files;
    const auto restore = util::make_finalizer([directory = ANGBAND_DIR_USER, history = histpref_buf] {
        ANGBAND_DIR_USER = directory;
        histpref_buf = history;
    });
    ANGBAND_DIR_USER = files.directory;
    histpref_buf = "before";
    files.write_raw("child.prf", "%:nested.prf\nH:side effect\n");
    files.write_raw("nested.prf", "?:[FOO a]\n");
    AutopickTextBody atb(0, 0);
    atb.set_lines({ "%:child.prf", "apple", "?:1", "banana" });

    atb.dirty_flags = DIRTY_EXPRESSION;
    update_autopick_expression_states(nullptr, atb);
    for (auto line = 0; line < 4; ++line) {
        CHECK_UNARY((atb.lines[line].state.has(AutopickEntryStatus::EXPRESSION_ERROR)));
        CHECK_UNARY((atb.lines[line].state.has(AutopickEntryStatus::BYPASS)));
    }
    files.write_raw("nested.prf", "?:1\n");
    update_autopick_expression_states(nullptr, atb);
    for (auto line = 0; line < 4; ++line) {
        CHECK_EQ((atb.lines[line].state.has(AutopickEntryStatus::EXPRESSION_ERROR)), false);
        CHECK_EQ((atb.lines[line].state.has(AutopickEntryStatus::BYPASS)), false);
    }
    REQUIRE_UNARY(histpref_buf.has_value());
    CHECK_EQ(*histpref_buf, "before");
    atb.lines[0].line = "%:missing.prf";
    update_autopick_expression_states(nullptr, atb);
    CHECK_EQ((atb.lines[3].state.has(AutopickEntryStatus::EXPRESSION_ERROR)), false);
    CHECK_EQ((atb.lines[3].state.has(AutopickEntryStatus::BYPASS)), false);
    files.write_raw("child.prf", "?:0\n%:bad.prf\n");
    files.write_raw("bad.prf", "?:[FOO a]\n");
    CHECK_EQ(check_autopick_file_conditions(nullptr, "child.prf"), 0);
    // 通常の文字挿入で有効な取り込み先をエラーのあるファイルへ変えても再評価する。
    files.write_raw("bad.prf", "?:[FOO a]\n");
    atb.lines[0].line = "%:bad.pr";
    atb.dirty_flags = DIRTY_EXPRESSION;
    update_autopick_expression_states(nullptr, atb);
    CHECK_EQ((atb.lines[3].state.has(AutopickEntryStatus::BYPASS)), false);
    atb.dirty_flags = 0;
    atb.dirty_line = -1;
    atb.cx = static_cast<int>(atb.lines[0].line.size());
    atb.insert_single_letter('f');
    update_autopick_expression_states(nullptr, atb);
    CHECK_UNARY((atb.lines[3].state.has(AutopickEntryStatus::EXPRESSION_ERROR)));
    CHECK_UNARY((atb.lines[3].state.has(AutopickEntryStatus::BYPASS)));
    atb.lines[0].line = "!%:bad.prf";
    atb.dirty_flags = DIRTY_EXPRESSION;
    update_autopick_expression_states(nullptr, atb);
    CHECK_EQ((atb.lines[3].state.has(AutopickEntryStatus::BYPASS)), false);
    atb.dirty_flags = 0;
    atb.dirty_line = -1;
    atb.toggle_command_letter(AutopickMethod::AUTOPICK);
    REQUIRE_EQ(atb.lines[0].line, "%:bad.prf");
    update_autopick_expression_states(nullptr, atb);
    CHECK_UNARY((atb.lines[3].state.has(AutopickEntryStatus::EXPRESSION_ERROR)));
    CHECK_UNARY((atb.lines[3].state.has(AutopickEntryStatus::BYPASS)));
    // 入れ子の読めないパスがあっても、親ファイルの後続の条件式を検証する。
    for (const auto length : { 300, 2000 }) {
        files.write_raw("child.prf", "%:" + std::string(length, 'x') + "\n?:[FOO a]\n");
        CHECK_EQ(check_autopick_file_conditions(nullptr, "child.prf"), PREF_EXPRESSION_ERROR);
        atb.lines[0].line = "%:child.prf";
        atb.dirty_flags = DIRTY_EXPRESSION;
        update_autopick_expression_states(nullptr, atb);
        CHECK_UNARY((atb.lines[3].state.has(AutopickEntryStatus::EXPRESSION_ERROR)));
    }
#ifdef SET_UID
    // ログイン名が実行ユーザーと異なるCIでも、アクセス可能なホームからチルダ展開を確認する。
    // ファイルはホームへ書かず、一時ディレクトリに置く。
    const auto *account = getpwuid(getuid());
    REQUIRE_NE(account, nullptr);
    const auto tilde = "~" + std::string(account->pw_name) + "/";
    const auto home = std::filesystem::canonical(path_parse(tilde));
    const auto target = std::filesystem::canonical(files.directory / "bad.prf");
    const auto include = tilde + target.lexically_relative(home).generic_string();
    CAPTURE(include);
    REQUIRE_UNARY(std::filesystem::equivalent(path_parse(include), target));
    files.write_raw("root.prf", "%:" + include + "\nH:after\n");
    test::ScopedReaderState messages;
    CHECK_EQ(process_autopick_file(nullptr, "root.prf"), PREF_EXPRESSION_ERROR);
    CHECK_EQ(check_autopick_file_conditions(nullptr, include), PREF_EXPRESSION_ERROR);
    atb.lines[0].line = "%:" + include;
    atb.dirty_flags = DIRTY_EXPRESSION;
    update_autopick_expression_states(nullptr, atb);
    CHECK_UNARY((atb.lines[3].state.has(AutopickEntryStatus::EXPRESSION_ERROR)));
#endif
    CHECK_LT(check_autopick_file_conditions(nullptr, std::string(2000, 'x')), 0);
    std::filesystem::create_directory(files.directory / "directory.prf");
    CHECK_LT(check_autopick_file_conditions(nullptr, "directory.prf"), 0);
#ifndef _WIN32
    CHECK_LT(check_autopick_file_conditions(nullptr, "/dev/zero"), 0);
    CHECK_LT(check_autopick_file_conditions(nullptr, "/dev/tty"), 0);
#endif
}

TEST_CASE("autopick editor and reader use the same include recursion boundary")
{
    test::TemporaryJsonFiles files;
    test::ScopedReaderState messages;
    const auto restore = util::make_finalizer([directory = ANGBAND_DIR_USER, history = histpref_buf] {
        ANGBAND_DIR_USER = directory;
        histpref_buf = history;
    });
    ANGBAND_DIR_USER = files.directory;
    for (auto level = 1; level <= 21; ++level) {
        files.write_raw("f" + std::to_string(level) + ".prf", "%:f" + std::to_string(level + 1) + ".prf\n");
    }
    files.write_raw("f22.prf", "?:[FOO a]\n");
    files.write_raw("root.prf", "%:f1.prf\nH:after\n");
    histpref_buf = "";
    CHECK_EQ(process_autopick_file(nullptr, "root.prf"), 0);
    REQUIRE_UNARY(histpref_buf.has_value());
    CHECK_EQ(*histpref_buf, "after");
    CHECK_EQ(check_autopick_file_conditions(nullptr, "f1.prf"), 0);
    files.write_raw("f21.prf", "?:[FOO a]\n");
    CHECK_EQ(process_autopick_file(nullptr, "root.prf"), PREF_EXPRESSION_ERROR);
    CHECK_EQ(check_autopick_file_conditions(nullptr, "f1.prf"), PREF_EXPRESSION_ERROR);
}
