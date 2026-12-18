/*!
 * @file test-x11-settings.cpp
 * @date 2026/12/19
 * @author Habu
 * @brief X11 版のウィンドウの設定 (x11.json) の読み書きと重ね合わせのテスト
 * @details X には依存しない。Windows 版では使わないので、Unix 系だけで実行する。
 */

#ifndef _WIN32

#include "main-unix/x11-settings.h"
#include "term/gameterm.h"
#include "test/temporary-json-files.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <unistd.h>

namespace {
/*!
 * @brief 決まった環境変数だけを返す関数を作る
 * @param values 環境変数の名前と値
 * @return 環境変数を読む関数
 */
X11EnvironmentLookup make_lookup(std::map<std::string, std::string, std::less<>> values)
{
    return [values = std::move(values)](std::string_view name) -> tl::optional<std::string> {
        if (const auto it = values.find(name); it != values.end()) {
            return it->second;
        }

        return tl::nullopt;
    };
}
}

TEST_CASE("X11 settings file reads every field")
{
    const auto settings = X11SettingsFile::parse(R"({
        "version": 1,
        "term_count": 4,
        "terms": [
            { "truetype_font": "monospace-20", "bitmap_font": "10x20", "cols": 100, "rows": 30, "x": 10, "y": 20, "inner_border_x": 2, "inner_border_y": 3 },
            { "rows": 12, "visible": false }
        ]
    })");
    REQUIRE_UNARY(settings.has_value());
    CHECK_EQ(settings->term_count, tl::make_optional(4));
    const auto &main = settings->terms[0];
    CHECK_EQ(main.truetype_font, tl::make_optional<std::string>("monospace-20"));
    CHECK_EQ(main.bitmap_font, tl::make_optional<std::string>("10x20"));
    CHECK_EQ(main.cols, tl::make_optional(100));
    CHECK_EQ(main.rows, tl::make_optional(30));
    CHECK_EQ(main.x, tl::make_optional(10));
    CHECK_EQ(main.y, tl::make_optional(20));
    CHECK_EQ(main.inner_border_x, tl::make_optional(2));
    CHECK_EQ(main.inner_border_y, tl::make_optional(3));
    CHECK_EQ(settings->terms[1].rows, tl::make_optional(12));
    CHECK_EQ(settings->terms[1].visible, tl::make_optional(false));
    CHECK_UNARY_FALSE(main.visible.has_value());
    CHECK_UNARY_FALSE(settings->terms[1].cols.has_value());
    CHECK_UNARY_FALSE(settings->terms[2].rows.has_value());
}

TEST_CASE("X11 settings file ignores fields of a wrong type or out of range")
{
    const auto settings = X11SettingsFile::parse(R"({
        "term_count": 9,
        "terms": [
            { "truetype_font": "", "bitmap_font": 10, "cols": 0, "rows": 257, "x": -1, "y": 1.5, "inner_border_x": 0, "inner_border_y": "2" },
            "not an object"
        ]
    })");
    REQUIRE_UNARY(settings.has_value());
    CHECK_UNARY_FALSE(settings->term_count.has_value());
    const auto &main = settings->terms[0];
    CHECK_UNARY_FALSE(main.truetype_font.has_value());
    CHECK_UNARY_FALSE(main.bitmap_font.has_value());
    CHECK_UNARY_FALSE(main.cols.has_value());
    CHECK_UNARY_FALSE(main.rows.has_value());
    CHECK_UNARY_FALSE(main.x.has_value());
    CHECK_UNARY_FALSE(main.y.has_value());
    CHECK_UNARY_FALSE(main.inner_border_x.has_value());
    CHECK_UNARY_FALSE(main.inner_border_y.has_value());
}

TEST_CASE("X11 settings file reads the largest size a sub window can have")
{
    const auto settings = X11SettingsFile::parse(R"({ "terms": [{ "cols": 256, "rows": 256 }] })");
    REQUIRE_UNARY(settings.has_value());
    CHECK_EQ(settings->terms[0].cols, tl::make_optional(X11SettingsFile::MAX_TERM_LENGTH));
    CHECK_EQ(settings->terms[0].rows, tl::make_optional(X11SettingsFile::MAX_TERM_LENGTH));
}

