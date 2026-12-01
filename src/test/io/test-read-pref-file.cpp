/*!
 * @brief 設定ファイルの自動書き出し (write_auto_dump()) のテスト
 *
 * 書いた内容が目印のヘッダとフッタで囲まれ、フッタに書いた行数が入ること、
 * 同じ目印で書き直すと前回の部分が置き換わり、自動書き出し以外の行は書いたとおりに残ること、
 * 前回の部分が壊れていれば (フッタの行数が合わない、フッタが無い) ヘッダの行から残し、次に書き出しても増えないこと、
 * 開けなければ、ファイルがあるのに読めなければ、または読み込みの途中でエラーになれば、その旨を表示して false を返すことを検証する。
 * 失敗したときに表示するメッセージは、メモリ上の端末を用意したうえで ScopedMessageCapture で受け取る。
 */

#include "io/read-pref-file.h"
#include "test/scoped-input-term.h"
#include "test/temporary-json-files.h"
#include "view/display-messages.h"
#include <algorithm>
#include <doctest/doctest.h>
#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace {
std::vector<std::string> read_lines(const std::filesystem::path &path)
{
    std::ifstream ifs(path);
    std::vector<std::string> lines;
    for (std::string line; std::getline(ifs, line);) {
        lines.push_back(line);
    }

    return lines;
}

bool dump(const std::filesystem::path &path, std::string_view value)
{
    return write_auto_dump(path, "Test Dump", [value](AutoDumpWriter &writer) {
        writer.print("X:{}\n", value);
        writer.print("Y:2\n");
    });
}
}

TEST_CASE("write_auto_dump appends a section enclosed by the header and the footer with the line count")
{
    test::ScopedInputTerm term;
    ScopedMessageCapture messages;
    test::TemporaryJsonFiles files;
    files.write_raw("test.prf", "A:user line\n");
    const auto path = files.directory / "test.prf";
    REQUIRE_UNARY(dump(path, "1"));
    CHECK_UNARY(messages.messages().empty());

    // 利用者の行・ヘッダ・警告 2 行・書いた 2 行・警告 2 行・フッタ
    const auto lines = read_lines(path);
    REQUIRE_EQ(lines.size(), 9U);
    CHECK_EQ(lines[0], "A:user line");
    CHECK_EQ(lines[1], "# vvvvvvv== Test Dump ==vvvvvvv");
    CHECK_EQ(lines[4], "X:1");
    CHECK_EQ(lines[5], "Y:2");
    // 行数はヘッダとフッタの間の 6 行
    CHECK_EQ(lines[8], "# ^^^^^^^== Test Dump ==^^^^^^^ (6)");
}

TEST_CASE("write_auto_dump replaces the previous section with the same mark")
{
    test::ScopedInputTerm term;
    ScopedMessageCapture messages;
    test::TemporaryJsonFiles files;
    files.write_raw("test.prf", "A:user line\n");
    const auto path = files.directory / "test.prf";
    REQUIRE_UNARY(dump(path, "1"));
    REQUIRE_UNARY(dump(path, "2"));
    CHECK_UNARY(messages.messages().empty());

    const auto lines = read_lines(path);
    REQUIRE_EQ(lines.size(), 9U);
    CHECK_EQ(lines[0], "A:user line");
    CHECK_EQ(std::ranges::count(lines, std::string("# vvvvvvv== Test Dump ==vvvvvvv")), 1);
    CHECK_EQ(lines[4], "X:2");
    CHECK_EQ(lines[8], "# ^^^^^^^== Test Dump ==^^^^^^^ (6)");
}

TEST_CASE("write_auto_dump writes back the other lines as they are written")
{
    test::ScopedInputTerm term;
    ScopedMessageCapture messages;
    test::TemporaryJsonFiles files;
    // 表示用に整形すると、タブは空白に、表示できない文字は ? になる
    files.write_raw("test.prf", "\tA:indented\n# \x01 control\n");
    const auto path = files.directory / "test.prf";
    REQUIRE_UNARY(dump(path, "1"));
    REQUIRE_UNARY(dump(path, "2"));
    CHECK_UNARY(messages.messages().empty());

    const auto lines = read_lines(path);
    REQUIRE_EQ(lines.size(), 10U);
    CHECK_EQ(lines[0], "\tA:indented");
    CHECK_EQ(lines[1], "# \x01 control");
    CHECK_EQ(lines[5], "X:2");
}

TEST_CASE("write_auto_dump accepts spaces around the parenthesis of the line count in the footer")
{
    test::ScopedInputTerm term;
    ScopedMessageCapture messages;
    test::TemporaryJsonFiles files;
    files.write_raw("test.prf", "A:user line\n# vvvvvvv== Test Dump ==vvvvvvv\nX:0\n# ^^^^^^^== Test Dump ==^^^^^^^\t( 1)\n");
    const auto path = files.directory / "test.prf";
    REQUIRE_UNARY(dump(path, "1"));
    const auto lines = read_lines(path);
    REQUIRE_EQ(lines.size(), 9U);
    CHECK_EQ(lines[0], "A:user line");
    CHECK_EQ(lines[1], "# vvvvvvv== Test Dump ==vvvvvvv");
}

