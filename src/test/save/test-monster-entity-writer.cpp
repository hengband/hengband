#include "load/load-util.h"
#include "load/old/monster-loader-savefile50.h"
#include "monster/monster-flag-types.h"
#include "monster/monster-timed-effects.h"
#include "save/monster-entity-writer.h"
#include "save/save-util.h"
#include "system/angband-system.h"
#include "system/angband-version.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/monster-entity.h"
#include "test/save/scoped-save-io.h"
#include "test/scoped-restore.h"
#include "util/enum-converter.h"
#include "util/finalizer.h"
#include <doctest/doctest.h>
#include <sstream>

namespace {

MonsterEntity monster_with_timed_effects(int duration)
{
    MonsterEntity monster;
    for (const auto mte : MONSTER_TIMED_EFFECT_RANGE) {
        monster.set_timed_effect(mte, duration);
    }

    return monster;
}

MonsterEntity write_and_read(const MonsterEntity &monster, MonsterEntity loaded = {})
{
    std::stringstream file;
    const auto restore_io = test::preserve_save_io();
    const auto restore_version = test::scoped_restore(loading_savefile_version);
    auto &system = AngbandSystem::get_instance();
    const auto restore_system_version = util::make_finalizer([&system, old_version = system.get_version()] { system.set_version(old_version); });

    saving_savefile = &file;
    save_xor_byte = 0;
    v_stamp = x_stamp = 0;
    MonsterEntityWriter(monster).write_to_savedata();
    wr_u16b(0x1234);

    loading_savefile = &file;
    load_xor_byte = 0;
    v_check = x_check = 0;
    loading_savefile_version = SAVEFILE_VERSION;
    system.set_version({ H_VER_MAJOR, H_VER_MINOR, H_VER_PATCH, H_VER_EXTRA });
    loaded.mflag.set(MonsterTemporaryFlagType::LOS); // 読み込みで消えることを確かめるための古い値
    loaded.ml = !monster.ml; // 読み込みで書いた値に戻ることを確かめるための逆の値
    MonsterLoader50(nullptr).rd_monster(loaded);
    CHECK_EQ(rd_u16b(), 0x1234);
    return loaded;
}
}

TEST_CASE("Monster temporary flags survive a save and load")
{
    MonsterEntity monster;
    monster.r_idx = MonraceId::FILTHY_URCHIN;
    monster.ap_r_idx = MonraceId::FILTHY_URCHIN;
    monster.nickname = "Pochi";
    monster.parent_m_idx = 3;

    SUBCASE("The flags are restored with the data written after them")
    {
        monster.mflag.set(MonsterTemporaryFlagType::PREVENT_MAGIC).set(MonsterTemporaryFlagType::SANITY_BLAST);
        const auto loaded = write_and_read(monster);
        CHECK_EQ(loaded.mflag, monster.mflag);
        CHECK_EQ(loaded.nickname, "Pochi");
        CHECK_EQ(loaded.parent_m_idx, 3);
    }

    SUBCASE("A monster without the flags is loaded with none")
    {
        const auto loaded = write_and_read(monster);
        CHECK_UNARY(loaded.mflag.none());
        CHECK_EQ(loaded.nickname, "Pochi");
    }
}

TEST_CASE("Whether a monster is visible survives a save and load")
{
    MonsterEntity monster;
    monster.r_idx = MonraceId::FILTHY_URCHIN;
    monster.ap_r_idx = MonraceId::FILTHY_URCHIN;
    monster.parent_m_idx = 3;

    SUBCASE("A visible monster is loaded as visible")
    {
        monster.ml = true;
        const auto loaded = write_and_read(monster);
        CHECK_UNARY(loaded.ml);
        CHECK_EQ(loaded.parent_m_idx, 3);
    }

    SUBCASE("A monster not seen is loaded as not seen")
    {
        const auto loaded = write_and_read(monster);
        CHECK_UNARY_FALSE(loaded.ml);
        CHECK_EQ(loaded.parent_m_idx, 3);
    }
}