TEST_CASE("X11 settings file reads at most the number of terminals")
{
    std::string text = R"({ "terms": [)";
    for (int i = 0; i <= MAX_TERM_DATA; i++) {
        text += (i == 0) ? "" : ",";
        text += R"({ "cols": )" + std::to_string(i + 1) + "}";
    }
    text += "]}";
    const auto settings = X11SettingsFile::parse(text);
    REQUIRE_UNARY(settings.has_value());
    CHECK_EQ(settings->terms[MAX_TERM_DATA - 1].cols, tl::make_optional(MAX_TERM_DATA));
}

TEST_CASE("X11 settings file reads blank text as empty settings")
{
    const auto settings = X11SettingsFile::parse(" \n");
    REQUIRE_UNARY(settings.has_value());
    CHECK_UNARY_FALSE(settings->term_count.has_value());
}

TEST_CASE("X11 settings file rejects text that is not a settings object")
{
    CHECK_UNARY_FALSE(X11SettingsFile::parse("{").has_value());
    CHECK_UNARY_FALSE(X11SettingsFile::parse("[]").has_value());
    CHECK_UNARY_FALSE(X11SettingsFile::parse(R"({ "version": 5 })").has_value());
    CHECK_UNARY_FALSE(X11SettingsFile::parse(R"({ "version": "1" })").has_value());
    CHECK_UNARY(X11SettingsFile::parse("{}").has_value());
}

TEST_CASE("X11 settings file writes what it reads")
{
    X11Settings settings;
    settings.use_truetype = false;
    settings.term_count = 2;
    settings.terms[0] = { .truetype_font = "monospace-24", .cols = 90, .rows = 30, .x = 0, .y = 5, .inner_border_x = 1, .inner_border_y = 1 };
    settings.terms[1] = { .bitmap_font = "8x16", .rows = 10, .visible = false, .use_common_font = false };
    settings.terms[2] = { .visible = true, .use_common_font = true };
    settings.common_font = { .truetype_font = "sans-12", .bitmap_font = "6x13" };
    const auto text = X11SettingsFile::dump(settings);
    CHECK_UNARY(text.ends_with('\n'));
    CHECK_EQ(text.find("\"cols\": 80"), std::string::npos);
    const auto read = X11SettingsFile::parse(text);
    REQUIRE_UNARY(read.has_value());
    CHECK_EQ(read->use_truetype, settings.use_truetype);
    CHECK_EQ(read->term_count, settings.term_count);
    CHECK_EQ(read->common_font.truetype_font, settings.common_font.truetype_font);
    CHECK_EQ(read->common_font.bitmap_font, settings.common_font.bitmap_font);
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        CAPTURE(i);
        const auto &expected = settings.terms[i];
        const auto &actual = read->terms[i];
        CHECK_EQ(actual.truetype_font, expected.truetype_font);
        CHECK_EQ(actual.bitmap_font, expected.bitmap_font);
        CHECK_EQ(actual.cols, expected.cols);
        CHECK_EQ(actual.rows, expected.rows);
        CHECK_EQ(actual.x, expected.x);
        CHECK_EQ(actual.y, expected.y);
        CHECK_EQ(actual.inner_border_x, expected.inner_border_x);
        CHECK_EQ(actual.inner_border_y, expected.inner_border_y);
        CHECK_EQ(actual.visible, expected.visible);
        CHECK_EQ(actual.use_common_font, expected.use_common_font);
    }
}

TEST_CASE("X11 settings file is empty settings when the file does not exist")
{
    const test::TemporaryJsonFiles files;
    const auto loaded = X11SettingsFile::load(files.directory / "x11.json");
    REQUIRE_UNARY(loaded.has_value());
    CHECK_UNARY_FALSE(loaded->term_count.has_value());
}

