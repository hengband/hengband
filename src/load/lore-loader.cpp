/*!
 * @file lore-loader.cpp
 * @brief モンスターの思い出のロード
 */

#include "load/lore-loader.h"
#include "game-option/runtime-arguments.h"
#include "load/angband-version-comparer.h"
#include "load/load-util.h"
#include "load/old/load-v1-5-0.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-records.h"
#include "system/system-variables.h"
#include "util/enum-converter.h"
#include "util/flag-group.h"

namespace {

// 列挙子の値は旧セーブのビットマスクではなく、その語の中のビット番号である。
// EnumClassFlagGroup は列挙子をビットの位置として扱う。
enum class OldLoreFlag1 : uint8_t {
    UNIQUE = 0,
    QUESTOR = 1,
    FORCE_DEPTH = 8,
    FORCE_MAXHP = 9,
    FRIENDS = 13,
    ESCORT = 14,
    ESCORTS = 15,
    NEVER_BLOW = 16,
    NEVER_MOVE = 17,
    RAND_25 = 18,
    RAND_50 = 19,
    ONLY_GOLD = 20,
    ONLY_ITEM = 21,
    DROP_60 = 22,
    DROP_90 = 23,
    DROP_1D2 = 24,
    DROP_2D2 = 25,
    DROP_3D2 = 26,
    DROP_4D2 = 27,
    DROP_GOOD = 28,
    DROP_GREAT = 29,
    MAX = 32,
};

enum class OldLoreFlag2 : uint8_t {
    STUPID = 0,
    SMART = 1,
    REFLECTING = 3,
    INVISIBLE = 4,
    COLD_BLOOD = 5,
    EMPTY_MIND = 6,
    WEIRD_MIND = 7,
    MULTIPLY = 8,
    REGENERATE = 9,
    POWERFUL = 12,
    ELDRITCH_HORROR = 13,
    AURA_FIRE = 14,
    AURA_ELEC = 15,
    OPEN_DOOR = 16,
    BASH_DOOR = 17,
    PASS_WALL = 18,
    KILL_WALL = 19,
    MOVE_BODY = 20,
    KILL_BODY = 21,
    TAKE_ITEM = 22,
    KILL_ITEM = 23,
    HUMAN = 30,
    QUANTUM = 31,
    MAX = 32,
};

enum class OldLoreFlag3 : uint8_t {
    ORC = 0,
    TROLL = 1,
    GIANT = 2,
    DRAGON = 3,
    DEMON = 4,
    UNDEAD = 5,
    EVIL = 6,
    ANIMAL = 7,
    AMBERITE = 8,
    GOOD = 9,
    AURA_COLD = 10,
    ANGEL = 16,
    NO_FEAR = 28,
    NO_STUN = 29,
    NO_CONF = 30,
    NO_SLEEP = 31,
    MAX = 32,
};

enum class OldLoreResistanceFlag : uint8_t {
    IM_ACID = 0,
    IM_ELEC = 1,
    IM_FIRE = 2,
    IM_COLD = 3,
    IM_POIS = 4,
    RES_LITE = 5,
    RES_DARK = 6,
    RES_NETH = 7,
    RES_WATE = 8,
    RES_PLAS = 9,
    RES_SHAR = 10,
    RES_SOUN = 11,
    RES_CHAO = 12,
    RES_NEXU = 13,
    RES_DISE = 14,
    RES_WALL = 15,
    RES_INER = 16,
    RES_TIME = 17,
    RES_GRAV = 18,
    RES_ALL = 19,
    RES_TELE = 20,
    MAX = 32,
};

template <typename OldFlag, typename NewFlag>
struct OldFlagMapping {
    OldFlag old_flag;
    NewFlag new_flag;
};

/*!
 * @brief 旧セーブの 32 ビット語を、ビット番号のフラグ群にする
 * @param word セーブから読んだ 1 語
 * @return 立っていたビット番号だけを ON にしたフラグ群
 */
template <typename Flag>
EnumClassFlagGroup<Flag> flag_group_from_word(uint32_t word)
{
    static_assert(static_cast<int>(Flag::MAX) == 32);
    EnumClassFlagGroup<Flag> flags;
    for (uint8_t bit = 0; bit < 32; ++bit) {
        if ((word & (uint32_t{ 1 } << bit)) == 0) {
            continue;
        }

        flags[static_cast<Flag>(bit)] = true;
    }

    return flags;
}

}

/*!
 * @brief バージョン 20 より前のその他の性質を、今のフラグへ移す
 */
