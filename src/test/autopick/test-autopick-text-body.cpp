/*!
 * @file test-autopick-text-body.cpp
 * @brief 自動拾いエディタのテキスト本体のテスト
 */

#include "autopick/autopick-text-body.h"

#include "autopick/autopick-commands-table.h"
#include "autopick/autopick-dirty-flags.h"
#include "autopick/autopick-methods-table.h"
#include "autopick/autopick-util.h"
#include "io/input-key-acceptor.h"
#include "test/string-helpers.h"

#include <doctest/doctest.h>

#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace test;

namespace {

//! 先頭から lines の行数だけ文字列を埋めた AutopickTextBody を作る.
AutopickTextBody make_text_body(std::initializer_list<std::string> lines)
{
    AutopickTextBody atb(0, 0);
    atb.set_lines(lines);

    return atb;
}

/*!
 * @brief 1行だけを持ち、カーソルがその行にあるエディタの状態を作る
 * @param line 行の内容
 * @param cx カーソルの位置 (バイト)
 * @return エディタの状態
 */
AutopickTextBody make_text_body_with_line(std::string_view line, int cx)
{
    auto atb = make_text_body({ std::string(line) });
    atb.cx = cx;
    return atb;
}

#ifdef JP
//! 行末に多バイト文字の先頭バイトだけが残った行
const std::string LINE_WITH_LONE_LEAD_BYTE = cat("ab", KANJI_KAN.substr(0, 1));
#endif

}

TEST_CASE("adjust_cursor_column clamps the mark column by the line the mark is on")
{
    auto atb = make_text_body({ "aaaaaaaa", "aa" });
    atb.cx = 8;
    atb.marks.set(AutopickMark::MARK);
    atb.my = 1;
    atb.mx = 5;

    atb.adjust_cursor_column();

    CHECK_EQ(atb.mx, 2);
    CHECK_EQ(atb.cx, 8);
}

TEST_CASE("adjust_cursor_column does not touch the mark column when nothing is marked")
{
    auto atb = make_text_body({ "aaaa" });
    atb.my = 5;
    atb.mx = 10;

    atb.adjust_cursor_column();

    CHECK_EQ(atb.mx, 10);
}

TEST_CASE("adjust_cursor_column keeps the mark column within the line shortened by toggling the command letter")
{
    // 行末にマークを置いたまま、破壊の指定を外して行を短くする
    auto atb = make_text_body({ "!aaaa" });
    atb.cx = 5;
    atb.marks.set(AutopickMark::MARK);
    atb.mx = 5;
    atb.toggle_command_letter(AutopickMethod::AUTOPICK);
    REQUIRE_EQ(atb.lines[0].line, "aaaa");

    atb.adjust_cursor_column();

    CHECK_EQ(atb.mx, 4);
    CHECK_EQ(atb.cx, 4);
}

TEST_CASE("adjust_cursor_column puts the cursor at the recorded column within the line")
{
    auto atb = make_text_body({ "aaaaaa" });

    atb.rec_cx = 3;
    atb.adjust_cursor_column();
    CHECK_EQ(atb.cx, 3);

    atb.rec_cx = 10;
    atb.adjust_cursor_column();
    CHECK_EQ(atb.cx, 6);
}

TEST_CASE("update_cursor_column_record keeps the widest column while moving up and down")
{
    auto atb = make_text_body({ "aaaaaa" });

    atb.update_cursor_column_record(EditorCommandId::UP, 0, 4);
    CHECK_EQ(atb.rec_cx, 4);
    atb.update_cursor_column_record(EditorCommandId::DOWN, 0, 2);
    CHECK_EQ(atb.rec_cx, 4);
    atb.update_cursor_column_record(EditorCommandId::LEFT, 0, 4);
    CHECK_EQ(atb.rec_cx, 0);
}

TEST_CASE("update_cursor_column_record records the column after the command when the command moves the cursor")
{
    auto atb = make_text_body({ "aaaaaa" });

    // BOTTOM はカーソルを行頭へ移すので、移す前の桁は覚えない
    atb.cx = 0;
    atb.update_cursor_column_record(EditorCommandId::BOTTOM, 4, 4);
    CHECK_EQ(atb.rec_cx, 0);
}

TEST_CASE("add_empty_line appends an empty line")
{
    auto atb = make_text_body({ "a" });

    CHECK_UNARY(atb.add_empty_line());
    REQUIRE_EQ(atb.lines.size(), 2);
    CHECK_UNARY(atb.lines[1].line.empty());
    CHECK_NE((atb.dirty_flags & DIRTY_EXPRESSION), 0);
    CHECK_UNARY(atb.changed);
}

