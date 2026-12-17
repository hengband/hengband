/*!
 * @file test-angband-files.cpp
 * @brief path_build() のテスト
 *
 * Windows 日本語版では、std::filesystem::path へ渡す前にファイル名を UTF-8 から UTF-16 へ変換する。
 * 相対パスだけでなく、'\\' 始まりの早期 return 経路でも同じ変換が必要なことを検証する。
 *
 * 多バイト文字のテストデータは16進エスケープで書く (src/test/README.md を参照)。
 *
 * また、Unix 版の path_parse() がパスの先頭の「~」を展開できない場合に、
 * 例外を投げず開けないパスとして扱うことを検証する。
 *
 * open_ofstream() は、既定では既存のファイルを切り詰め、std::ios::app なら追記することを検証する。
 *
 * open_ifstream() は、テキストのファイルを読めることと、Unix 系では開けないパスで例外を投げないことを検証する。
 * open_ofstream_to_append_lines() は、改行で終わらないファイルにだけ改行を補ってから追記することを検証する。
 *
 * AppendRollback は、追記した分を取り消し、追記で作ったファイルは消すことを検証する。
 *
 * angband_fgets() は、'\0' を含む行をその '\0' で切った1行として返すことと、タブや表示できない文字を整形することを検証する。
 * read_converted_lines() は、行を整形せずに読むことを検証する。
 * write_back_lines() は、一時ファイルを残さずに置き換え、書き込めないファイルは変えず、
 * シンボリックリンクと権限を保つことを検証する。
 *
 * Unix 系の日本語版では、rename_legacy_named_file() が旧版の EUC-JP の名前のファイルを
 * 今の名前に付け替えることを検証する。
 */

#include "test/string-helpers.h"
#include "test/temporary-json-files.h"
#include "util/angband-files.h"
#include "util/finalizer.h"
#include <doctest/doctest.h>
#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <tl/optional.hpp>
#include <vector>

#if defined(_WIN32) && defined(JP)
namespace {
constexpr std::string_view NIHON_UTF8 = "\xe6\x97\xa5\xe6\x9c\xac"; //!< 日本 (UTF-8)
}

TEST_CASE("path_build appends a UTF-8 file name as UTF-16 on Windows")
{
    const auto built = path_build(std::filesystem::path(L"pref"), NIHON_UTF8);
    CHECK_EQ(built.filename().wstring(), L"\u65e5\u672c");
}

TEST_CASE("path_build converts a root-relative UTF-8 path on the early-return path")
{
    const auto built = path_build(std::filesystem::path(L"ignored"), test::cat("\\", NIHON_UTF8, "\\file.prf"));
    CHECK_EQ(built.wstring(), L"\\\u65e5\u672c\\file.prf");
}

TEST_CASE("path_build converts a UTF-8 path when the directory argument is empty")
{
    const auto built = path_build({}, test::cat(NIHON_UTF8, ".prf"));
    CHECK_EQ(built.wstring(), L"\u65e5\u672c.prf");
}

TEST_CASE("std::filesystem::path converts std::string as UTF-8 when the active code page is UTF-8")
{
    // 日本語版は、マニフェストで ANSI のコードページを UTF-8 にするので、std::string とパスの変換も UTF-8 で行われる
    CHECK_EQ(std::filesystem::path(std::string(NIHON_UTF8)).wstring(), L"\u65e5\u672c");
    CHECK_EQ(std::filesystem::path(L"\u65e5\u672c").string(), NIHON_UTF8);
}
#endif

#ifndef _WIN32
namespace {
//! 存在しないはずのユーザー名で始まるパス
constexpr auto PATH_OF_NO_SUCH_USER = "~hengband-test-no-such-user/file.txt";
}

TEST_CASE("path_parse returns an empty path for a user that does not exist")
{
    CHECK_UNARY(path_parse(PATH_OF_NO_SUCH_USER).empty());
}

TEST_CASE("path_parse returns an empty path for a user name that is too long")
{
    const auto path = "~" + std::string(200, 'a') + "/file.txt";
    CHECK_UNARY(path_parse(path).empty());
}

TEST_CASE("path_parse returns a path without a leading tilde as is")
{
    CHECK_EQ(path_parse("lib/help/help.hlp"), std::filesystem::path("lib/help/help.hlp"));
}