static void migrate_old_misc_flags(MonraceRecord &record, const EnumClassFlagGroup<OldLoreFlag1> &flags1, const EnumClassFlagGroup<OldLoreFlag2> &flags2)
{
    if (!loading_savefile_version_is_older_than(20)) {
        {
            auto flags = record.get_known_other_traits();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_other_traits(flags);
        }
        return;
    }

    const std::vector<OldFlagMapping<OldLoreFlag1, MonsterMiscType>> flag1 = {
        { OldLoreFlag1::QUESTOR, MonsterMiscType::QUESTOR },
        { OldLoreFlag1::FORCE_DEPTH, MonsterMiscType::FORCE_DEPTH },
        { OldLoreFlag1::FORCE_MAXHP, MonsterMiscType::FORCE_MAXHP },
        { OldLoreFlag1::FRIENDS, MonsterMiscType::HAS_FRIENDS },
        { OldLoreFlag1::ESCORT, MonsterMiscType::ESCORT },
        { OldLoreFlag1::ESCORTS, MonsterMiscType::MORE_ESCORT },
    };
    const std::vector<OldFlagMapping<OldLoreFlag2, MonsterMiscType>> flag2 = {
        { OldLoreFlag2::REFLECTING, MonsterMiscType::REFLECTING },
        { OldLoreFlag2::INVISIBLE, MonsterMiscType::INVISIBLE },
        { OldLoreFlag2::COLD_BLOOD, MonsterMiscType::COLD_BLOOD },
        { OldLoreFlag2::EMPTY_MIND, MonsterMiscType::EMPTY_MIND },
        { OldLoreFlag2::WEIRD_MIND, MonsterMiscType::WEIRD_MIND },
        { OldLoreFlag2::MULTIPLY, MonsterMiscType::MULTIPLY },
        { OldLoreFlag2::REGENERATE, MonsterMiscType::REGENERATE },
        { OldLoreFlag2::POWERFUL, MonsterMiscType::POWERFUL },
        { OldLoreFlag2::ELDRITCH_HORROR, MonsterMiscType::ELDRITCH_HORROR },
    };

    if (flags1.none() && flags2.none()) {
        return;
    }

    for (const auto &mapping : flag1) {
        if (flags1.has(mapping.old_flag)) {
            record.learn_other_trait(mapping.new_flag);
        }
    }

    for (const auto &mapping : flag2) {
        if (flags2.has(mapping.old_flag)) {
            record.learn_other_trait(mapping.new_flag);
        }
    }
}

/*!
 * @brief バージョン 19 より前の地形の通り方を、今のフラグへ移す
 */
static void migrate_old_feature_flags(MonraceRecord &record, const EnumClassFlagGroup<OldLoreFlag2> &flags2)
{
    if (!loading_savefile_version_is_older_than(19)) {
        {
            auto flags = record.get_known_movements();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_movements(flags);
        }
        return;
    }

    if (flags2.has(OldLoreFlag2::PASS_WALL)) {
        record.learn_movement(MonsterFeatureType::PASS_WALL);
    }
    if (flags2.has(OldLoreFlag2::KILL_WALL)) {
        record.learn_movement(MonsterFeatureType::KILL_WALL);
    }
}

/*!
 * @brief バージョン 10 より前のオーラを、今のフラグへ移す
 */
static void migrate_old_aura_flags(MonraceRecord &record, const EnumClassFlagGroup<OldLoreFlag2> &flags2, const EnumClassFlagGroup<OldLoreFlag3> &flags3)
{
    if (!loading_savefile_version_is_older_than(10)) {
        {
            auto flags = record.get_known_auras();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_auras(flags);
        }
        return;
    }

    if (flags2.has(OldLoreFlag2::AURA_FIRE)) {
        record.learn_aura(MonsterAuraType::FIRE);
    }

    if (flags3.has(OldLoreFlag3::AURA_COLD)) {
        record.learn_aura(MonsterAuraType::COLD);
    }

    if (flags2.has(OldLoreFlag2::AURA_ELEC)) {
        record.learn_aura(MonsterAuraType::ELEC);
    }
}

/*!
 * @brief バージョン 14 より前の耐性を、今のフラグへ移す
 */