TEST_CASE("An empty monster slot is written and loaded as an empty slot")
{
    const auto loaded = write_and_read(MonsterEntity{});
    CHECK_UNARY_FALSE(loaded.is_valid());
    CHECK_UNARY(loaded.mflag.none());
}

TEST_CASE("Monster timed effects survive a save and load")
{
    MonsterEntity monster;
    monster.r_idx = MonraceId::FILTHY_URCHIN;
    monster.ap_r_idx = MonraceId::FILTHY_URCHIN;

    SUBCASE("Each effect is restored and an absent effect is cleared")
    {
        monster.set_timed_effect(MonsterTimedEffect::SLEEP, 1000);
        monster.set_timed_effect(MonsterTimedEffect::FAST, 255);
        monster.set_timed_effect(MonsterTimedEffect::SLOW, 22);
        monster.set_timed_effect(MonsterTimedEffect::STUN, 33);
        monster.set_timed_effect(MonsterTimedEffect::CONFUSION, 44);
        monster.set_timed_effect(MonsterTimedEffect::FEAR, 55);
        monster.set_timed_effect(MonsterTimedEffect::INVULNERABILITY, 66);
        const auto loaded = write_and_read(monster, monster_with_timed_effects(9));

        CHECK_EQ(loaded.r_idx, monster.r_idx);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::SLEEP), 1000);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::FAST), 255);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::SLOW), 22);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::STUN), 33);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::CONFUSION), 44);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::FEAR), 55);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::INVULNERABILITY), 66);
        CHECK_UNARY(loaded.has_timed_effect(MonsterTimedEffect::SLEEP));
        CHECK_UNARY(loaded.has_timed_effect(MonsterTimedEffect::FAST));
        CHECK_UNARY(loaded.has_timed_effect(MonsterTimedEffect::SLOW));
        CHECK_UNARY(loaded.has_timed_effect(MonsterTimedEffect::STUN));
        CHECK_UNARY(loaded.has_timed_effect(MonsterTimedEffect::CONFUSION));
        CHECK_UNARY(loaded.has_timed_effect(MonsterTimedEffect::FEAR));
        CHECK_UNARY(loaded.has_timed_effect(MonsterTimedEffect::INVULNERABILITY));
    }

    SUBCASE("A monster with no timed effects is loaded with zeros")
    {
        const auto loaded = write_and_read(monster, monster_with_timed_effects(9));
        for (const auto mte : MONSTER_TIMED_EFFECT_RANGE) {
            CAPTURE(enum2i(mte));
            CHECK_EQ(loaded.get_timed_effect(mte), 0);
        }

        CHECK_UNARY_FALSE(loaded.has_timed_effect(MonsterTimedEffect::SLEEP));
        CHECK_UNARY_FALSE(loaded.has_timed_effect(MonsterTimedEffect::FAST));
        CHECK_UNARY_FALSE(loaded.has_timed_effect(MonsterTimedEffect::SLOW));
        CHECK_UNARY_FALSE(loaded.has_timed_effect(MonsterTimedEffect::STUN));
        CHECK_UNARY_FALSE(loaded.has_timed_effect(MonsterTimedEffect::CONFUSION));
        CHECK_UNARY_FALSE(loaded.has_timed_effect(MonsterTimedEffect::FEAR));
        CHECK_UNARY_FALSE(loaded.has_timed_effect(MonsterTimedEffect::INVULNERABILITY));
    }

    SUBCASE("Sleep keeps a value above 255 and a byte-sized effect does not")
    {
        // 睡眠は 2 バイト、加速などは 1 バイトで書く
        monster.set_timed_effect(MonsterTimedEffect::SLEEP, 256);
        monster.set_timed_effect(MonsterTimedEffect::FAST, 256);
        const auto loaded = write_and_read(monster, monster_with_timed_effects(9));
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::SLEEP), 256);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::FAST), 0);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::SLOW), 0);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::STUN), 0);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::CONFUSION), 0);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::FEAR), 0);
        CHECK_EQ(loaded.get_timed_effect(MonsterTimedEffect::INVULNERABILITY), 0);
    }
}