TEST_CASE("open_ofstream fails without throwing for a user that does not exist")
{
    CHECK_UNARY_FALSE(open_ofstream(PATH_OF_NO_SUCH_USER).is_open());
}

TEST_CASE("open_ifstream fails without throwing for a user that does not exist")
{
    CHECK_UNARY_FALSE(open_ifstream(PATH_OF_NO_SUCH_USER).is_open());
}
#endif

using namespace std::literals;

namespace {
/*!
 * @brief ストリームから読む angband_fgets() で、内容の終端まで読んだ行を返す
 * @param content ストリームの内容
 * @return 読んだ行の並び
 */
std::vector<std::string> read_all_lines(std::string_view content)
{
    std::istringstream iss{ std::string(content) };
    std::vector<std::string> lines;
    for (auto line = angband_fgets(iss); line; line = angband_fgets(iss)) {
        lines.push_back(std::move(*line));
    }

    return lines;
}
}

TEST_CASE("angband_fgets returns an empty line for a line starting with NUL")
{
    CHECK_EQ(read_all_lines("\0abc\nxyz\n"sv), (std::vector<std::string>{ "", "xyz" }));

    // 改行の無い最後の行でも、読み取った行として空の行を返す
    CHECK_EQ(read_all_lines("\0abc"sv), std::vector<std::string>{ "" });
}

TEST_CASE("angband_fgets returns an empty line for a long line starting with NUL")
{
    // 読み取りのバッファの大きさに関わらず、行全体を1行として扱う
    std::string content(1, '\0');
    content.append(1023, 'f').append("\nxyz\n");
    CHECK_EQ(read_all_lines(content), (std::vector<std::string>{ "", "xyz" }));
}

TEST_CASE("angband_fgets cuts a line at NUL without joining it with the next line")
{
    CHECK_EQ(read_all_lines("ab\0cd\nxyz\n"sv), (std::vector<std::string>{ "ab", "xyz" }));
}

TEST_CASE("angband_fgets keeps empty lines and the last line without a newline")
{
    CHECK_EQ(read_all_lines("abc\n\nxyz"), (std::vector<std::string>{ "abc", "", "xyz" }));
    CHECK_UNARY(read_all_lines("").empty());
}

TEST_CASE("angband_fgets expands tabs and replaces characters that cannot be displayed")
{
    CHECK_EQ(read_all_lines("a\tb\r\n\x01\n"), (std::vector<std::string>{ "a       b?", "?" }));
}

#ifdef JP
TEST_CASE("angband_fgets replaces a wave dash and a minus sign with the fullwidth forms used in the game data")
{
    // 波ダッシュ (〜 U+301C)・マイナス記号 (− U+2212) を、全角チルダ (～ U+FF5E)・全角ハイフンマイナス (－ U+FF0D) にする
    CHECK_EQ(read_all_lines("a\xe3\x80\x9c\xe2\x88\x92\n"sv), std::vector<std::string>{ "a\xef\xbd\x9e\xef\xbc\x8d" });
}
#endif

#if defined(JP) && !defined(_WIN32)
using namespace test;

// テストのファイルは、同時に走るほかのテストと重ならない一時ディレクトリ (TemporaryJsonFiles) に作る
namespace {
constexpr std::string_view NIHON_UTF8 = "\xe6\x97\xa5\xe6\x9c\xac"; //!< 日本 (UTF-8)
constexpr std::string_view NIHON_EUC = "\xc6\xfc\xcb\xdc"; //!< 日本 (EUC-JP)

std::string read_file(const std::filesystem::path &path)
{
    std::ifstream ifs(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>());
}

/*!
 * @brief 旧名 (EUC-JP) のファイルを作る
 * @return 作れたら true
 * @details UTF-8 として正しくない名前のファイルを作れないファイルシステム (macOS の APFS など) では、
 * 旧名のセーブファイルもできないので、作れなければテストを省く。
 */
bool write_legacy_file(const TemporaryJsonFiles &dir, const std::filesystem::path &name, std::string_view data)
{
    try {
        dir.write_raw(name, data);
        return true;
    } catch (const std::ios_base::failure &) {
        MESSAGE("Skipped: the file system cannot create a file whose name is not valid UTF-8.");
        return false;
    }
}
}