static void migrate_old_resistance_flags(MonraceRecord &record, const EnumClassFlagGroup<OldLoreResistanceFlag> &resistances)
{
    if (!loading_savefile_version_is_older_than(14)) {
        return;
    }

    const std::vector<OldFlagMapping<OldLoreResistanceFlag, MonsterResistanceType>> flag_list = {
        { OldLoreResistanceFlag::IM_ACID, MonsterResistanceType::IMMUNE_ACID },
        { OldLoreResistanceFlag::IM_ELEC, MonsterResistanceType::IMMUNE_ELEC },
        { OldLoreResistanceFlag::IM_FIRE, MonsterResistanceType::IMMUNE_FIRE },
        { OldLoreResistanceFlag::IM_COLD, MonsterResistanceType::IMMUNE_COLD },
        { OldLoreResistanceFlag::IM_POIS, MonsterResistanceType::IMMUNE_POISON },
        { OldLoreResistanceFlag::RES_LITE, MonsterResistanceType::RESIST_LITE },
        { OldLoreResistanceFlag::RES_DARK, MonsterResistanceType::RESIST_DARK },
        { OldLoreResistanceFlag::RES_NETH, MonsterResistanceType::RESIST_NETHER },
        { OldLoreResistanceFlag::RES_WATE, MonsterResistanceType::RESIST_WATER },
        { OldLoreResistanceFlag::RES_PLAS, MonsterResistanceType::RESIST_PLASMA },
        { OldLoreResistanceFlag::RES_SHAR, MonsterResistanceType::RESIST_SHARDS },
        { OldLoreResistanceFlag::RES_SOUN, MonsterResistanceType::RESIST_SOUND },
        { OldLoreResistanceFlag::RES_CHAO, MonsterResistanceType::RESIST_CHAOS },
        { OldLoreResistanceFlag::RES_NEXU, MonsterResistanceType::RESIST_NEXUS },
        { OldLoreResistanceFlag::RES_DISE, MonsterResistanceType::RESIST_DISENCHANT },
        { OldLoreResistanceFlag::RES_WALL, MonsterResistanceType::RESIST_FORCE },
        { OldLoreResistanceFlag::RES_INER, MonsterResistanceType::RESIST_INERTIA },
        { OldLoreResistanceFlag::RES_TIME, MonsterResistanceType::RESIST_TIME },
        { OldLoreResistanceFlag::RES_GRAV, MonsterResistanceType::RESIST_GRAVITY },
        { OldLoreResistanceFlag::RES_ALL, MonsterResistanceType::RESIST_ALL },
        { OldLoreResistanceFlag::RES_TELE, MonsterResistanceType::RESIST_TELEPORT },
    };

    if (resistances.none()) {
        return;
    }

    for (const auto &mapping : flag_list) {
        if (resistances.has(mapping.old_flag)) {
            record.learn_resistance(mapping.new_flag);
        }
    }
}

/*!
 * @brief バージョン 18 より前のドロップを、今のフラグへ移す
 */
static void migrate_old_drop_flags(MonraceRecord &record, const EnumClassFlagGroup<OldLoreFlag1> &flags1)
{
    if (!loading_savefile_version_is_older_than(18)) {
        {
            auto flags = record.get_known_drops();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_drops(flags);
        }
        return;
    }

    const std::vector<OldFlagMapping<OldLoreFlag1, MonsterDropType>> flag_list = {
        { OldLoreFlag1::ONLY_GOLD, MonsterDropType::ONLY_GOLD },
        { OldLoreFlag1::ONLY_ITEM, MonsterDropType::ONLY_ITEM },
        { OldLoreFlag1::DROP_GOOD, MonsterDropType::DROP_GOOD },
        { OldLoreFlag1::DROP_GREAT, MonsterDropType::DROP_GREAT },
        { OldLoreFlag1::DROP_60, MonsterDropType::DROP_60 },
        { OldLoreFlag1::DROP_90, MonsterDropType::DROP_90 },
        { OldLoreFlag1::DROP_1D2, MonsterDropType::DROP_1D2 },
        { OldLoreFlag1::DROP_2D2, MonsterDropType::DROP_2D2 },
        { OldLoreFlag1::DROP_3D2, MonsterDropType::DROP_3D2 },
        { OldLoreFlag1::DROP_4D2, MonsterDropType::DROP_4D2 },
    };

    for (const auto &mapping : flag_list) {
        if (flags1.has(mapping.old_flag)) {
            record.learn_drop(mapping.new_flag);
        }
    }
}

/*!
 * @brief バージョン 19 より前の状態異常への耐性を、今のフラグへ移す
 */
