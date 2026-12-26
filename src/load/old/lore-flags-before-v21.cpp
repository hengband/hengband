/*!
 * @file lore-flags-before-v21.cpp
 * @brief バージョン21より前のモンスターの思い出フラグを読む
 */

#include "load/old/lore-flags-before-v21.h"
#include "load/angband-version-comparer.h"
#include "load/load-util.h"
#include "load/old/load-v1-5-0.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "util/flag-group.h"
#include <cstdint>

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

    constexpr auto flag1 = std::to_array({
        OldFlagMapping{ OldLoreFlag1::QUESTOR, MonsterMiscType::QUESTOR },
        OldFlagMapping{ OldLoreFlag1::FORCE_DEPTH, MonsterMiscType::FORCE_DEPTH },
        OldFlagMapping{ OldLoreFlag1::FORCE_MAXHP, MonsterMiscType::FORCE_MAXHP },
        OldFlagMapping{ OldLoreFlag1::FRIENDS, MonsterMiscType::HAS_FRIENDS },
        OldFlagMapping{ OldLoreFlag1::ESCORT, MonsterMiscType::ESCORT },
        OldFlagMapping{ OldLoreFlag1::ESCORTS, MonsterMiscType::MORE_ESCORT },
    });
    constexpr auto flag2 = std::to_array({
        OldFlagMapping{ OldLoreFlag2::REFLECTING, MonsterMiscType::REFLECTING },
        OldFlagMapping{ OldLoreFlag2::INVISIBLE, MonsterMiscType::INVISIBLE },
        OldFlagMapping{ OldLoreFlag2::COLD_BLOOD, MonsterMiscType::COLD_BLOOD },
        OldFlagMapping{ OldLoreFlag2::EMPTY_MIND, MonsterMiscType::EMPTY_MIND },
        OldFlagMapping{ OldLoreFlag2::WEIRD_MIND, MonsterMiscType::WEIRD_MIND },
        OldFlagMapping{ OldLoreFlag2::MULTIPLY, MonsterMiscType::MULTIPLY },
        OldFlagMapping{ OldLoreFlag2::REGENERATE, MonsterMiscType::REGENERATE },
        OldFlagMapping{ OldLoreFlag2::POWERFUL, MonsterMiscType::POWERFUL },
        OldFlagMapping{ OldLoreFlag2::ELDRITCH_HORROR, MonsterMiscType::ELDRITCH_HORROR },
    });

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

    constexpr auto flag_list = std::to_array({
        OldFlagMapping{ OldLoreResistanceFlag::IM_ACID, MonsterResistanceType::IMMUNE_ACID },
        OldFlagMapping{ OldLoreResistanceFlag::IM_ELEC, MonsterResistanceType::IMMUNE_ELEC },
        OldFlagMapping{ OldLoreResistanceFlag::IM_FIRE, MonsterResistanceType::IMMUNE_FIRE },
        OldFlagMapping{ OldLoreResistanceFlag::IM_COLD, MonsterResistanceType::IMMUNE_COLD },
        OldFlagMapping{ OldLoreResistanceFlag::IM_POIS, MonsterResistanceType::IMMUNE_POISON },
        OldFlagMapping{ OldLoreResistanceFlag::RES_LITE, MonsterResistanceType::RESIST_LITE },
        OldFlagMapping{ OldLoreResistanceFlag::RES_DARK, MonsterResistanceType::RESIST_DARK },
        OldFlagMapping{ OldLoreResistanceFlag::RES_NETH, MonsterResistanceType::RESIST_NETHER },
        OldFlagMapping{ OldLoreResistanceFlag::RES_WATE, MonsterResistanceType::RESIST_WATER },
        OldFlagMapping{ OldLoreResistanceFlag::RES_PLAS, MonsterResistanceType::RESIST_PLASMA },
        OldFlagMapping{ OldLoreResistanceFlag::RES_SHAR, MonsterResistanceType::RESIST_SHARDS },
        OldFlagMapping{ OldLoreResistanceFlag::RES_SOUN, MonsterResistanceType::RESIST_SOUND },
        OldFlagMapping{ OldLoreResistanceFlag::RES_CHAO, MonsterResistanceType::RESIST_CHAOS },
        OldFlagMapping{ OldLoreResistanceFlag::RES_NEXU, MonsterResistanceType::RESIST_NEXUS },
        OldFlagMapping{ OldLoreResistanceFlag::RES_DISE, MonsterResistanceType::RESIST_DISENCHANT },
        OldFlagMapping{ OldLoreResistanceFlag::RES_WALL, MonsterResistanceType::RESIST_FORCE },
        OldFlagMapping{ OldLoreResistanceFlag::RES_INER, MonsterResistanceType::RESIST_INERTIA },
        OldFlagMapping{ OldLoreResistanceFlag::RES_TIME, MonsterResistanceType::RESIST_TIME },
        OldFlagMapping{ OldLoreResistanceFlag::RES_GRAV, MonsterResistanceType::RESIST_GRAVITY },
        OldFlagMapping{ OldLoreResistanceFlag::RES_ALL, MonsterResistanceType::RESIST_ALL },
        OldFlagMapping{ OldLoreResistanceFlag::RES_TELE, MonsterResistanceType::RESIST_TELEPORT },
    });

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

    constexpr auto flag_list = std::to_array({
        OldFlagMapping{ OldLoreFlag1::ONLY_GOLD, MonsterDropType::ONLY_GOLD },
        OldFlagMapping{ OldLoreFlag1::ONLY_ITEM, MonsterDropType::ONLY_ITEM },
        OldFlagMapping{ OldLoreFlag1::DROP_GOOD, MonsterDropType::DROP_GOOD },
        OldFlagMapping{ OldLoreFlag1::DROP_GREAT, MonsterDropType::DROP_GREAT },
        OldFlagMapping{ OldLoreFlag1::DROP_60, MonsterDropType::DROP_60 },
        OldFlagMapping{ OldLoreFlag1::DROP_90, MonsterDropType::DROP_90 },
        OldFlagMapping{ OldLoreFlag1::DROP_1D2, MonsterDropType::DROP_1D2 },
        OldFlagMapping{ OldLoreFlag1::DROP_2D2, MonsterDropType::DROP_2D2 },
        OldFlagMapping{ OldLoreFlag1::DROP_3D2, MonsterDropType::DROP_3D2 },
        OldFlagMapping{ OldLoreFlag1::DROP_4D2, MonsterDropType::DROP_4D2 },
    });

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

    constexpr auto flag_list = std::to_array({
        OldFlagMapping{ OldLoreFlag3::NO_FEAR, MonsterResistanceType::NO_FEAR },
        OldFlagMapping{ OldLoreFlag3::NO_STUN, MonsterResistanceType::NO_STUN },
        OldFlagMapping{ OldLoreFlag3::NO_CONF, MonsterResistanceType::NO_CONF },
        OldFlagMapping{ OldLoreFlag3::NO_SLEEP, MonsterResistanceType::NO_SLEEP },
    });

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

    constexpr auto flag1 = std::to_array({
        OldFlagMapping{ OldLoreFlag1::UNIQUE, MonsterKindType::UNIQUE },
    });

    constexpr auto flag2 = std::to_array({
        OldFlagMapping{ OldLoreFlag2::HUMAN, MonsterKindType::HUMAN },
        OldFlagMapping{ OldLoreFlag2::QUANTUM, MonsterKindType::QUANTUM },
    });

    constexpr auto flag3 = std::to_array({
        OldFlagMapping{ OldLoreFlag3::ORC, MonsterKindType::ORC },
        OldFlagMapping{ OldLoreFlag3::TROLL, MonsterKindType::TROLL },
        OldFlagMapping{ OldLoreFlag3::GIANT, MonsterKindType::GIANT },
        OldFlagMapping{ OldLoreFlag3::DRAGON, MonsterKindType::DRAGON },
        OldFlagMapping{ OldLoreFlag3::DEMON, MonsterKindType::DEMON },
        OldFlagMapping{ OldLoreFlag3::AMBERITE, MonsterKindType::AMBERITE },
        OldFlagMapping{ OldLoreFlag3::ANGEL, MonsterKindType::ANGEL },
        OldFlagMapping{ OldLoreFlag3::DRAGON, MonsterKindType::DRAGON },
        OldFlagMapping{ OldLoreFlag3::EVIL, MonsterKindType::EVIL },
        OldFlagMapping{ OldLoreFlag3::GOOD, MonsterKindType::GOOD },
        OldFlagMapping{ OldLoreFlag3::ANIMAL, MonsterKindType::ANIMAL },
        OldFlagMapping{ OldLoreFlag3::UNDEAD, MonsterKindType::UNDEAD },
    });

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

    constexpr std::array<OldFlagMapping<OldLoreFlag1, MonsterBehaviorType>, 4> flag1 = { {
        OldFlagMapping{ OldLoreFlag1::NEVER_BLOW, MonsterBehaviorType::NEVER_BLOW },
        OldFlagMapping{ OldLoreFlag1::NEVER_MOVE, MonsterBehaviorType::NEVER_MOVE },
        OldFlagMapping{ OldLoreFlag1::RAND_25, MonsterBehaviorType::RAND_MOVE_25 },
        OldFlagMapping{ OldLoreFlag1::RAND_50, MonsterBehaviorType::RAND_MOVE_50 },
    } };

    constexpr auto flag2 = std::to_array({
        OldFlagMapping{ OldLoreFlag2::OPEN_DOOR, MonsterBehaviorType::OPEN_DOOR },
        OldFlagMapping{ OldLoreFlag2::BASH_DOOR, MonsterBehaviorType::BASH_DOOR },
        OldFlagMapping{ OldLoreFlag2::MOVE_BODY, MonsterBehaviorType::MOVE_BODY },
        OldFlagMapping{ OldLoreFlag2::KILL_BODY, MonsterBehaviorType::KILL_BODY },
        OldFlagMapping{ OldLoreFlag2::TAKE_ITEM, MonsterBehaviorType::TAKE_ITEM },
        OldFlagMapping{ OldLoreFlag2::KILL_ITEM, MonsterBehaviorType::KILL_ITEM },
        OldFlagMapping{ OldLoreFlag2::STUPID, MonsterBehaviorType::STUPID },
        OldFlagMapping{ OldLoreFlag2::SMART, MonsterBehaviorType::SMART },
    });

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
 * @brief バージョン21より前のフラグ部分を読み、今の記録へ移す
 * @param monrace 読み込み先の種族定義
 * @param record 読み込み先の記録
 * @param monrace_id 種族ID。バージョン1.5.0.3より前の移し先に使う
 * @details 呼び出し前までに、打撃回数までのバイトを読み終えていること。
 */
void rd_lore_flags_before_version_21(MonraceDefinition &monrace, MonraceRecord &record, MonraceId monrace_id)
{
    const auto flags1 = flag_group_from_word<OldLoreFlag1>(rd_u32b());
    const auto flags2 = flag_group_from_word<OldLoreFlag2>(rd_u32b());
    const auto flags3_word = rd_u32b();
    const auto flags3 = flag_group_from_word<OldLoreFlag3>(flags3_word);

    migrate_old_no_debuff_flags(record, flags3);
    migrate_old_resistance_and_ability_flags(monrace, record, flags3_word, monrace_id);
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
}