TEST_CASE("rename_legacy_named_file renames a file named in EUC-JP")
{
    const TemporaryJsonFiles dir;
    const auto path = dir.directory / cat("1000.", NIHON_UTF8);
    const auto legacy_path = dir.directory / cat("1000.", NIHON_EUC);
    if (!write_legacy_file(dir, legacy_path.filename(), "legacy")) {
        return;
    }

    // 付け替えたら、今の名前のパスを返す
    CHECK_EQ(rename_legacy_named_file(path), path);
    CHECK_EQ(read_file(path), "legacy");
    CHECK_UNARY_FALSE(std::filesystem::exists(legacy_path));
}

TEST_CASE("rename_legacy_named_file keeps both files when the file already exists")
{
    const TemporaryJsonFiles dir;
    const auto path = dir.directory / cat("1000.", NIHON_UTF8);
    const auto legacy_path = dir.directory / cat("1000.", NIHON_EUC);
    dir.write_raw(path.filename(), "current");
    if (!write_legacy_file(dir, legacy_path.filename(), "legacy")) {
        return;
    }

    CHECK_UNARY_FALSE(rename_legacy_named_file(path).has_value());
    CHECK_EQ(read_file(path), "current");
    CHECK_EQ(read_file(legacy_path), "legacy");
}

TEST_CASE("rename_legacy_named_file does nothing without a file named in EUC-JP")
{
    const TemporaryJsonFiles dir;
    const auto path = dir.directory / cat("1000.", NIHON_UTF8);
    CHECK_UNARY_FALSE(rename_legacy_named_file(path).has_value());
    CHECK_UNARY_FALSE(std::filesystem::exists(path));

    // ASCII だけの名前は旧名も同じなので、引き継がない
    const auto ascii_path = dir.directory / "1000.Frodo";
    dir.write_raw(ascii_path.filename(), "ascii");
    CHECK_UNARY_FALSE(rename_legacy_named_file(ascii_path).has_value());
    CHECK_EQ(read_file(ascii_path), "ascii");
}

TEST_CASE("path_build_inheriting_legacy_name returns the renamed path of a file named in EUC-JP")
{
    const TemporaryJsonFiles dir;
    const auto file = cat("picktype-", NIHON_UTF8, ".prf");
    const auto legacy_path = dir.directory / cat("picktype-", NIHON_EUC, ".prf");
    if (!write_legacy_file(dir, legacy_path.filename(), "legacy")) {
        return;
    }

    const auto path = path_build_inheriting_legacy_name(dir.directory, file);
    CHECK_EQ(path, path_build(dir.directory, file));
    CHECK_EQ(read_file(path), "legacy");
    CHECK_UNARY_FALSE(std::filesystem::exists(legacy_path));

    // 旧名のファイルが無ければ、path_build() と同じパスを返す
    CHECK_EQ(path_build_inheriting_legacy_name(dir.directory, "picktype.prf"), path_build(dir.directory, "picktype.prf"));
}
#endif

namespace {
// テキストモードで書いた改行は、Windows では CRLF になる
#ifdef _WIN32
constexpr std::string_view text_newline = "\r\n";
#else
constexpr std::string_view text_newline = "\n";
#endif

/*!
 * @brief ファイルの中身をそのまま読む
 * @param path ファイルのパス
 * @return ファイルの中身
 */
std::string read_text_file(const std::filesystem::path &path)
{
    std::ifstream ifs(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(ifs), std::istreambuf_iterator<char>());
}
}

TEST_CASE("open_ofstream truncates the file by default and appends with std::ios::app")
{
    const test::TemporaryJsonFiles dir;
    const auto path = dir.directory / "output.txt";
    dir.write_raw(path.filename(), "old");

    {
        auto ofs = open_ofstream(path);
        REQUIRE_UNARY(ofs.is_open());
        ofs << "first";
    }
    CHECK_EQ(read_text_file(path), "first");

    {
        auto ofs = open_ofstream(path, std::ios::app);
        REQUIRE_UNARY(ofs.is_open());
        ofs << "second";
    }
    CHECK_EQ(read_text_file(path), "firstsecond");
}