static void migrate_old_no_debuff_flags(MonraceRecord &record, const EnumClassFlagGroup<OldLoreFlag3> &flags3)
{
    if (!loading_savefile_version_is_older_than(19)) {
        return;
    }

    const std::vector<OldFlagMapping<OldLoreFlag3, MonsterResistanceType>> flag_list = {
        { OldLoreFlag3::NO_FEAR, MonsterResistanceType::NO_FEAR },
        { OldLoreFlag3::NO_STUN, MonsterResistanceType::NO_STUN },
        { OldLoreFlag3::NO_CONF, MonsterResistanceType::NO_CONF },
        { OldLoreFlag3::NO_SLEEP, MonsterResistanceType::NO_SLEEP },
    };

    for (const auto &mapping : flag_list) {
        if (flags3.has(mapping.old_flag)) {
            record.learn_resistance(mapping.new_flag);
        }
    }
}

/*!
 * @brief 旧セーブの耐性と魔法を、今のフラグへ移す
 * @param flags3_word 第3語。バージョン 1.5.0.3 より前では耐性の移し元になる
 */
static void migrate_old_resistance_and_ability_flags(MonraceDefinition &monrace, MonraceRecord &record, uint32_t flags3_word, const MonraceId r_idx)
{
    if (loading_savefile_version_is_older_than(3)) {
        auto resistance_flags = EnumClassFlagGroup<OldLoreResistanceFlag>{};
        uint32_t f4 = rd_u32b();
        uint32_t f5 = rd_u32b();
        uint32_t f6 = rd_u32b();
        if (h_older_than(1, 5, 0, 3)) {
            set_old_lore(monrace, record, flags3_word, f4, r_idx);
        } else {
            resistance_flags = flag_group_from_word<OldLoreResistanceFlag>(rd_u32b());
        }

        auto abilities = record.get_known_abilities();
        migrate_bitflag_to_flaggroup(abilities, f4, sizeof(uint32_t) * 8 * 0);
        migrate_bitflag_to_flaggroup(abilities, f5, sizeof(uint32_t) * 8 * 1);
        migrate_bitflag_to_flaggroup(abilities, f6, sizeof(uint32_t) * 8 * 2);
        record.set_known_abilities(abilities);

        migrate_old_resistance_flags(record, resistance_flags);
    } else if (loading_savefile_version_is_older_than(14)) {
        const auto resistance_flags = flag_group_from_word<OldLoreResistanceFlag>(rd_u32b());
        {
            auto flags = record.get_known_abilities();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_abilities(flags);
        }

        migrate_old_resistance_flags(record, resistance_flags);
    } else {
        {
            auto flags = record.get_known_resistances();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_resistances(flags);
        }
        {
            auto flags = record.get_known_abilities();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_abilities(flags);
        }
    }
}

/*!
 * @brief バージョン 12 より前の種族や性質を、今のフラグへ移す
 */
static void migrate_old_kind_flags(MonraceRecord &record, const EnumClassFlagGroup<OldLoreFlag1> &flags1, const EnumClassFlagGroup<OldLoreFlag2> &flags2, const EnumClassFlagGroup<OldLoreFlag3> &flags3)
{
    if (!loading_savefile_version_is_older_than(12)) {
        {
            auto flags = record.get_known_creature_kinds();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_creature_kinds(flags);
        }
        return;
    }

    const std::vector<OldFlagMapping<OldLoreFlag1, MonsterKindType>> flag1 = {
        { OldLoreFlag1::UNIQUE, MonsterKindType::UNIQUE },
    };

    const std::vector<OldFlagMapping<OldLoreFlag2, MonsterKindType>> flag2 = {
        { OldLoreFlag2::HUMAN, MonsterKindType::HUMAN },
        { OldLoreFlag2::QUANTUM, MonsterKindType::QUANTUM },
    };

    const std::vector<OldFlagMapping<OldLoreFlag3, MonsterKindType>> flag3 = {
        { OldLoreFlag3::ORC, MonsterKindType::ORC },
        { OldLoreFlag3::TROLL, MonsterKindType::TROLL },
        { OldLoreFlag3::GIANT, MonsterKindType::GIANT },
        { OldLoreFlag3::DRAGON, MonsterKindType::DRAGON },
        { OldLoreFlag3::DEMON, MonsterKindType::DEMON },
        { OldLoreFlag3::AMBERITE, MonsterKindType::AMBERITE },
        { OldLoreFlag3::ANGEL, MonsterKindType::ANGEL },
        { OldLoreFlag3::DRAGON, MonsterKindType::DRAGON },
        { OldLoreFlag3::EVIL, MonsterKindType::EVIL },
        { OldLoreFlag3::GOOD, MonsterKindType::GOOD },
        { OldLoreFlag3::ANIMAL, MonsterKindType::ANIMAL },
        { OldLoreFlag3::UNDEAD, MonsterKindType::UNDEAD },
    };

    for (const auto &mapping : flag1) {
        if (flags1.has(mapping.old_flag)) {
            record.learn_creature_kind(mapping.new_flag);
        }
    }

    for (const auto &mapping : flag2) {
        if (flags2.has(mapping.old_flag)) {
            record.learn_creature_kind(mapping.new_flag);
        }
    }

    for (const auto &mapping : flag3) {
        if (flags3.has(mapping.old_flag)) {
            record.learn_creature_kind(mapping.new_flag);
        }
    }
}

