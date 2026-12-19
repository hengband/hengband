/*!
 * @file test-main-win-wndproc-decision.cpp
 * @date 2026/12/12
 * @author Hourier
 * @brief ウィンドウ手続きの、ウィンドウを使わない判定のテスト
 * @details キー入力、選択範囲、寸法、リサイズ、ウィンドウを閉じる判断を確かめる。終了と緊急セーブの実行は含めない。Windows だけで実行する。
 */

#ifdef _WIN32

#include "locale/language-switcher.h"
#include "main-win/main-win-wndproc-decision.h"
#include "term/gameterm.h"

#define NOMINMAX
#include <windows.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace {

SpecialKeyChord chord_of(bool control, bool shift, bool alt, bool special, int virtual_key, bool extended, int scan_code)
{
    SpecialKeyChord chord;
    chord.control = control;
    chord.shift = shift;
    chord.alt = alt;
    chord.special = special;
    chord.virtual_key = virtual_key;
    chord.extended = extended;
    chord.scan_code = scan_code;
    return chord;
}

void expect_chord(const SpecialKeyChord &chord, bool consumed, bool drop_next, const std::vector<int> &codes)
{
    const auto keys = chord.keys();
    CHECK_EQ(keys.consumed, consumed);
    CHECK_EQ(keys.drop_next_character, drop_next);
    CHECK_EQ(keys.codes, codes);
}

WindowResize resize_of(bool has_terminal, bool has_window, bool size_hack, int message, int size_kind, unsigned position_flags)
{
    WindowResize resize;
    resize.has_terminal = has_terminal;
    resize.has_window = has_window;
    resize.size_hack = size_hack;
    resize.message = message;
    resize.size_kind = size_kind;
    resize.position_flags = position_flags;
    return resize;
}

void expect_step(const WindowResize &resize, WindowResizeStep step)
{
    CHECK_EQ(static_cast<int>(resize.step()), static_cast<int>(step));
}

void expect_focus(bool pause_when_inactive, int message, bool activated, bool iconic, MusicFocus effect)
{
    const MusicFocusChange change{ pause_when_inactive, message, activated, iconic };
    CHECK_EQ(static_cast<int>(change.effect()), static_cast<int>(effect));
}

void expect_range(const CellRange &range, int origin_column, int origin_row, int columns, int rows)
{
    CHECK_EQ(range.origin_column, origin_column);
    CHECK_EQ(range.origin_row, origin_row);
    CHECK_EQ(range.columns, columns);
    CHECK_EQ(range.rows, rows);
}

}

TEST_CASE("Special key chord ignores a key that is not special")
{
    expect_chord(chord_of(false, false, false, false, VK_LEFT, true, 0x1A), false, false, std::vector<int>{});
    expect_chord(chord_of(true, true, true, false, VK_LEFT, false, 0x1A), false, true, std::vector<int>{});
}

TEST_CASE("Special key chord emits the macro and marks a numpad key")
{
    expect_chord(chord_of(true, true, true, true, VK_LEFT, true, 0x1A), true, true, { 31, 'C', 'S', 'A', 'x', '1', 'A', 13 });
    expect_chord(chord_of(false, true, false, true, VK_LEFT, false, 0x1A), true, false, { 31, 'S', 'x', 'K', '1', 'A', 13 });
    expect_chord(chord_of(false, false, false, true, VK_RETURN, true, 0x1C), true, false, { 31, 'x', 'K', '1', 'C', 13 });
    expect_chord(chord_of(false, false, false, true, VK_RETURN, false, 0x1C), true, false, { 31, 'x', '1', 'C', 13 });
    expect_chord(chord_of(false, false, false, true, VK_DIVIDE, true, 0x35), true, true, { 31, 'x', 'K', '3', '5', 13 });
    expect_chord(chord_of(false, false, false, true, VK_DIVIDE, false, 0x35), true, true, { 31, 'x', '3', '5', 13 });
    expect_chord(chord_of(false, false, false, true, VK_NUMPAD0, true, 0x52), true, true, { 31, 'x', '5', '2', 13 });
    expect_chord(chord_of(false, false, false, true, VK_NUMPAD0, false, 0x52), true, true, { 31, 'x', 'K', '5', '2', 13 });
    expect_chord(chord_of(false, false, false, true, VK_F1, false, 0x00), true, false, { 31, 'x', '0', '0', 13 });
    expect_chord(chord_of(false, false, true, true, VK_F1, false, 0xFF), true, true, { 31, 'A', 'x', 'F', 'F', 13 });
}