TEST_CASE("add_empty_line appends an empty line to many lines")
{
    // 以前の行数の上限 (5998 行) を超える行数
    constexpr auto many_lines = 7000;
    AutopickTextBody atb(0, 0);
    atb.set_lines(std::vector<std::string>(many_lines, "a"));

    CHECK_UNARY(atb.add_empty_line());
    REQUIRE_EQ(atb.lines.size(), many_lines + 1);
    CHECK_UNARY(atb.lines[many_lines].line.empty());
}

TEST_CASE("add_empty_line does not append a line when the last line is empty")
{
    auto atb = make_text_body({ "" });

    CHECK_UNARY_FALSE(atb.add_empty_line());
    CHECK_EQ(atb.lines.size(), 1);
    CHECK_UNARY_FALSE(atb.changed);
}

TEST_CASE("is_inside_multibyte_char is false for single-byte characters")
{
    for (auto pos = 0; pos <= 3; pos++) {
        CAPTURE(pos);
        CHECK_UNARY_FALSE(AutopickTextBody::is_inside_multibyte_char("abc", pos));
    }
}

TEST_CASE("insert_return_code splits the line at the cursor")
{
    auto atb = make_text_body_with_line("abcd", 2);

    atb.insert_return_code();
    CHECK_EQ(atb.lines[0].line, "ab");
    REQUIRE_EQ(atb.lines.size(), 2);
    CHECK_EQ(atb.lines[1].line, "cd");
}

TEST_CASE("insert_return_code shifts the following lines down")
{
    AutopickTextBody atb(1, 1);
    atb.set_lines({ "ab", "cd", "ef" });

    atb.insert_return_code();
    CHECK_EQ(atb.get_entry_lines(), (std::vector<std::string>{ "ab", "c", "d", "ef" }));
}

TEST_CASE("insert_return_code splits the last line of many lines")
{
    // 以前の行数の上限 (5998 行) を超える行数
    constexpr auto many_lines = 7000;
    std::vector<std::string> lines(many_lines - 1, "a");
    lines.push_back("bc");
    AutopickTextBody atb(1, many_lines - 1);
    atb.set_lines(lines);

    atb.insert_return_code();
    lines.back() = "b";
    lines.push_back("c");
    CHECK_EQ(atb.get_entry_lines(), lines);
}

TEST_CASE("kill_line_segment removes a whole line and shifts the following lines up")
{
    AutopickTextBody atb(0, 0);
    atb.set_lines({ "ab", "cd", "ef" });

    atb.kill_line_segment(1, 0, 2, true);
    CHECK_EQ(atb.get_entry_lines(), (std::vector<std::string>{ "ab", "ef" }));
}

TEST_CASE("kill_line_segment empties the last line instead of removing it")
{
    AutopickTextBody atb(0, 0);
    atb.set_lines({ "ab", "cd" });

    atb.kill_line_segment(1, 0, 2, true);
    CHECK_EQ(atb.get_entry_lines(), (std::vector<std::string>{ "ab", "" }));
}

TEST_CASE("set_lines replaces all the lines")
{
    auto atb = make_text_body({ "aa", "bb", "cc" });

    atb.set_lines({ "dd" });
    CHECK_EQ(atb.get_entry_lines(), std::vector<std::string>{ "dd" });
}

TEST_CASE("set_lines keeps an empty line when no lines are given")
{
    auto atb = make_text_body({ "aa", "bb" });

    atb.set_lines({});
    CHECK_EQ(atb.get_entry_lines(), std::vector<std::string>{ "" });
}

TEST_CASE("analyze_move_key returns NONE for a key that is not a special key")
{
    auto atb = make_text_body({ "abcd" });
    atb.marks.set(AutopickMark::MARK);

    CHECK_EQ(atb.analyze_move_key('a'), EditorCommandId::NONE);
    CHECK_UNARY(atb.marks.has(AutopickMark::MARK));
    CHECK_EQ(atb.dirty_flags, 0);
}

TEST_CASE("analyze_move_key returns NONE for an unknown special key")
{
    auto atb = make_text_body({ "abcd" });

    CHECK_EQ(atb.analyze_move_key(SKEY_MASK), EditorCommandId::NONE);
    CHECK_UNARY(atb.marks.none());
}