/*!
 * @brief バージョン 11 より前の習性を、今のフラグへ移す
 */
static void migrate_old_behavior_flags(MonraceRecord &record, const EnumClassFlagGroup<OldLoreFlag1> &flags1, const EnumClassFlagGroup<OldLoreFlag2> &flags2)
{
    if (!loading_savefile_version_is_older_than(11)) {
        {
            auto flags = record.get_known_habits();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_habits(flags);
        }
        return;
    }

    const std::vector<OldFlagMapping<OldLoreFlag1, MonsterBehaviorType>> flag1 = {
        { OldLoreFlag1::NEVER_BLOW, MonsterBehaviorType::NEVER_BLOW },
        { OldLoreFlag1::NEVER_MOVE, MonsterBehaviorType::NEVER_MOVE },
        { OldLoreFlag1::RAND_25, MonsterBehaviorType::RAND_MOVE_25 },
        { OldLoreFlag1::RAND_50, MonsterBehaviorType::RAND_MOVE_50 },
    };

    const std::vector<OldFlagMapping<OldLoreFlag2, MonsterBehaviorType>> flag2 = {
        { OldLoreFlag2::OPEN_DOOR, MonsterBehaviorType::OPEN_DOOR },
        { OldLoreFlag2::BASH_DOOR, MonsterBehaviorType::BASH_DOOR },
        { OldLoreFlag2::MOVE_BODY, MonsterBehaviorType::MOVE_BODY },
        { OldLoreFlag2::KILL_BODY, MonsterBehaviorType::KILL_BODY },
        { OldLoreFlag2::TAKE_ITEM, MonsterBehaviorType::TAKE_ITEM },
        { OldLoreFlag2::KILL_ITEM, MonsterBehaviorType::KILL_ITEM },
        { OldLoreFlag2::STUPID, MonsterBehaviorType::STUPID },
        { OldLoreFlag2::SMART, MonsterBehaviorType::SMART },
    };

    for (const auto &mapping : flag1) {
        if (flags1.has(mapping.old_flag)) {
            record.learn_habit(mapping.new_flag);
        }
    }

    for (const auto &mapping : flag2) {
        if (flags2.has(mapping.old_flag)) {
            record.learn_habit(mapping.new_flag);
        }
    }
}

/*!
 * @brief モンスターの思い出を読み込む / Read the monster lore
 * @param r_ptr 読み込み先モンスター種族情報へのポインタ
 * @param r_idx 読み込み先モンスターID(種族特定用)
 */