TEST_CASE("X11 settings file reports a path that is not a regular file")
{
    const test::TemporaryJsonFiles files;
    std::filesystem::create_directory(files.directory / "x11.json");
    CHECK_UNARY_FALSE(X11SettingsFile::load(files.directory / "x11.json").has_value());
}

TEST_CASE("X11 settings file reports a broken file")
{
    const test::TemporaryJsonFiles files;
    files.write_raw("x11.json", "{ broken");
    CHECK_UNARY_FALSE(X11SettingsFile::load(files.directory / "x11.json").has_value());
}

TEST_CASE("X11 settings file saves and loads the settings")
{
    const test::TemporaryJsonFiles files;
    const auto path = files.directory / "x11.json";
    files.write_raw("x11.json", "{}");
    X11Settings settings;
    settings.term_count = 3;
    settings.terms[2].x = 100;
    REQUIRE_UNARY(X11SettingsFile::save(path, settings));
    const auto loaded = X11SettingsFile::load(path);
    REQUIRE_UNARY(loaded.has_value());
    CHECK_EQ(loaded->term_count, tl::make_optional(3));
    CHECK_EQ(loaded->terms[2].x, tl::make_optional(100));
    CHECK_EQ(std::distance(std::filesystem::directory_iterator(files.directory), std::filesystem::directory_iterator()), 1);
}

TEST_CASE("X11 settings file writes through a symbolic link")
{
    const test::TemporaryJsonFiles files;
    files.write_raw("real/x11.json", "{}");
    const auto link_path = files.directory / "x11.json";
    std::filesystem::create_symlink(files.directory / "real" / "x11.json", link_path);
    X11Settings settings;
    settings.term_count = 2;
    REQUIRE_UNARY(X11SettingsFile::save(link_path, settings));
    CHECK_UNARY(std::filesystem::is_symlink(link_path));
    const auto loaded = X11SettingsFile::load(files.directory / "real" / "x11.json");
    REQUIRE_UNARY(loaded.has_value());
    CHECK_EQ(loaded->term_count, tl::make_optional(2));
}

TEST_CASE("X11 settings file fails to save into a missing directory")
{
    const test::TemporaryJsonFiles files;
    CHECK_UNARY_FALSE(X11SettingsFile::save(files.directory / "missing" / "x11.json", X11Settings{}));
}

TEST_CASE("X11 settings take the font from the numbered variable before the common one")
{
    const auto lookup = make_lookup({ { "ANGBAND_X11_FONT", "common" }, { "ANGBAND_X11_FONT_1", "numbered" } });
    const auto truetype = X11SettingsResolver::read_environment(lookup, true);
    CHECK_EQ(truetype.terms[0].truetype_font, tl::make_optional<std::string>("common"));
    CHECK_EQ(truetype.terms[1].truetype_font, tl::make_optional<std::string>("numbered"));
    CHECK_UNARY_FALSE(truetype.terms[1].bitmap_font.has_value());

    const auto bitmap = X11SettingsResolver::read_environment(lookup, false);
    CHECK_EQ(bitmap.terms[1].bitmap_font, tl::make_optional<std::string>("numbered"));
    CHECK_UNARY_FALSE(bitmap.terms[1].truetype_font.has_value());
}

TEST_CASE("X11 settings clamp a too large size in the environment")
{
    const auto lookup = make_lookup({ { "ANGBAND_X11_COLS_0", "300" }, { "ANGBAND_X11_ROWS_0", "0" }, { "ANGBAND_X11_IBOX_0", "300" }, { "ANGBAND_X11_WINDOW_1", "400,500" } });
    const auto settings = X11SettingsResolver::read_environment(lookup, true);
    CHECK_EQ(settings.terms[0].cols, tl::make_optional(X11SettingsFile::MAX_TERM_LENGTH));
    CHECK_UNARY_FALSE(settings.terms[0].rows.has_value());
    CHECK_EQ(settings.terms[0].inner_border_x, tl::make_optional(255));
    CHECK_EQ(settings.terms[1].cols, tl::make_optional(X11SettingsFile::MAX_TERM_LENGTH));
    CHECK_EQ(settings.terms[1].rows, tl::make_optional(X11SettingsFile::MAX_TERM_LENGTH));
}