TEST_CASE("write_auto_dump keeps the lines of a broken previous section")
{
    test::ScopedInputTerm term;
    ScopedMessageCapture messages;
    test::TemporaryJsonFiles files;
    const auto path = files.directory / "test.prf";
    const auto check_kept = [&path](size_t kept_count) {
        // 残した行の後に、新しい部分 (ヘッダ・警告 2 行・書いた 2 行・警告 2 行・フッタ) が続く
        const auto lines = read_lines(path);
        REQUIRE_EQ(lines.size(), kept_count + 8);
        CHECK_EQ(lines[kept_count], "# vvvvvvv== Test Dump ==vvvvvvv");
        CHECK_EQ(lines.back(), "# ^^^^^^^== Test Dump ==^^^^^^^ (6)");
        return lines;
    };

    SUBCASE("the line count in the footer does not match")
    {
        // 利用者が中の行を書き換えて行数が合わなくなった部分は、ヘッダからフッタまで残す
        files.write_raw("test.prf", "A:user line\n# vvvvvvv== Test Dump ==vvvvvvv\nB:edited\n# ^^^^^^^== Test Dump ==^^^^^^^ (5)\n");
        REQUIRE_UNARY(dump(path, "1"));
        const auto lines = check_kept(4);
        CHECK_EQ(lines[0], "A:user line");
        CHECK_EQ(lines[1], "# vvvvvvv== Test Dump ==vvvvvvv");
        CHECK_EQ(lines[2], "B:edited");
        CHECK_EQ(lines[3], "# ^^^^^^^== Test Dump ==^^^^^^^ (5)");

        // 次に書き出すと、残した部分はそのままで、新しい部分だけが置き換わる
        REQUIRE_UNARY(dump(path, "2"));
        CHECK_EQ(check_kept(4), [&lines] {
            auto expected = lines;
            expected[7] = "X:2";
            return expected;
        }());
    }

    SUBCASE("the footer with the mismatched line count is the last line without a newline")
    {
        files.write_raw("test.prf", "A:user line\n# vvvvvvv== Test Dump ==vvvvvvv\nB:edited\n# ^^^^^^^== Test Dump ==^^^^^^^ (5)");
        REQUIRE_UNARY(dump(path, "1"));
        const auto lines = check_kept(4);
        CHECK_EQ(lines[1], "# vvvvvvv== Test Dump ==vvvvvvv");
        CHECK_EQ(lines[2], "B:edited");
        CHECK_EQ(lines[3], "# ^^^^^^^== Test Dump ==^^^^^^^ (5)");
    }

    SUBCASE("the footer is missing")
    {
        // 改行で終わらない最終行も残る
        files.write_raw("test.prf", "A:user line\n# vvvvvvv== Test Dump ==vvvvvvv\nB:no footer");
        REQUIRE_UNARY(dump(path, "1"));
        const auto lines = check_kept(3);
        CHECK_EQ(lines[0], "A:user line");
        CHECK_EQ(lines[1], "# vvvvvvv== Test Dump ==vvvvvvv");
        CHECK_EQ(lines[2], "B:no footer");
    }

    CHECK_UNARY(messages.messages().empty());
}

TEST_CASE("write_auto_dump reports that it cannot open the file")
{
    test::ScopedInputTerm term;
    ScopedMessageCapture messages;
    test::TemporaryJsonFiles files;
    const auto path = files.directory / "no-such-directory" / "test.prf";
    CHECK_UNARY_FALSE(write_auto_dump(path, "Test Dump", [](AutoDumpWriter &) {}));
    CHECK_EQ(messages.messages().size(), 1U);
    CHECK_UNARY_FALSE(std::filesystem::exists(path));
}

#ifndef _WIN32
TEST_CASE("write_auto_dump does not append to a file that exists but cannot be read")
{
    test::ScopedInputTerm term;
    ScopedMessageCapture messages;
    test::TemporaryJsonFiles files;
    constexpr std::string_view contents = "A:user line\n# vvvvvvv== Test Dump ==vvvvvvv\nX:0\n# ^^^^^^^== Test Dump ==^^^^^^^ (1)\n";
    files.write_raw("test.prf", contents);
    const auto path = files.directory / "test.prf";
    std::filesystem::permissions(path, std::filesystem::perms::owner_write);
    if (std::ifstream(path)) {
        // 権限を無視できる (root など) ときは、読めないファイルを作れない
        MESSAGE("skipped: the file without the read permission can be read");
        return;
    }

    // 前回の部分を消せないので、追記して同じ目印の部分を 2 つにしない
    CHECK_UNARY_FALSE(dump(path, "1"));
    CHECK_EQ(messages.messages().size(), 1U);
    std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
    std::ifstream ifs(path, std::ios::binary);
    CHECK_EQ(std::string(std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>()), contents);
}
#endif

#ifndef _WIN32
TEST_CASE("write_auto_dump reports that it cannot read the file to the end")
{
    test::ScopedInputTerm term;
    ScopedMessageCapture messages;
    test::TemporaryJsonFiles files;
    // libstdc++ ではディレクトリを開けるが、読むと読み込みのエラー (bad()) になる
    const auto path = files.directory / "test.prf";
    std::filesystem::create_directory(path);
    std::ifstream ifs(path);
    std::string line;
    std::getline(ifs, line);
    const auto causes_read_error = ifs.bad();
    ifs.close();
    if (!causes_read_error) {
        // libc++ などでは、読み込みのエラーを終端と区別できない
        MESSAGE("skipped: reading the directory does not cause a read error");
        return;
    }

    CHECK_UNARY_FALSE(dump(path, "1"));
    REQUIRE_EQ(messages.messages().size(), 1U);
    CHECK_EQ(messages.messages().front(), fmt::format(_("ファイル {} を読み込めませんでした。", "Failed to read file {}."), path.string()));
}
#endif