static void rd_lore(MonraceDefinition &monrace, const MonraceId r_idx)
{
    auto &records = MonraceRecords::get_instance();
    records.set_seen_count(r_idx, rd_s16b());
    const auto killed_player_count = rd_s16b();
    const auto witnessed_kills_this_game = rd_s16b();
    int kills_this_game;
    if (h_older_than(1, 7, 0, 5)) {
        kills_this_game = witnessed_kills_this_game;
    } else {
        kills_this_game = rd_s16b();
    }
    const auto kills_all_games = rd_s16b();
    const auto woken_count = rd_byte();
    const auto unnoticed_count = rd_byte();
    const auto knows_evolution = rd_byte() > 0;
    if (loading_savefile_version_is_older_than(6)) {
        // バージョン 6 より前は、進化の直後に未使用の 1 バイトがある.
        strip_bytes(1);
    }

    const auto most_gold_dropped = rd_byte();
    const auto most_items_dropped = rd_byte();

    strip_bytes(1);
    const auto seen_spell_kinds_count = rd_byte();
    const auto seen_blow_0 = rd_byte();
    const auto seen_blow_1 = rd_byte();
    const auto seen_blow_2 = rd_byte();
    const auto seen_blow_3 = rd_byte();
    if (r_idx != MonraceId::PLAYER) {
        auto &record = records.get_record(r_idx);
        record.set_killed_player_count(killed_player_count);
        record.set_witnessed_kills_this_game(witnessed_kills_this_game);
        record.set_kills_this_game(kills_this_game);
        record.set_kills_all_games(kills_all_games);
        record.set_woken_count(woken_count);
        record.set_unnoticed_count(unnoticed_count);
        record.set_knows_evolution(knows_evolution);
        record.set_most_gold_dropped(most_gold_dropped);
        record.set_most_items_dropped(most_items_dropped);
        record.set_seen_spell_kinds_count(seen_spell_kinds_count);
        record.set_seen_blows_count(0, seen_blow_0);
        record.set_seen_blows_count(1, seen_blow_1);
        record.set_seen_blows_count(2, seen_blow_2);
        record.set_seen_blows_count(3, seen_blow_3);
    }

    MonraceRecord unused_record;
    auto &record = r_idx == MonraceId::PLAYER ? unused_record : records.get_record(r_idx);

    if (loading_savefile_version_is_older_than(21)) {
        const auto flags1 = flag_group_from_word<OldLoreFlag1>(rd_u32b());
        const auto flags2 = flag_group_from_word<OldLoreFlag2>(rd_u32b());
        const auto flags3_word = rd_u32b();
        const auto flags3 = flag_group_from_word<OldLoreFlag3>(flags3_word);

        migrate_old_no_debuff_flags(record, flags3);
        migrate_old_resistance_and_ability_flags(monrace, record, flags3_word, r_idx);
        migrate_old_aura_flags(record, flags2, flags3);
        migrate_old_behavior_flags(record, flags1, flags2);
        migrate_old_kind_flags(record, flags1, flags2, flags3);
        migrate_old_drop_flags(record, flags1);
        migrate_old_feature_flags(record, flags2);
        if (!loading_savefile_version_is_older_than(20)) {
            {
                auto flags = record.get_known_special_traits();
                rd_FlagGroup(flags, rd_byte);
                record.set_known_special_traits(flags);
            }
        }
        migrate_old_misc_flags(record, flags1, flags2);
    } else {
        {
            auto flags = record.get_known_resistances();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_resistances(flags);
        }
        {
            auto flags = record.get_known_abilities();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_abilities(flags);
        }
        {
            auto flags = record.get_known_auras();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_auras(flags);
        }
        {
            auto flags = record.get_known_habits();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_habits(flags);
        }
        {
            auto flags = record.get_known_creature_kinds();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_creature_kinds(flags);
        }
        {
            auto flags = record.get_known_drops();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_drops(flags);
        }
        {
            auto flags = record.get_known_movements();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_movements(flags);
        }
        {
            auto flags = record.get_known_special_traits();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_special_traits(flags);
        }
        {
            auto flags = record.get_known_other_traits();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_other_traits(flags);
        }
    }

    monrace.max_num = rd_byte();
    monrace.floor_id = rd_s16b();

    if (!loading_savefile_version_is_older_than(4)) {
        record.set_defeat_level(rd_s16b());
        record.set_defeat_time(rd_u32b());
    }

    strip_bytes(1);

    record.retain_known_resistances(monrace.resistance_flags);
    record.retain_known_abilities(monrace.ability_flags);
    record.retain_known_auras(monrace.aura_flags);
    record.retain_known_habits(monrace.behavior_flags);
    record.retain_known_drops(monrace.drop_flags);
    record.retain_known_creature_kinds(monrace.kind_flags);
    record.retain_known_movements(monrace.feature_flags);
    record.retain_known_special_traits(monrace.special_flags);
    record.retain_known_other_traits(monrace.misc_flags);
}

void load_lore()
{
    auto &monraces = MonraceList::get_instance();
    const auto monraces_size = monraces.size();
    const auto loading_max_monrace_id = rd_u16b();
    MonraceDefinition dummy;
    for (size_t i = 0; i < loading_max_monrace_id; i++) {
        const auto monrace_id = static_cast<MonraceId>(i);
        auto &monrace = i < monraces_size ? monraces.get_monrace(monrace_id) : dummy;
        rd_lore(monrace, monrace_id);
    }

    for (size_t i = loading_max_monrace_id; i < monraces_size; i++) {
        const auto monrace_id = i2enum<MonraceId>(i);
        auto &monrace = monraces.get_monrace(monrace_id);
        monrace.reset_max_number();
    }

    load_note(_("モンスターの思い出をロードしました", "Loaded Monster Memory"));
}