TEST_CASE("Utf16 decoder encodes one unit and drops a key that was already handled")
{
    Utf16KeyDecoder decoder;
    const auto encoded = decoder.take(u'A', false);
    CHECK_EQ(static_cast<int>(encoded.action), static_cast<int>(Utf16KeyUnit::Action::Encode));
    CHECK_UNARY_FALSE(encoded.pair);
    CHECK_EQ(encoded.first, char16_t{ u'A' });

    const auto dropped = decoder.take(u'B', true);
    CHECK_EQ(static_cast<int>(dropped.action), static_cast<int>(Utf16KeyUnit::Action::Drop));
}

#ifdef JP
TEST_CASE("Utf16 decoder holds a high surrogate until a low surrogate arrives")
{
    Utf16KeyDecoder decoder;
    const auto held = decoder.take(char16_t{ 0xD800 }, false);
    CHECK_EQ(static_cast<int>(held.action), static_cast<int>(Utf16KeyUnit::Action::Hold));

    const auto paired = decoder.take(char16_t{ 0xDC00 }, false);
    CHECK_EQ(static_cast<int>(paired.action), static_cast<int>(Utf16KeyUnit::Action::Encode));
    CHECK_UNARY(paired.pair);
    CHECK_EQ(paired.first, char16_t{ 0xD800 });
    CHECK_EQ(paired.second, char16_t{ 0xDC00 });

    const auto below = decoder.take(char16_t{ 0xD7FF }, false);
    CHECK_EQ(static_cast<int>(below.action), static_cast<int>(Utf16KeyUnit::Action::Encode));
    CHECK_EQ(below.first, char16_t{ 0xD7FF });

    const auto above = decoder.take(char16_t{ 0xE000 }, false);
    CHECK_EQ(static_cast<int>(above.action), static_cast<int>(Utf16KeyUnit::Action::Encode));
    CHECK_EQ(above.first, char16_t{ 0xE000 });
}

TEST_CASE("Utf16 decoder drops a low surrogate that has no high half")
{
    Utf16KeyDecoder decoder;
    const auto lone = decoder.take(char16_t{ 0xDFFF }, false);
    CHECK_EQ(static_cast<int>(lone.action), static_cast<int>(Utf16KeyUnit::Action::Drop));
    CHECK_UNARY_FALSE(lone.pair);
}

TEST_CASE("Utf16 decoder forgets a high half when the next unit is not its low half")
{
    Utf16KeyDecoder decoder;
    decoder.take(char16_t{ 0xDBFF }, false);
    const auto bmp = decoder.take(u'A', false);
    CHECK_EQ(static_cast<int>(bmp.action), static_cast<int>(Utf16KeyUnit::Action::Encode));
    CHECK_UNARY_FALSE(bmp.pair);
    CHECK_EQ(bmp.first, char16_t{ u'A' });

    decoder.take(char16_t{ 0xD800 }, false);
    const auto dropped = decoder.take(char16_t{ 0xDC00 }, true);
    CHECK_EQ(static_cast<int>(dropped.action), static_cast<int>(Utf16KeyUnit::Action::Drop));
    const auto after = decoder.take(char16_t{ 0xDC00 }, false);
    CHECK_EQ(static_cast<int>(after.action), static_cast<int>(Utf16KeyUnit::Action::Drop));
}
#else
TEST_CASE("Utf16 decoder encodes a high surrogate as one unit")
{
    Utf16KeyDecoder decoder;
    const auto high = decoder.take(char16_t{ 0xD800 }, false);
    CHECK_EQ(static_cast<int>(high.action), static_cast<int>(Utf16KeyUnit::Action::Encode));
    CHECK_UNARY_FALSE(high.pair);
    CHECK_EQ(high.first, char16_t{ 0xD800 });

    const auto low = decoder.take(char16_t{ 0xDC00 }, false);
    CHECK_EQ(static_cast<int>(low.action), static_cast<int>(Utf16KeyUnit::Action::Encode));
    CHECK_UNARY_FALSE(low.pair);
    CHECK_EQ(low.first, char16_t{ 0xDC00 });
}
#endif

TEST_CASE("Cell hit truncates to the tile and stays inside the terminal")
{
    CHECK_EQ((CellHit{ 0, 8, 10 }.cell()), 0);
    CHECK_EQ((CellHit{ 15, 8, 10 }.cell()), 1);
    CHECK_EQ((CellHit{ 16, 8, 10 }.cell()), 2);
    CHECK_EQ((CellHit{ 100, 8, 10 }.cell()), 9);
}

