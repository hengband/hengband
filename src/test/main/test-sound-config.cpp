/*!
 * @file test-sound-config.cpp
 * @brief 効果音の設定の読み込みと、鳴らすファイルの選択のテスト
 */

#include "main/sound-config.h"
#include "main/sound-definitions-table.h"
#include "test/temporary-json-files.h"
#include "util/enum-converter.h"

#include <doctest/doctest.h>

TEST_CASE("read_sound_cfg reads the files of each sound kind")
{
    test::TemporaryJsonFiles files;
    files.write_raw("hit.wav", "");
    files.write_raw("miss.wav", "");
    files.write_raw("sound.cfg", "[Sound]\nhit = hit.wav\nmiss = missing.wav miss.wav\n");

    const auto cfg_data = tl::make_optional(read_sound_cfg(files.directory));
    CHECK_EQ(choose_sound_file(cfg_data, files.directory, enum2i(SoundKind::HIT)), files.directory / "hit.wav");
    CHECK_EQ(choose_sound_file(cfg_data, files.directory, enum2i(SoundKind::MISS)), files.directory / "miss.wav");
    CHECK_UNARY_FALSE(choose_sound_file(cfg_data, files.directory, enum2i(SoundKind::FLEE)).has_value());
}

TEST_CASE("read_sound_cfg prefers sound_debug.cfg")
{
    test::TemporaryJsonFiles files;
    files.write_raw("hit.wav", "");
    files.write_raw("miss.wav", "");
    files.write_raw("sound.cfg", "[Sound]\nhit = hit.wav\n");
    files.write_raw("sound_debug.cfg", "[Sound]\nmiss = miss.wav\n");

    const auto cfg_data = tl::make_optional(read_sound_cfg(files.directory));
    CHECK_UNARY_FALSE(choose_sound_file(cfg_data, files.directory, enum2i(SoundKind::HIT)).has_value());
    CHECK_EQ(choose_sound_file(cfg_data, files.directory, enum2i(SoundKind::MISS)), files.directory / "miss.wav");
}

TEST_CASE("choose_sound_file returns nothing without settings")
{
    CHECK_UNARY_FALSE(choose_sound_file(tl::nullopt, "sound", enum2i(SoundKind::HIT)).has_value());
}