TEST_CASE("open_ifstream reads lines of a text file with angband_fgets")
{
    const test::TemporaryJsonFiles dir;
    const auto path = dir.directory / "input.txt";
    dir.write_raw(path.filename(), "abc\n\txyz\n");

    auto ifs = open_ifstream(path);
    REQUIRE_UNARY(ifs.is_open());
    const auto first = angband_fgets(ifs);
    REQUIRE_UNARY(first.has_value());
    CHECK_EQ(*first, "abc");
    const auto second = angband_fgets(ifs);
    REQUIRE_UNARY(second.has_value());
    CHECK_EQ(*second, "        xyz");
    CHECK_UNARY_FALSE(angband_fgets(ifs).has_value());
}

TEST_CASE("read_converted_lines reads lines without expanding tabs, replacing characters or cutting at NUL")
{
    using namespace std::literals::string_literals;
    std::istringstream iss("\tindented\nnul\0kept\n\x01"
                           "control\n\nlast"s);
    const std::vector<std::string> expected{ "\tindented", "nul\0kept"s, "\x01"
                                                                         "control",
        "", "last" };
    CHECK_EQ(read_converted_lines(iss), expected);
}

TEST_CASE("open_ofstream_to_append_lines adds a newline only when the file does not end with one")
{
    const test::TemporaryJsonFiles dir;
    const auto append = [&dir](std::string_view name, tl::optional<std::string_view> contents) {
        const auto path = dir.directory / name;
        if (contents) {
            dir.write_raw(name, *contents);
        }
        {
            auto ofs = open_ofstream_to_append_lines(path);
            REQUIRE_UNARY(ofs.is_open());
            ofs << "added";
        }
        return read_text_file(path);
    };

    CHECK_EQ(append("no-newline.txt", "last"), fmt::format("last{}added", text_newline));
    CHECK_EQ(append("newline.txt", "last\n"), "last\nadded");
    CHECK_EQ(append("crlf.txt", "last\r\n"), "last\r\nadded");
    CHECK_EQ(append("empty.txt", ""), "added");
    CHECK_EQ(append("new.txt", tl::nullopt), "added");
}

TEST_CASE("AppendRollback also removes the newline added by open_ofstream_to_append_lines")
{
    const test::TemporaryJsonFiles dir;
    const auto path = dir.directory / "no-newline.txt";
    dir.write_raw(path.filename(), "last");

    const AppendRollback rollback(path);
    {
        auto ofs = open_ofstream_to_append_lines(path);
        REQUIRE_UNARY(ofs.is_open());
        ofs << "half";
    }
    REQUIRE_EQ(read_text_file(path), fmt::format("last{}half", text_newline));

    rollback.rollback();
    CHECK_EQ(read_text_file(path), "last");
}

TEST_CASE("AppendRollback truncates the file to the size before the append")
{
    const test::TemporaryJsonFiles dir;
    const auto path = dir.directory / "append.txt";
    dir.write_raw(path.filename(), "old\n");

    const AppendRollback rollback(path);
    {
        auto ofs = open_ofstream(path, std::ios::app);
        REQUIRE_UNARY(ofs.is_open());
        ofs << "half";
    }
    REQUIRE_EQ(read_text_file(path), "old\nhalf");

    rollback.rollback();
    CHECK_EQ(read_text_file(path), "old\n");
}

TEST_CASE("AppendRollback removes the file created by the append")
{
    const test::TemporaryJsonFiles dir;
    const auto path = dir.directory / "new.txt";

    const AppendRollback rollback(path);
    {
        auto ofs = open_ofstream(path, std::ios::app);
        REQUIRE_UNARY(ofs.is_open());
        ofs << "half";
    }
    REQUIRE_UNARY(std::filesystem::exists(path));

    rollback.rollback();
    CHECK_UNARY_FALSE(std::filesystem::exists(path));
}

#ifndef _WIN32
TEST_CASE("AppendRollback removes the file created through a dangling symlink and keeps the symlink")
{
    const test::TemporaryJsonFiles dir;
    const auto target = dir.directory / "target.txt";
    const auto link = dir.directory / "link.txt";
    std::filesystem::create_symlink(target, link);

    const AppendRollback rollback(link);
    {
        auto ofs = open_ofstream(link, std::ios::app);
        REQUIRE_UNARY(ofs.is_open());
        ofs << "half";
    }
    REQUIRE_UNARY(std::filesystem::exists(target));

    rollback.rollback();
    CHECK_UNARY_FALSE(std::filesystem::exists(target));
    CHECK_UNARY(std::filesystem::is_symlink(std::filesystem::symlink_status(link)));
}
#endif

