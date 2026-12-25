/*!
 * @file test-music-config.cpp
 * @brief BGM の再生する曲の選択のテスト
 */

#include "main/music-config.h"
#include "term/z-term.h"
#include "util/enum-converter.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <string>

namespace {

const std::filesystem::path MUSIC_DIR = "music";

//! 候補が 1 つずつの設定を作る (選ぶ乱数に結果が左右されないように、候補は 1 つにする)
CfgData make_cfg_data()
{
    CfgData data;
    data.insert(enum2i(TerminalRequest::MUSIC_TOWN), 1, { "town1.mp3" });
    data.insert(enum2i(TerminalRequest::MUSIC_TOWN), 2, { "town2.mp3" });
    data.insert(enum2i(TerminalRequest::MUSIC_DUNGEON), 1, { "town1.mp3" });
    return data;
}

}

TEST_CASE("CurrentMusic starts a configured music")
{
    CurrentMusic current;
    CHECK_UNARY(current.is_mute());

    const auto [result, path] = current.request(make_cfg_data(), MUSIC_DIR, TerminalRequest::MUSIC_TOWN, 1);
    CHECK_EQ(result, MusicRequestResult::START);
    CHECK_EQ(path, MUSIC_DIR / "town1.mp3");
    CHECK_UNARY_FALSE(current.is_mute());
}

TEST_CASE("CurrentMusic keeps playing the same request")
{
    CurrentMusic current;
    const auto cfg_data = tl::make_optional(make_cfg_data());
    REQUIRE_EQ(current.request(cfg_data, MUSIC_DIR, TerminalRequest::MUSIC_TOWN, 1).first, MusicRequestResult::START);

    CHECK_EQ(current.request(cfg_data, MUSIC_DIR, TerminalRequest::MUSIC_TOWN, 1).first, MusicRequestResult::ALREADY_PLAYING);
}

TEST_CASE("CurrentMusic keeps playing the same file for another request")
{
    CurrentMusic current;
    const auto cfg_data = tl::make_optional(make_cfg_data());
    REQUIRE_EQ(current.request(cfg_data, MUSIC_DIR, TerminalRequest::MUSIC_TOWN, 1).first, MusicRequestResult::START);

    CHECK_EQ(current.request(cfg_data, MUSIC_DIR, TerminalRequest::MUSIC_DUNGEON, 1).first, MusicRequestResult::ALREADY_PLAYING);

    // 同じファイルで続けたときは、再生中の曲として前の要求を覚えたままにする
    CHECK_EQ(current.request(cfg_data, MUSIC_DIR, TerminalRequest::MUSIC_TOWN, 1).first, MusicRequestResult::ALREADY_PLAYING);
}

TEST_CASE("CurrentMusic starts another file for another request")
{
    CurrentMusic current;
    const auto cfg_data = tl::make_optional(make_cfg_data());
    REQUIRE_EQ(current.request(cfg_data, MUSIC_DIR, TerminalRequest::MUSIC_TOWN, 1).first, MusicRequestResult::START);

    const auto [result, path] = current.request(cfg_data, MUSIC_DIR, TerminalRequest::MUSIC_TOWN, 2);
    CHECK_EQ(result, MusicRequestResult::START);
    CHECK_EQ(path, MUSIC_DIR / "town2.mp3");
}

TEST_CASE("CurrentMusic reports a request without settings")
{
    CurrentMusic current;
    CHECK_EQ(current.request(tl::nullopt, MUSIC_DIR, TerminalRequest::MUSIC_TOWN, 1).first, MusicRequestResult::NOT_CONFIGURED);
    CHECK_EQ(current.request(make_cfg_data(), MUSIC_DIR, TerminalRequest::MUSIC_TOWN, 3).first, MusicRequestResult::NOT_CONFIGURED);
    CHECK_UNARY(current.is_mute());
}

TEST_CASE("CurrentMusic starts the same file again after reset")
{
    CurrentMusic current;
    const auto cfg_data = tl::make_optional(make_cfg_data());
    REQUIRE_EQ(current.request(cfg_data, MUSIC_DIR, TerminalRequest::MUSIC_TOWN, 1).first, MusicRequestResult::START);

    current.reset();
    CHECK_UNARY(current.is_mute());
    CHECK_EQ(current.request(cfg_data, MUSIC_DIR, TerminalRequest::MUSIC_TOWN, 1).first, MusicRequestResult::START);
}
