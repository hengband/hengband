/*!
 * @file test-autopick-reader-writer.cpp
 * @brief 自動拾い設定ファイルの読み書きのテスト
 */

#include "autopick/autopick-reader-writer.h"

#include "autopick/autopick-util.h"
#include "io/files-util.h"
#include "test/scoped-input-term.h"
#include "test/scoped-restore.h"
#include "test/string-helpers.h"
#include "test/temporary-json-files.h"
#include "view/display-messages.h"

#include <doctest/doctest.h>
#include <fmt/format.h>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr auto PLAYER_BASE_NAME = "Tester";

//! 以前の行数の上限 (5998 行) を超える行数
constexpr auto MANY_LINES = 7000;

/*!
 * @brief 「line1」から始まる番号付きの行を作る
 * @param num_lines 行数
 * @return 行の配列
 */
std::vector<std::string> make_numbered_lines(int num_lines)
{
    std::vector<std::string> lines;
    for (auto i = 1; i <= num_lines; i++) {
        lines.push_back(fmt::format("line{}", i));
    }

    return lines;
}

/*!
 * @brief 行の配列を改行でつなげる
 * @param lines 行の配列
 * @return 各行の末尾に改行を付けてつなげた文字列
 */
std::string join_lines(const std::vector<std::string> &lines)
{
    std::string text;
    for (const auto &line : lines) {
        text.append(line).append("\n");
    }

    return text;
}

}

TEST_CASE("read_pickpref_text_lines reads all the lines of a file with many lines")
{
    test::TemporaryJsonFiles files;
    const auto restore = test::scoped_restore(ANGBAND_DIR_USER);
    ANGBAND_DIR_USER = files.directory;
    const auto expected = make_numbered_lines(MANY_LINES);
    files.write_raw(pickpref_filename(PLAYER_BASE_NAME, PickType::WITH_PNAME), join_lines(expected));

    const auto [filename_mode, lines] = read_pickpref_text_lines(PLAYER_BASE_NAME);
    CHECK_EQ(filename_mode, PickType::WITH_PNAME);
    CHECK_EQ(lines, expected);
}

TEST_CASE("read_pickpref_text_lines reads an existing empty file without falling back to another file")
{
    test::TemporaryJsonFiles files;
    const auto restore = test::scoped_restore(ANGBAND_DIR_USER);
    ANGBAND_DIR_USER = files.directory;
    files.write_raw(pickpref_filename(PLAYER_BASE_NAME, PickType::WITH_PNAME), "");
    files.write_raw(pickpref_filename(PLAYER_BASE_NAME, PickType::DEFAULT), "other\n");

    const auto [filename_mode, lines] = read_pickpref_text_lines(PLAYER_BASE_NAME);
    CHECK_EQ(filename_mode, PickType::WITH_PNAME);
    CHECK_UNARY(lines.empty());
}

TEST_CASE("read_pickpref_text_lines copies the default file with notes when no user file exists")
{
    // 初めて起動したことを知らせるメッセージは、メモリ上の端末を用意したうえで受け取る
    test::ScopedInputTerm term;
    ScopedMessageCapture messages;
    test::TemporaryJsonFiles files;
    const auto restore_user = test::scoped_restore(ANGBAND_DIR_USER);
    const auto restore_pref = test::scoped_restore(ANGBAND_DIR_PREF);
    ANGBAND_DIR_USER = files.directory / "user";
    ANGBAND_DIR_PREF = files.directory / "pref";
    std::filesystem::create_directories(ANGBAND_DIR_USER);
    const auto filename = pickpref_filename(PLAYER_BASE_NAME, PickType::DEFAULT);
    files.write_raw(std::filesystem::path("pref") / filename, "line1\nline2\n");

    const auto [filename_mode, lines] = read_pickpref_text_lines(PLAYER_BASE_NAME);
    CHECK_EQ(filename_mode, PickType::DEFAULT);
    CHECK_EQ(messages.messages().size(), 3U);

    // 注記の 5 行 (前後の「#***」と、メッセージの 3 行)・空行 2 行・コピーした 2 行
    REQUIRE_EQ(lines.size(), 9U);
    CHECK_EQ(lines[0], "#***");
    CHECK_UNARY(lines[1].starts_with("#***  "));
    CHECK_EQ(lines[4], "#***");
    CHECK_UNARY(lines[5].empty());
    CHECK_UNARY(lines[6].empty());
    CHECK_EQ(lines[7], "line1");
    CHECK_EQ(lines[8], "line2");
}

#ifdef JP
TEST_CASE("read_pickpref_text_lines converts lines in another encoding to the system encoding")
{
    // ゲームが設定ファイルを読むとき (angband_fgets()) と同じく、内部の文字コード (UTF-8) でない行は推定して変換する。
    // ここでは旧版の EUC-JP の行を変換する
    constexpr std::string_view other_kanji = "\xb4\xc1\xbb\xfa"; //!< 漢字 (EUC-JP)
    test::TemporaryJsonFiles files;
    const auto restore = test::scoped_restore(ANGBAND_DIR_USER);
    ANGBAND_DIR_USER = files.directory;
    files.write_raw(pickpref_filename(PLAYER_BASE_NAME, PickType::WITH_PNAME), test::cat("# ", other_kanji, "\n~\n"));

    const auto [filename_mode, lines] = read_pickpref_text_lines(PLAYER_BASE_NAME);
    CHECK_EQ(filename_mode, PickType::WITH_PNAME);
    CHECK_EQ(lines, (std::vector<std::string>{ test::cat("# ", test::KANJI_KAN, test::KANJI_JI), "~" }));
}
#endif

TEST_CASE("write_text_lines writes all the lines of many lines")
{
    test::TemporaryJsonFiles files;
    const auto restore = test::scoped_restore(ANGBAND_DIR_USER);
    ANGBAND_DIR_USER = files.directory;
    const auto lines = make_numbered_lines(MANY_LINES);

    REQUIRE_UNARY(write_text_lines("written.prf", lines));
    // 改行は環境によって変わる (Windows では CRLF) ので、書いたときと同じテキストモードで読む
    std::ifstream ifs(files.directory / "written.prf");
    std::vector<std::string> written_lines;
    std::string line;
    while (std::getline(ifs, line)) {
        written_lines.push_back(std::move(line));
    }

    CHECK_EQ(written_lines, lines);
}

TEST_CASE("write_text_lines returns false when the file cannot be opened")
{
    test::TemporaryJsonFiles files;
    const auto restore = test::scoped_restore(ANGBAND_DIR_USER);
    // 無いディレクトリの中には開けない
    ANGBAND_DIR_USER = files.directory / "missing";

    CHECK_UNARY_FALSE(write_text_lines("written.prf", { "line1" }));
}