TEST_CASE("X11 settings treat an empty font variable as not given")
{
    const auto lookup = make_lookup({ { "ANGBAND_X11_FONT", "" }, { "ANGBAND_X11_FONT_1", "" }, { "ANGBAND_X11_FONT_2", "numbered" } });
    const auto settings = X11SettingsResolver::read_environment(lookup, true);
    CHECK_UNARY_FALSE(settings.terms[0].truetype_font.has_value());
    CHECK_UNARY_FALSE(settings.terms[1].truetype_font.has_value());
    CHECK_EQ(settings.terms[2].truetype_font, tl::make_optional<std::string>("numbered"));
}

TEST_CASE("X11 settings read the window variables and let WINDOW win")
{
    const auto lookup = make_lookup({
        { "ANGBAND_X11_COLS_0", "100" },
        { "ANGBAND_X11_ROWS_0", "40" },
        { "ANGBAND_X11_AT_X_0", "5" },
        { "ANGBAND_X11_AT_Y_0", "-1" },
        { "ANGBAND_X11_IBOX_0", "2" },
        { "ANGBAND_X11_COLS_1", "50" },
        { "ANGBAND_X11_AT_X_1", "70" },
        { "ANGBAND_X11_WINDOW_1", "60, 20, 7, 8, 3, 4" },
        { "ANGBAND_X11_COLS_2", "50" },
        { "ANGBAND_X11_AT_X_2", "1" },
        { "ANGBAND_X11_AT_Y_2", "2" },
        { "ANGBAND_X11_WINDOW_2", "x,15,-1,-1" },
    });
    const auto settings = X11SettingsResolver::read_environment(lookup, true);
    const auto &main = settings.terms[0];
    CHECK_EQ(main.cols, tl::make_optional(100));
    CHECK_EQ(main.rows, tl::make_optional(40));
    CHECK_EQ(main.x, tl::make_optional(5));
    CHECK_UNARY_FALSE(main.y.has_value());
    CHECK_EQ(main.inner_border_x, tl::make_optional(2));
    CHECK_UNARY_FALSE(main.inner_border_y.has_value());

    const auto &sub = settings.terms[1];
    CHECK_EQ(sub.cols, tl::make_optional(60));
    CHECK_EQ(sub.rows, tl::make_optional(20));
    CHECK_EQ(sub.x, tl::make_optional(7));
    CHECK_EQ(sub.y, tl::make_optional(8));
    CHECK_EQ(sub.inner_border_x, tl::make_optional(3));
    CHECK_EQ(sub.inner_border_y, tl::make_optional(4));

    CHECK_UNARY_FALSE(settings.terms[2].cols.has_value());
    CHECK_EQ(settings.terms[2].rows, tl::make_optional(15));
    CHECK_UNARY_FALSE(settings.terms[2].x.has_value());
    CHECK_UNARY_FALSE(settings.terms[2].y.has_value());
}

TEST_CASE("X11 settings overlay takes the upper value when it is present")
{
    X11Settings lower;
    lower.term_count = 3;
    lower.terms[0] = { .truetype_font = "lower", .cols = 90, .x = 1, .y = 2 };
    X11Settings upper;
    upper.terms[0] = { .truetype_font = "upper", .y = 9 };
    const auto settings = X11SettingsResolver::overlay(lower, upper);
    CHECK_EQ(settings.term_count, tl::make_optional(3));
    CHECK_EQ(settings.terms[0].truetype_font, tl::make_optional<std::string>("upper"));
    CHECK_EQ(settings.terms[0].cols, tl::make_optional(90));
    CHECK_UNARY_FALSE(settings.terms[0].x.has_value());
    CHECK_EQ(settings.terms[0].y, tl::make_optional(9));
}