TEST_CASE("analyze_move_key maps cursor keys to movement commands")
{
    auto atb = make_text_body({ "abcd" });
    const std::pair<uint32_t, EditorCommandId> keys[] = {
        { SKEY_DOWN, EditorCommandId::DOWN },
        { SKEY_LEFT, EditorCommandId::LEFT },
        { SKEY_RIGHT, EditorCommandId::RIGHT },
        { SKEY_UP, EditorCommandId::UP },
        { SKEY_PGUP, EditorCommandId::PGUP },
        { SKEY_PGDOWN, EditorCommandId::PGDOWN },
        { SKEY_HOME, EditorCommandId::BOL },
        { SKEY_HOME | SKEY_MOD_CONTROL, EditorCommandId::TOP },
        { SKEY_END, EditorCommandId::EOL },
        { SKEY_END | SKEY_MOD_CONTROL, EditorCommandId::BOTTOM },
    };
    for (const auto &[skey, com_id] : keys) {
        CAPTURE(skey);
        CHECK_EQ(atb.analyze_move_key(skey), com_id);
    }

    CHECK_UNARY(atb.marks.none());
    CHECK_EQ(atb.dirty_flags, 0);
}

TEST_CASE("analyze_move_key clears a selection started with Shift")
{
    auto atb = make_text_body({ "abcd" });
    atb.marks.set(AutopickMark::MARK);
    atb.marks.set(AutopickMark::BY_SHIFT);
    atb.my = 0;
    atb.mx = 2;

    CHECK_EQ(atb.analyze_move_key(SKEY_LEFT), EditorCommandId::LEFT);
    CHECK_UNARY(atb.marks.none());
    CHECK_NE((atb.dirty_flags & DIRTY_ALL), 0);
    CHECK_EQ(atb.my, 0);
    CHECK_EQ(atb.mx, 2);
}

TEST_CASE("analyze_move_key keeps a selection that was not started with Shift")
{
    auto atb = make_text_body({ "abcd" });
    atb.marks.set(AutopickMark::MARK);

    CHECK_EQ(atb.analyze_move_key(SKEY_LEFT), EditorCommandId::LEFT);
    CHECK_UNARY(atb.marks.has(AutopickMark::MARK));
    CHECK_UNARY(atb.marks.has_not(AutopickMark::BY_SHIFT));
    CHECK_EQ(atb.dirty_flags, 0);
}

TEST_CASE("analyze_move_key starts a selection from the cursor when Shift is held")
{
    auto atb = make_text_body_with_line("ab", 10);

    CHECK_EQ(atb.analyze_move_key(SKEY_DOWN | SKEY_MOD_SHIFT), EditorCommandId::DOWN);
    CHECK_UNARY(atb.marks.has(AutopickMark::MARK));
    CHECK_UNARY(atb.marks.has(AutopickMark::BY_SHIFT));
    CHECK_EQ(atb.my, 0);
    CHECK_EQ(atb.mx, 2);
    CHECK_EQ(atb.cx, 10);
    CHECK_NE((atb.dirty_flags & DIRTY_ALL), 0);
}

TEST_CASE("analyze_move_key records the current line when a horizontal Shift move starts a selection")
{
    auto atb = make_text_body_with_line("abcd", 1);

    CHECK_EQ(atb.analyze_move_key(SKEY_RIGHT | SKEY_MOD_SHIFT), EditorCommandId::RIGHT);
    CHECK_EQ(atb.dirty_line, 0);
    CHECK_EQ((atb.dirty_flags & DIRTY_ALL), 0);
    CHECK_EQ(atb.mx, 1);
}

TEST_CASE("analyze_move_key does not move the mark origin when a selection already exists")
{
    auto atb = make_text_body_with_line("abcd", 3);
    atb.marks.set(AutopickMark::MARK);
    atb.my = 0;
    atb.mx = 1;

    CHECK_EQ(atb.analyze_move_key(SKEY_RIGHT | SKEY_MOD_SHIFT), EditorCommandId::RIGHT);
    CHECK_EQ(atb.my, 0);
    CHECK_EQ(atb.mx, 1);
    CHECK_EQ(atb.dirty_flags, 0);
    CHECK_EQ(atb.dirty_line, -1);
}

