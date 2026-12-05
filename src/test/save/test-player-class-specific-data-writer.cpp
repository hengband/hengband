/*!
 * @file test-player-class-specific-data-writer.cpp
 * @date 2026/12/11
 * @author Habu
 * @brief 職業ごとのデータのセーブと読み込みのテスト
 */

#include "save/player-class-specific-data-writer.h"

#include "load/load-util.h"
#include "load/player-class-specific-data-loader.h"
#include "player-info/dancer-data-type.h"
#include "player-info/spell-hex-data-type.h"
#include "save/save-util.h"
#include "spell-realm/spells-hex.h"
#include "system/angband-version.h"
#include "test/save/scoped-save-io.h"
#include "test/scoped-restore.h"
#include "util/enum-converter.h"
#include <doctest/doctest.h>
#include <functional>
#include <memory>
#include <sstream>

namespace {
/*!
 * @brief 職業ごとのデータを書き込み、指定した版のセーブとして読み込む
 * @param write 職業ごとのデータを書き込む処理
 * @param version 読み込むときのセーブファイルの版
 * @return 読み込んだ職業ごとのデータ
 */
template <typename T = spell_hex_data_type>
std::shared_ptr<T> write_and_read(const std::function<void()> &write, uint32_t version)
{
    std::stringstream file;
    const auto restore_io = test::preserve_save_io();
    const auto restore_version = test::scoped_restore(loading_savefile_version);

    saving_savefile = &file;
    save_xor_byte = 0;
    v_stamp = x_stamp = 0;
    write();
    wr_u16b(0x1234);

    loading_savefile = &file;
    load_xor_byte = 0;
    v_check = x_check = 0;
    loading_savefile_version = version;
    auto loaded = std::make_shared<T>();
    PlayerClassSpecificDataLoader()(loaded);
    CHECK_EQ(rd_u16b(), 0x1234);
    return loaded;
}
}

TEST_CASE("Hex spells interrupted by dispel magic survive a save and load")
{
    spell_hex_data_type spell_hex_data;
    spell_hex_data.casting_spells.set(HEX_BLESS);
    spell_hex_data.revenge_type = SpellHexRevengeType::REVENGE;
    spell_hex_data.revenge_power = 123;
    spell_hex_data.revenge_turn = 4;
    spell_hex_data.interrupting_spells.set(HEX_CURE_LIGHT).set(HEX_DEMON_AURA);

    SUBCASE("The interrupted spells are restored with the other data")
    {
        const auto write = [&spell_hex_data] { PlayerClassSpecificDataWriter()(std::make_shared<spell_hex_data_type>(spell_hex_data)); };
        const auto loaded = write_and_read(write, SAVEFILE_VERSION);
        CHECK_EQ(loaded->casting_spells, spell_hex_data.casting_spells);
        CHECK_EQ(loaded->interrupting_spells, spell_hex_data.interrupting_spells);
        CHECK_EQ(loaded->revenge_type, SpellHexRevengeType::REVENGE);
        CHECK_EQ(loaded->revenge_power, 123);
        CHECK_EQ(loaded->revenge_turn, 4);
    }

    SUBCASE("A save older than version 31 has no interrupted spells")
    {
        // 版 30 までの書き方 (中断している呪術を書かない)
        const auto write = [&spell_hex_data] {
            wr_FlagGroup(spell_hex_data.casting_spells, wr_byte);
            wr_s32b(spell_hex_data.revenge_power);
            wr_byte(enum2i(spell_hex_data.revenge_type));
            wr_byte(spell_hex_data.revenge_turn);
        };
        const auto loaded = write_and_read(write, 30);
        CHECK_EQ(loaded->casting_spells, spell_hex_data.casting_spells);
        CHECK_UNARY(loaded->interrupting_spells.none());
        CHECK_EQ(loaded->revenge_type, SpellHexRevengeType::REVENGE);
        CHECK_EQ(loaded->revenge_power, 123);
        CHECK_EQ(loaded->revenge_turn, 4);
    }
}

TEST_CASE("Dancer data survives a save and load")
{
    dancer_data_type dancer_data;
    dancer_data.beat = 7;
    dancer_data.dance = DancerDanceType::BEWILDER;
    dancer_data.last_move = { -1, 1 };
    dancer_data.prev_pos = { 12, 34 };
    dancer_data.moved_this_turn = true;

    const auto write = [&dancer_data] { PlayerClassSpecificDataWriter()(std::make_shared<dancer_data_type>(dancer_data)); };
    const auto loaded = write_and_read<dancer_data_type>(write, SAVEFILE_VERSION);
    CHECK_EQ(loaded->beat, 7);
    CHECK_EQ(loaded->dance, DancerDanceType::BEWILDER);
    CHECK_EQ(loaded->last_move, Pos2DVec(-1, 1));
    CHECK_EQ(loaded->prev_pos, Pos2D(12, 34));
    CHECK_UNARY(loaded->has_afterimage());
    CHECK_UNARY_FALSE(loaded->moved_this_turn); // 行動の途中の状態はセーブしない
}

TEST_CASE("Dancer breathlessness is saved only in version 34 and later")
{
    dancer_data_type dancer_data;
    dancer_data.beat = 3;
    dancer_data.breathless = 2;

    SUBCASE("The remaining breathless actions are restored")
    {
        const auto write = [&dancer_data] { PlayerClassSpecificDataWriter()(std::make_shared<dancer_data_type>(dancer_data)); };
        const auto loaded = write_and_read<dancer_data_type>(write, SAVEFILE_VERSION);
        CHECK_EQ(loaded->beat, 3);
        CHECK_EQ(loaded->breathless, 2);
    }

    SUBCASE("A save older than version 34 has no breathlessness")
    {
        // 版 33 の書き方 (息切れを書かない)
        const auto write = [&dancer_data] {
            wr_byte(static_cast<uint8_t>(dancer_data.beat));
            wr_byte(enum2i(dancer_data.dance));
            wr_s16b(0);
            wr_s16b(0);
            wr_s16b(0);
            wr_s16b(0);
        };
        const auto loaded = write_and_read<dancer_data_type>(write, 33);
        CHECK_EQ(loaded->beat, 3);
        CHECK_EQ(loaded->breathless, 0);
    }
}