TEST_CASE("X11 settings overlay takes the position as a pair")
{
    X11Settings lower;
    lower.terms[0] = { .x = 1, .y = 2 };
    lower.terms[1] = { .x = 3, .y = 4 };
    X11Settings upper;
    upper.terms[1] = { .x = 5, .y = 6 };
    const auto settings = X11SettingsResolver::overlay(lower, upper);
    CHECK_EQ(settings.terms[0].x, tl::make_optional(1));
    CHECK_EQ(settings.terms[0].y, tl::make_optional(2));
    CHECK_EQ(settings.terms[1].x, tl::make_optional(5));
    CHECK_EQ(settings.terms[1].y, tl::make_optional(6));
}

TEST_CASE("X11 settings file reads the font type")
{
    CHECK_EQ(X11SettingsFile::parse(R"({ "font_type": "truetype" })")->use_truetype, tl::make_optional(true));
    CHECK_EQ(X11SettingsFile::parse(R"({ "font_type": "bitmap" })")->use_truetype, tl::make_optional(false));
    CHECK_UNARY_FALSE(X11SettingsFile::parse(R"({ "font_type": "xft" })")->use_truetype.has_value());
    CHECK_UNARY_FALSE(X11SettingsFile::parse(R"({ "font_type": true })")->use_truetype.has_value());
    CHECK_UNARY_FALSE(X11SettingsFile::parse("{}")->use_truetype.has_value());
}

TEST_CASE("X11 settings file writes the font type only when it is given")
{
    X11Settings settings;
    CHECK_EQ(X11SettingsFile::dump(settings).find("font_type"), std::string::npos);
    settings.use_truetype = true;
    CHECK_NE(X11SettingsFile::dump(settings).find(R"("font_type": "truetype")"), std::string::npos);
}

TEST_CASE("X11 settings find a font given by an environment variable")
{
    CHECK_UNARY_FALSE(X11SettingsResolver::has_environment_font(make_lookup({})));
    CHECK_UNARY_FALSE(X11SettingsResolver::has_environment_font(make_lookup({ { "ANGBAND_X11_FONT", "" }, { "ANGBAND_X11_ROWS_0", "30" } })));
    CHECK_UNARY(X11SettingsResolver::has_environment_font(make_lookup({ { "ANGBAND_X11_FONT", "monospace" } })));
    CHECK_UNARY(X11SettingsResolver::has_environment_font(make_lookup({ { "ANGBAND_X11_FONT_7", "8x16" } })));
}

TEST_CASE("X11 settings take the font type from the command line, then the file unless a font variable is given")
{
    X11Settings file_bitmap;
    file_bitmap.use_truetype = false;
    X11Settings command_line_truetype;
    command_line_truetype.use_truetype = true;
    const X11Settings none;
    CHECK_UNARY(X11SettingsResolver::resolve_use_truetype(file_bitmap, command_line_truetype, true, false));
    CHECK_UNARY_FALSE(X11SettingsResolver::resolve_use_truetype(file_bitmap, none, false, true));
    CHECK_UNARY(X11SettingsResolver::resolve_use_truetype(file_bitmap, none, true, true));
    CHECK_UNARY(X11SettingsResolver::resolve_use_truetype(none, none, false, true));
}

TEST_CASE("X11 settings overlay takes the font type from the upper layer")
{
    X11Settings lower;
    lower.use_truetype = true;
    X11Settings upper;
    CHECK_EQ(X11SettingsResolver::overlay(lower, upper).use_truetype, tl::make_optional(true));
    upper.use_truetype = false;
    CHECK_EQ(X11SettingsResolver::overlay(lower, upper).use_truetype, tl::make_optional(false));
}

TEST_CASE("X11 settings file reads a file of the first version")
{
    const auto settings = X11SettingsFile::parse(R"({ "version": 1, "term_count": 2 })");
    REQUIRE_UNARY(settings.has_value());
    CHECK_EQ(settings->term_count, tl::make_optional(2));
}

TEST_CASE("X11 settings file ignores a visibility that is not a boolean")
{
    const auto settings = X11SettingsFile::parse(R"({ "terms": [ {}, { "visible": 1 }, { "visible": "false" } ] })");
    REQUIRE_UNARY(settings.has_value());
    CHECK_UNARY_FALSE(settings->terms[1].visible.has_value());
    CHECK_UNARY_FALSE(settings->terms[2].visible.has_value());
}