#ifdef JP
TEST_CASE("is_inside_multibyte_char detects a trailing byte of a multibyte character")
{
    const auto line = cat(KANJI_KAN, "a");

    CHECK_UNARY_FALSE(AutopickTextBody::is_inside_multibyte_char(line, 0));
    CHECK_UNARY(AutopickTextBody::is_inside_multibyte_char(line, 1));
    CHECK_UNARY_FALSE(AutopickTextBody::is_inside_multibyte_char(line, static_cast<int>(KANJI_KAN.length())));
}

TEST_CASE("is_inside_multibyte_char does not treat the end of a line after a lone lead byte as inside a character")
{
    CHECK_UNARY_FALSE(AutopickTextBody::is_inside_multibyte_char(LINE_WITH_LONE_LEAD_BYTE, 3));
}

TEST_CASE("is_cursor_inside_multibyte_char checks the cursor position on the cursor line")
{
    const auto line = cat(KANJI_KAN, "a");

    CHECK_UNARY_FALSE(make_text_body_with_line(line, 0).is_cursor_inside_multibyte_char());
    CHECK_UNARY(make_text_body_with_line(line, 1).is_cursor_inside_multibyte_char());
    CHECK_UNARY_FALSE(make_text_body_with_line(line, static_cast<int>(KANJI_KAN.length())).is_cursor_inside_multibyte_char());
    CHECK_UNARY_FALSE(make_text_body_with_line(line, 10).is_cursor_inside_multibyte_char());
}

TEST_CASE("adjust_cursor_column puts the cursor at the recorded display column")
{
    const auto line = cat("a", KANJI_KAN, "b");
    auto atb = make_text_body_with_line(line, 0);

    SUBCASE("the column is on a character boundary")
    {
        atb.rec_cx = 3;
        atb.adjust_cursor_column();
        CHECK_EQ(atb.cx, static_cast<int>(1 + KANJI_KAN.length()));
    }

    SUBCASE("the column is the right half of a double-byte character on an even column")
    {
        atb.rec_cx = 2;
        atb.adjust_cursor_column();
        CHECK_EQ(atb.cx, static_cast<int>(1 + KANJI_KAN.length()));
    }

    SUBCASE("the column is the right half of a double-byte character on an odd column")
    {
        atb.lines[0].line = cat("ab", KANJI_KAN);
        atb.rec_cx = 3;
        atb.adjust_cursor_column();
        CHECK_EQ(atb.cx, 2);
    }
}

TEST_CASE("get_cursor_column counts the display width before the cursor")
{
    const auto line = cat("a", KANJI_KAN, "b");
    CHECK_EQ(make_text_body_with_line(line, 0).get_cursor_column(), 0);
    CHECK_EQ(make_text_body_with_line(line, static_cast<int>(1 + KANJI_KAN.length())).get_cursor_column(), 3);
    CHECK_EQ(make_text_body_with_line(line, 100).get_cursor_column(), 4);
}

TEST_CASE("insert_return_code does not split a double-byte character")
{
    auto atb = make_text_body_with_line(cat(KANJI_KAN, KANJI_JI), 1);

    atb.insert_return_code();
    CHECK_EQ(atb.lines[0].line, KANJI_KAN);
    REQUIRE_EQ(atb.lines.size(), 2);
    CHECK_EQ(atb.lines[1].line, KANJI_JI);
}

TEST_CASE("insert_return_code splits a line ending with a lone lead byte at its end")
{
    auto atb = make_text_body_with_line(LINE_WITH_LONE_LEAD_BYTE, 3);

    atb.insert_return_code();
    CHECK_EQ(atb.lines[0].line, LINE_WITH_LONE_LEAD_BYTE);
    REQUIRE_EQ(atb.lines.size(), 2);
    CHECK_UNARY(atb.lines[1].line.empty());
}

TEST_CASE("insert_single_letter does not split a double-byte character pushed past the line limit")
{
    // 行の上限 (MAX_LINELEN - 1 バイト) ちょうどの行の先頭に1文字入れると、末尾の「漢」は丸ごと押し出される
    const int count = (MAX_LINELEN - 2) / static_cast<int>(KANJI_KAN.length());
    const std::string padding(MAX_LINELEN - 1 - count * KANJI_KAN.length(), 'a');
    const auto line = padding + repeat(KANJI_KAN, count);
    REQUIRE_EQ(line.length(), MAX_LINELEN - 1);
    auto atb = make_text_body_with_line(line, 0);

    atb.insert_single_letter('x');
    CHECK_EQ(atb.lines[0].line, "x" + padding + repeat(KANJI_KAN, count - 1));
}
#endif