TEST_CASE("Cell span uses the upper left corner and counts both ends")
{
    const auto forward = CellSpan{ 2, 3, 5, 7 }.range();
    CHECK_EQ(forward.origin_column, 2);
    CHECK_EQ(forward.origin_row, 3);
    CHECK_EQ(forward.columns, 4);
    CHECK_EQ(forward.rows, 5);

    const auto backward = CellSpan{ 5, 7, 2, 3 }.range();
    CHECK_EQ(backward.origin_column, 2);
    CHECK_EQ(backward.origin_row, 3);
    CHECK_EQ(backward.columns, 4);
    CHECK_EQ(backward.rows, 5);

    const auto same = CellSpan{ 4, 6, 4, 6 }.range();
    CHECK_EQ(same.origin_column, 4);
    CHECK_EQ(same.origin_row, 6);
    CHECK_EQ(same.columns, 1);
    CHECK_EQ(same.rows, 1);
}

TEST_CASE("Clipboard text keeps one row and ends every row of a selection")
{
    ClipboardRows one;
    one.rows.push_back("abc");
    CHECK_EQ(one.text(), "abc");

    ClipboardRows many;
    many.rows.push_back("ab");
    many.rows.push_back("cd");
    CHECK_EQ(many.text(), "ab\r\ncd\r\n");
}

TEST_CASE("Clipboard text maps byte 127 and a broken multibyte tail")
{
    ClipboardRows marked;
    marked.rows.push_back(std::string(1, static_cast<char>(127)));
    marked.rows.push_back("ab");
    CHECK_EQ(marked.text(), std::string(_("#\r\nab\r\n", "\x7F\r\nab\r\n")));

    ClipboardRows broken;
    broken.rows.push_back(std::string("a\0bc", 4));
    CHECK_EQ(broken.text(), std::string(_(std::string("a\0\0\0", 4), std::string("a\0bc", 4))));
}

TEST_CASE("Client grid counts whole tiles and drops the remainder")
{
    const TermClientGrid exact{ 100, 50, 10, 10, 5, 5, 8, 10 };
    CHECK_EQ(exact.columns(), 10);
    CHECK_EQ(exact.rows(), 4);

    const TermClientGrid remainder{ 105, 59, 10, 10, 5, 5, 8, 10 };
    CHECK_EQ(remainder.columns(), 10);
    CHECK_EQ(remainder.rows(), 4);
}

TEST_CASE("Client grid wraps when the padding is wider than the client")
{
    // 10 - 20 は符号なしで回り、8 で割ると 536870910 になる
    const TermClientGrid grid{ 10, 10, 20, 0, 20, 0, 8, 8 };
    CHECK_EQ(grid.columns(), 536870910);
    CHECK_EQ(grid.rows(), 536870910);
}

TEST_CASE("Minimum client size uses the main window minimum and 20 by 3 for a sub window")
{
    const TermMinimumClient main_window{ true, 8, 16, 2, 3, 4, 5 };
    CHECK_EQ(main_window.width(), MAIN_TERM_MIN_COLS * 8 + 2 + 3);
    CHECK_EQ(main_window.height(), MAIN_TERM_MIN_ROWS * 16 + 4 + 5 + 1);

    const TermMinimumClient sub_window{ false, 8, 16, 2, 3, 4, 5 };
    CHECK_EQ(sub_window.width(), 20 * 8 + 2 + 3);
    CHECK_EQ(sub_window.height(), 3 * 16 + 4 + 5 + 1);
}

TEST_CASE("Window resize ignores a message without a terminal or a window")
{
    expect_step(resize_of(false, false, false, WM_GETMINMAXINFO, 0, 0), WindowResizeStep::Ignore);
    expect_step(resize_of(true, false, false, WM_EXITSIZEMOVE, 0, 0), WindowResizeStep::Ignore);
    expect_step(resize_of(false, true, false, WM_SIZE, SIZE_RESTORED, 0), WindowResizeStep::Ignore);
}