TEST_CASE("X11 settings overlay takes the visibility from the lower layer unless the upper one gives the terminal count")
{
    X11Settings lower;
    lower.terms[1].visible = false;
    lower.terms[5].visible = true;
    X11Settings upper;
    upper.terms[2].visible = false;
    const auto kept = X11SettingsResolver::overlay(lower, upper);
    CHECK_EQ(kept.terms[1].visible, tl::make_optional(false));
    CHECK_EQ(kept.terms[2].visible, tl::make_optional(false));
    CHECK_EQ(kept.terms[5].visible, tl::make_optional(true));

    X11Settings command_line;
    command_line.term_count = 2;
    const auto replaced = X11SettingsResolver::overlay(lower, command_line);
    CHECK_EQ(replaced.term_count, tl::make_optional(2));
    CHECK_UNARY_FALSE(replaced.terms[1].visible.has_value());
    CHECK_UNARY_FALSE(replaced.terms[5].visible.has_value());
}

TEST_CASE("X11 settings visibility shows the first terminals when nothing is given")
{
    const auto visible = X11SettingsResolver::visibility(X11Settings{}, 3);
    for (int i = 0; i < MAX_TERM_DATA; i++) {
        CAPTURE(i);
        CHECK_EQ(visible[i], i < 3);
    }
}

TEST_CASE("X11 settings visibility follows the terminal count and then each terminal")
{
    X11Settings settings;
    settings.term_count = 2;
    settings.terms[0].visible = false;
    settings.terms[1].visible = false;
    settings.terms[6].visible = true;
    const auto visible = X11SettingsResolver::visibility(settings, 3);
    CHECK_UNARY(visible[0]);
    CHECK_UNARY_FALSE(visible[1]);
    CHECK_UNARY_FALSE(visible[2]);
    CHECK_UNARY(visible[6]);
    CHECK_UNARY_FALSE(visible[7]);
}

TEST_CASE("X11 settings file does not replace a read-only file")
{
    const test::TemporaryJsonFiles files;
    files.write_raw("x11.json", "{}");
    const auto path = files.directory / "x11.json";
    std::filesystem::permissions(path, std::filesystem::perms::owner_read);
    X11Settings settings;
    settings.term_count = 2;
    CHECK_UNARY(X11SettingsFile::save(path, settings));
    std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
    const auto loaded = X11SettingsFile::load(path);
    REQUIRE_UNARY(loaded.has_value());
    CHECK_UNARY_FALSE(loaded->term_count.has_value());
}

TEST_CASE("X11 settings file writes the target of a dangling symbolic link")
{
    const test::TemporaryJsonFiles files;
    std::filesystem::create_directory(files.directory / "real");
    const auto link_path = files.directory / "x11.json";
    std::filesystem::create_symlink(std::filesystem::path("real") / "x11.json", link_path);
    REQUIRE_UNARY(X11SettingsFile::save(link_path, X11Settings{}));
    CHECK_UNARY(std::filesystem::is_symlink(link_path));
    CHECK_UNARY(std::filesystem::is_regular_file(files.directory / "real" / "x11.json"));
}

TEST_CASE("X11 settings file does not follow a symbolic link at the temporary file name")
{
    const test::TemporaryJsonFiles files;
    files.write_raw("victim.txt", "keep");
    const auto path = files.directory / "x11.json";
    auto temp_path = path;
    temp_path += fmt::format(".{}.tmp", getpid());
    std::filesystem::create_symlink(files.directory / "victim.txt", temp_path);
    REQUIRE_UNARY(X11SettingsFile::save(path, X11Settings{}));
    std::ifstream ifs(files.directory / "victim.txt");
    const std::string victim(std::istreambuf_iterator<char>(ifs), {});
    CHECK_EQ(victim, "keep");
    CHECK_UNARY(std::filesystem::is_regular_file(std::filesystem::symlink_status(path)));
}

