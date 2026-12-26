/*!
 * @file test-terminal-request.cpp
 * @brief ターミナルへの依頼の番号が、ムービーの記録と一致することを確かめる
 */

#include "term/terminal-request.h"
#include "util/enum-converter.h"

#include <doctest/doctest.h>

TEST_CASE("TerminalRequest keeps the numbers stored in movie files")
{
    CHECK_EQ(enum2i(TerminalRequest::EVENT), 1);
    CHECK_EQ(enum2i(TerminalRequest::FLUSH), 2);
    CHECK_EQ(enum2i(TerminalRequest::CLEAR), 3);
    CHECK_EQ(enum2i(TerminalRequest::SHAPE), 4);
    CHECK_EQ(enum2i(TerminalRequest::FROSH), 5);
    CHECK_EQ(enum2i(TerminalRequest::FRESH), 6);
    CHECK_EQ(enum2i(TerminalRequest::NOISE), 7);
    CHECK_EQ(enum2i(TerminalRequest::SOUND), 8);
    CHECK_EQ(enum2i(TerminalRequest::BORED), 9);
    CHECK_EQ(enum2i(TerminalRequest::REACT), 10);
    CHECK_EQ(enum2i(TerminalRequest::ALIVE), 11);
    CHECK_EQ(enum2i(TerminalRequest::LEVEL), 12);
    CHECK_EQ(enum2i(TerminalRequest::DELAY), 13);
    CHECK_EQ(enum2i(TerminalRequest::MUSIC_BASIC), 14);
    CHECK_EQ(enum2i(TerminalRequest::MUSIC_DUNGEON), 15);
    CHECK_EQ(enum2i(TerminalRequest::MUSIC_QUEST), 16);
    CHECK_EQ(enum2i(TerminalRequest::MUSIC_TOWN), 17);
    CHECK_EQ(enum2i(TerminalRequest::MUSIC_MONSTER), 18);
    CHECK_EQ(enum2i(TerminalRequest::MUSIC_MUTE), 19);
    CHECK_EQ(enum2i(TerminalRequest::SCENE), 20);
}