namespace {
/*!
 * @brief ディレクトリにあるファイルの数を数える
 * @param directory ディレクトリのパス
 * @return ファイルの数
 */
size_t count_files(const std::filesystem::path &directory)
{
    return static_cast<size_t>(std::ranges::distance(std::filesystem::directory_iterator(directory), std::filesystem::directory_iterator()));
}
}

TEST_CASE("write_back_lines replaces the contents of the file and leaves no temporary file")
{
    const test::TemporaryJsonFiles dir;
    const auto path = dir.directory / "pref.prf";
    dir.write_raw(path.filename(), "old\n");

    CHECK_EQ(write_back_lines(path, { "first", "second" }), WriteBackResult::SUCCESS);
    CHECK_EQ(read_text_file(path), fmt::format("first{0}second{0}", text_newline));
    CHECK_EQ(count_files(dir.directory), 1U);
}

TEST_CASE("write_back_lines does not write back to a read-only file")
{
    const test::TemporaryJsonFiles dir;
    const auto path = dir.directory / "pref.prf";
    dir.write_raw(path.filename(), "old\n");
    std::filesystem::permissions(path, std::filesystem::perms::owner_read);
    const auto restore_permissions = util::make_finalizer([&path] {
        // Windows では読み取り専用のファイルを消せないので、後片付けの前に戻す
        std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
    });
    if (std::ofstream(path, std::ios::app)) {
        // 権限を無視できる (root など) ときは、書き込めないファイルを作れない
        MESSAGE("skipped: the read-only file can be written");
        return;
    }

    // ディレクトリは書き込めるが、置き換えずに今までどおり失敗にする
    CHECK_EQ(write_back_lines(path, { "new" }), WriteBackResult::CANNOT_OPEN);
    CHECK_EQ(read_text_file(path), "old\n");
    CHECK_EQ(count_files(dir.directory), 1U);
}

#ifndef _WIN32
TEST_CASE("write_back_lines replaces the target of a symlink and keeps the symlink")
{
    const test::TemporaryJsonFiles dir;
    const auto target = dir.directory / "target.prf";
    const auto link = dir.directory / "link.prf";
    dir.write_raw(target.filename(), "old\n");
    std::filesystem::create_symlink(target, link);

    CHECK_EQ(write_back_lines(link, { "new" }), WriteBackResult::SUCCESS);
    CHECK_UNARY(std::filesystem::is_symlink(std::filesystem::symlink_status(link)));
    CHECK_EQ(read_text_file(target), "new\n");
}

TEST_CASE("write_back_lines does not use the name of a dangling symlink for the temporary file")
{
    const test::TemporaryJsonFiles dir;
    const auto path = dir.directory / "pref.prf";
    dir.write_raw(path.filename(), "old\n");
    auto temp_link = path;
    temp_link += ".tmp0";
    std::filesystem::create_symlink(dir.directory / "missing.prf", temp_link);

    CHECK_EQ(write_back_lines(path, { "new" }), WriteBackResult::SUCCESS);
    CHECK_UNARY_FALSE(std::filesystem::is_symlink(std::filesystem::symlink_status(path)));
    CHECK_EQ(read_text_file(path), "new\n");
    CHECK_UNARY_FALSE(std::filesystem::exists(dir.directory / "missing.prf"));
}

TEST_CASE("write_back_lines keeps the permissions of the file")
{
    const test::TemporaryJsonFiles dir;
    const auto path = dir.directory / "pref.prf";
    dir.write_raw(path.filename(), "old\n");
    constexpr auto perms = std::filesystem::perms::owner_read | std::filesystem::perms::owner_write | std::filesystem::perms::group_read;
    std::filesystem::permissions(path, perms);

    CHECK_EQ(write_back_lines(path, { "new" }), WriteBackResult::SUCCESS);
    CHECK_EQ(std::filesystem::status(path).permissions(), perms);
}
#endif