TEST_CASE("Window resize follows the size messages and the size hack")
{
    expect_step(resize_of(true, true, false, WM_GETMINMAXINFO, 0, 0), WindowResizeStep::ApplyMinimum);
    expect_step(resize_of(true, true, false, WM_EXITSIZEMOVE, 0, 0), WindowResizeStep::RefitAndResizeWindow);
    expect_step(resize_of(true, true, false, WM_WINDOWPOSCHANGED, 0, 0), WindowResizeStep::Refit);
    expect_step(resize_of(true, true, true, WM_WINDOWPOSCHANGED, 0, 0), WindowResizeStep::Ignore);
    expect_step(resize_of(true, true, false, WM_WINDOWPOSCHANGED, 0, SWP_NOSIZE), WindowResizeStep::Ignore);
    expect_step(resize_of(true, true, false, WM_WINDOWPOSCHANGED, 0, SWP_NOCOPYBITS), WindowResizeStep::Ignore);
    expect_step(resize_of(true, true, false, WM_WINDOWPOSCHANGED, 0, SWP_NOSIZE | SWP_NOCOPYBITS), WindowResizeStep::Ignore);
    expect_step(resize_of(true, true, false, WM_WINDOWPOSCHANGED, 0, SWP_NOMOVE), WindowResizeStep::Refit);
    expect_step(resize_of(true, true, true, WM_SIZE, SIZE_MAXIMIZED, 0), WindowResizeStep::Ignore);
    expect_step(resize_of(true, true, false, WM_SIZE, SIZE_MINIMIZED, 0), WindowResizeStep::HideSubwindows);
    expect_step(resize_of(true, true, false, WM_SIZE, SIZE_MAXIMIZED, 0), WindowResizeStep::RefitAndShowSubwindows);
    expect_step(resize_of(true, true, false, WM_SIZE, SIZE_RESTORED, 0), WindowResizeStep::RefitAndShowSubwindows);
    expect_step(resize_of(true, true, false, WM_SIZE, SIZE_MAXSHOW, 0), WindowResizeStep::Ignore);
    expect_step(resize_of(true, true, false, WM_PAINT, 0, 0), WindowResizeStep::Ignore);
}

TEST_CASE("Music focus stays when inactive pause is off")
{
    expect_focus(false, WM_ACTIVATEAPP, true, false, MusicFocus::Keep);
    expect_focus(false, WM_ACTIVATEAPP, false, false, MusicFocus::Keep);
    expect_focus(false, WM_WINDOWPOSCHANGING, true, false, MusicFocus::Keep);
}

TEST_CASE("Music focus pauses only when the application deactivates")
{
    expect_focus(true, WM_ACTIVATEAPP, true, false, MusicFocus::Resume);
    expect_focus(true, WM_ACTIVATEAPP, false, false, MusicFocus::Pause);
    expect_focus(true, WM_ACTIVATEAPP, true, true, MusicFocus::Resume);
    expect_focus(true, WM_WINDOWPOSCHANGING, false, true, MusicFocus::Keep);
    expect_focus(true, WM_WINDOWPOSCHANGING, false, false, MusicFocus::Resume);
    expect_focus(true, WM_MOVE, false, true, MusicFocus::Keep);
}

TEST_CASE("Cell selection without a drag copies the anchor cell")
{
    CellSelection selection;
    selection.begin(4, 5);
    const auto selected = selection.finish();
    REQUIRE_UNARY(selected.has_value());
    expect_range(*selected, 4, 5, 1, 1);
    CHECK_UNARY_FALSE(selection.is_tracking());
}

TEST_CASE("Cell selection drag keeps the anchor and reports the previous range")
{
    CellSelection selection;
    selection.begin(2, 3);
    const auto first = selection.drag(5, 3);
    REQUIRE_UNARY(first.has_value());
    CHECK_UNARY_FALSE(first->previous.has_value());
    expect_range(first->next, 2, 3, 4, 1);

    const auto second = selection.drag(5, 7);
    REQUIRE_UNARY(second.has_value());
    REQUIRE_UNARY(second->previous.has_value());
    expect_range(*second->previous, 2, 3, 4, 1);
    expect_range(second->next, 2, 3, 4, 5);

    const auto selected = selection.finish();
    REQUIRE_UNARY(selected.has_value());
    expect_range(*selected, 2, 3, 4, 5);
    CHECK_UNARY_FALSE(selection.drag(0, 0).has_value());
    CHECK_UNARY_FALSE(selection.finish().has_value());
}

TEST_CASE("Cell selection ignores a drag that has not started")
{
    CellSelection selection;
    CHECK_UNARY_FALSE(selection.is_tracking());
    CHECK_UNARY_FALSE(selection.drag(1, 1).has_value());
    CHECK_UNARY_FALSE(selection.finish().has_value());
}

TEST_CASE("Cell selection keeps an in-progress drag when the button is reported again")
{
    CellSelection selection;
    selection.begin(0, 0);
    const auto started = selection.drag(2, 0);
    REQUIRE_UNARY(started.has_value());
    CHECK_UNARY_FALSE(started->previous.has_value());

    selection.begin(1, 1);
    const auto again = selection.drag(3, 1);
    REQUIRE_UNARY(again.has_value());
    REQUIRE_UNARY(again->previous.has_value());
    expect_range(*again->previous, 1, 1, 1, 1);
    expect_range(again->next, 1, 1, 3, 1);
}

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