TEST_CASE("X11 settings file keeps the mode of the file it replaces")
{
    const test::TemporaryJsonFiles files;
    files.write_raw("x11.json", "{}");
    const auto path = files.directory / "x11.json";
    std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
    REQUIRE_UNARY(X11SettingsFile::save(path, X11Settings{}));
    CHECK_EQ(std::filesystem::status(path).permissions(), std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
}

TEST_CASE("X11 settings layout fills the defaults and keeps the main window large enough")
{
    const auto main = X11SettingsResolver::layout({ .cols = 40, .rows = 100 }, true);
    CHECK_EQ(main.cols, MAIN_TERM_MIN_COLS);
    CHECK_EQ(main.rows, 100);
    CHECK_UNARY_FALSE(main.x.has_value());
    CHECK_EQ(main.inner_border_x, 1);
    CHECK_EQ(X11SettingsResolver::layout({ .cols = 256 }, true).cols, X11SettingsFile::MAX_MAIN_TERM_LENGTH);
    CHECK_EQ(X11SettingsResolver::layout({ .cols = 256 }, false).cols, 256);
    CHECK_EQ(main.inner_border_y, 1);

    const auto sub = X11SettingsResolver::layout({ .cols = 40, .x = 3, .y = 4, .inner_border_y = 2 }, false);
    CHECK_EQ(sub.cols, 40);
    CHECK_EQ(sub.rows, TERM_DEFAULT_ROWS);
    CHECK_EQ(sub.x, tl::make_optional(3));
    CHECK_EQ(sub.y, tl::make_optional(4));
    CHECK_EQ(sub.inner_border_y, 2);
}

TEST_CASE("X11 settings file reads the common font and writes it only when it is given")
{
    const auto read = X11SettingsFile::parse(R"({ "common_font": { "truetype_font": "sans-12", "bitmap_font": 1 }, "terms": [ { "use_common_font": "yes" }, { "use_common_font": true } ] })");
    REQUIRE_UNARY(read.has_value());
    CHECK_EQ(read->common_font.truetype_font, tl::make_optional<std::string>("sans-12"));
    CHECK_UNARY_FALSE(read->common_font.bitmap_font.has_value());
    CHECK_UNARY_FALSE(read->terms[0].use_common_font.has_value());
    CHECK_EQ(read->terms[1].use_common_font, tl::make_optional(true));
    CHECK_EQ(X11SettingsFile::dump(X11Settings{}).find("common_font"), std::string::npos);
}

TEST_CASE("X11 settings overlay takes the common font from the upper layer")
{
    X11Settings lower;
    lower.common_font = { .truetype_font = "sans-12", .bitmap_font = "6x13" };
    lower.terms[1].use_common_font = true;
    X11Settings upper;
    upper.common_font.bitmap_font = "8x16";
    upper.terms[1].use_common_font = false;
    const auto overlaid = X11SettingsResolver::overlay(lower, upper);
    CHECK_EQ(overlaid.common_font.truetype_font, tl::make_optional<std::string>("sans-12"));
    CHECK_EQ(overlaid.common_font.bitmap_font, tl::make_optional<std::string>("8x16"));
    CHECK_EQ(overlaid.terms[1].use_common_font, tl::make_optional(false));
}

TEST_CASE("X11 settings decide which terminals use the common font")
{
    const X11TermSettings none;
    const X11TermSettings own_font{ .bitmap_font = "8x16" };
    const X11TermSettings uses_common{ .truetype_font = "sans-12", .use_common_font = true };
    const X11TermSettings not_common{ .use_common_font = false };
    CHECK_UNARY(X11SettingsResolver::uses_common_font(none, none, false));
    CHECK_UNARY_FALSE(X11SettingsResolver::uses_common_font(none, none, true));
    CHECK_UNARY_FALSE(X11SettingsResolver::uses_common_font(own_font, none, false));
    CHECK_UNARY(X11SettingsResolver::uses_common_font(uses_common, none, true));
    CHECK_UNARY_FALSE(X11SettingsResolver::uses_common_font(not_common, none, false));
    CHECK_UNARY_FALSE(X11SettingsResolver::uses_common_font(uses_common, own_font, false));
}

TEST_CASE("X11 settings file reads the tiles and the sound")
{
    const auto settings = X11SettingsFile::parse(R"({ "graphics": "16x16", "bigtile": true, "double_map_size": false, "sound": true, "music": false })");
    REQUIRE_UNARY(settings.has_value());
    CHECK_EQ(settings->graphics, tl::make_optional(X11Graphics::ADAM_BOLT));
    CHECK_EQ(settings->bigtile, tl::make_optional(true));
    CHECK_EQ(settings->double_map_size, tl::make_optional(false));
    CHECK_EQ(settings->sound, tl::make_optional(true));
    CHECK_EQ(settings->music, tl::make_optional(false));
    CHECK_EQ(X11SettingsFile::parse(R"({ "graphics": "none" })")->graphics, tl::make_optional(X11Graphics::NONE));
    CHECK_EQ(X11SettingsFile::parse(R"({ "graphics": "8x8" })")->graphics, tl::make_optional(X11Graphics::ORIGINAL));
    CHECK_EQ(X11SettingsFile::parse(R"({ "graphics": "original32" })")->graphics, tl::make_optional(X11Graphics::ORIGINAL_TERRAIN));
}

TEST_CASE("X11 settings file ignores tiles and sound of a wrong type or an unknown name")
{
    const auto settings = X11SettingsFile::parse(R"({ "graphics": "32x32", "bigtile": 1, "double_map_size": "true", "sound": null, "music": [] })");
    REQUIRE_UNARY(settings.has_value());
    CHECK_UNARY_FALSE(settings->graphics.has_value());
    CHECK_UNARY_FALSE(settings->bigtile.has_value());
    CHECK_UNARY_FALSE(settings->double_map_size.has_value());
    CHECK_UNARY_FALSE(settings->sound.has_value());
    CHECK_UNARY_FALSE(settings->music.has_value());
    CHECK_UNARY_FALSE(X11SettingsFile::parse(R"({ "graphics": 1 })")->graphics.has_value());
}

TEST_CASE("X11 settings file writes the tiles and the sound only when they are given")
{
    X11Settings settings;
    const auto empty = X11SettingsFile::dump(settings);
    CHECK_EQ(empty.find("graphics"), std::string::npos);
    CHECK_EQ(empty.find("bigtile"), std::string::npos);
    CHECK_EQ(empty.find("sound"), std::string::npos);
    for (const auto graphics : { X11Graphics::NONE, X11Graphics::ORIGINAL, X11Graphics::ADAM_BOLT, X11Graphics::ORIGINAL_TERRAIN }) {
        CAPTURE(static_cast<int>(graphics));
        settings.graphics = graphics;
        settings.bigtile = true;
        settings.double_map_size = true;
        settings.sound = false;
        settings.music = true;
        const auto read = X11SettingsFile::parse(X11SettingsFile::dump(settings));
        REQUIRE_UNARY(read.has_value());
        CHECK_EQ(read->graphics, settings.graphics);
        CHECK_EQ(read->bigtile, settings.bigtile);
        CHECK_EQ(read->double_map_size, settings.double_map_size);
        CHECK_EQ(read->sound, settings.sound);
        CHECK_EQ(read->music, settings.music);
    }
}

TEST_CASE("X11 settings overlay takes the tiles and the sound from the upper layer")
{
    X11Settings lower;
    lower.graphics = X11Graphics::ADAM_BOLT;
    lower.bigtile = true;
    lower.double_map_size = true;
    lower.sound = true;
    lower.music = true;
    X11Settings upper;
    upper.graphics = X11Graphics::ORIGINAL;
    upper.sound = false;
    const auto settings = X11SettingsResolver::overlay(lower, upper);
    CHECK_EQ(settings.graphics, tl::make_optional(X11Graphics::ORIGINAL));
    CHECK_EQ(settings.bigtile, tl::make_optional(true));
    CHECK_EQ(settings.double_map_size, tl::make_optional(true));
    CHECK_EQ(settings.sound, tl::make_optional(false));
    CHECK_EQ(settings.music, tl::make_optional(true));
}

#endif
