/*!
 * @file lore-loader.cpp
 * @brief モンスターの思い出のロード
 */

#include "load/lore-loader.h"
#include "game-option/runtime-arguments.h"
#include "load/angband-version-comparer.h"
#include "load/load-util.h"
#include "load/old/load-v1-5-0.h"
#include "load/savedata-old-flag-types.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-records.h"
#include "system/system-variables.h"
#include "util/bit-flags-calculator.h"
#include "util/enum-converter.h"

static void migrate_old_misc_flags(MonraceRecord &record, BIT_FLAGS old_flags1, BIT_FLAGS old_flags2)
{
    if (!loading_savefile_version_is_older_than(20)) {
        {
            auto flags = record.get_known_other_traits();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_other_traits(flags);
        }
        return;
    }

    constexpr auto SIZE_OF_RF1 = 6;
    struct flag_list_ver20 {
        SavedataLoreOlderThan20FlagType old_flag;
        MonsterMiscType flag;
    };
    const std::vector<flag_list_ver20> flag_list = {
        { SavedataLoreOlderThan20FlagType::RF1_QUESTOR, MonsterMiscType::QUESTOR },
        { SavedataLoreOlderThan20FlagType::RF1_FORCE_DEPTH, MonsterMiscType::FORCE_DEPTH },
        { SavedataLoreOlderThan20FlagType::RF1_FORCE_MAXHP, MonsterMiscType::FORCE_MAXHP },
        { SavedataLoreOlderThan20FlagType::RF1_FRIENDS, MonsterMiscType::HAS_FRIENDS },
        { SavedataLoreOlderThan20FlagType::RF1_ESCORT, MonsterMiscType::ESCORT },
        { SavedataLoreOlderThan20FlagType::RF1_ESCORTS, MonsterMiscType::MORE_ESCORT },
        { SavedataLoreOlderThan20FlagType::RF2_REFLECTING, MonsterMiscType::REFLECTING },
        { SavedataLoreOlderThan20FlagType::RF2_INVISIBLE, MonsterMiscType::INVISIBLE },
        { SavedataLoreOlderThan20FlagType::RF2_COLD_BLOOD, MonsterMiscType::COLD_BLOOD },
        { SavedataLoreOlderThan20FlagType::RF2_EMPTY_MIND, MonsterMiscType::EMPTY_MIND },
        { SavedataLoreOlderThan20FlagType::RF2_WEIRD_MIND, MonsterMiscType::WEIRD_MIND },
        { SavedataLoreOlderThan20FlagType::RF2_MULTIPLY, MonsterMiscType::MULTIPLY },
        { SavedataLoreOlderThan20FlagType::RF2_REGENERATE, MonsterMiscType::REGENERATE },
        { SavedataLoreOlderThan20FlagType::RF2_POWERFUL, MonsterMiscType::POWERFUL },
        { SavedataLoreOlderThan20FlagType::RF2_ELDRITCH_HORROR, MonsterMiscType::ELDRITCH_HORROR },
    };

    if (old_flags1 == 0 && old_flags2 == 0) {
        return;
    }

    for (uint16_t i = 0; i < flag_list.size(); i++) {
        const auto &f = flag_list[i];
        if (i < SIZE_OF_RF1) {
            if (any_bits(old_flags1, f.old_flag)) {
                record.learn_other_trait(f.flag);
            }
        } else {
            if (any_bits(old_flags2, f.old_flag)) {
                record.learn_other_trait(f.flag);
            }
        }
    }
}

static void migrate_old_feature_flags(MonraceRecord &record, BIT_FLAGS old_flags)
{
    if (!loading_savefile_version_is_older_than(19)) {
        {
            auto flags = record.get_known_movements();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_movements(flags);
        }
        return;
    }

    if (any_bits(old_flags, enum2i(SavedataLoreOlderThan19FlagType::RF2_PASS_WALL))) {
        record.learn_movement(MonsterFeatureType::PASS_WALL);
    }
    if (any_bits(old_flags, enum2i(SavedataLoreOlderThan19FlagType::RF2_KILL_WALL))) {
        record.learn_movement(MonsterFeatureType::KILL_WALL);
    }
}

static void migrate_old_aura_flags(MonraceRecord &record, BIT_FLAGS old_flags2, BIT_FLAGS old_flags3)
{
    if (!loading_savefile_version_is_older_than(10)) {
        {
            auto flags = record.get_known_auras();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_auras(flags);
        }
        return;
    }

    if (any_bits(old_flags2, SavedataLoreOlderThan10FlagType::AURA_FIRE_OLD)) {
        record.learn_aura(MonsterAuraType::FIRE);
    }

    if (any_bits(old_flags3, SavedataLoreOlderThan10FlagType::AURA_COLD_OLD)) {
        record.learn_aura(MonsterAuraType::COLD);
    }

    if (any_bits(old_flags2, SavedataLoreOlderThan10FlagType::AURA_ELEC_OLD)) {
        record.learn_aura(MonsterAuraType::ELEC);
    }
}

static void migrate_old_resistance_flags(MonraceRecord &record, BIT_FLAGS old_flags)
{
    if (!loading_savefile_version_is_older_than(14)) {
        return;
    }

    struct flag_list_ver14 {
        SavedataLoreOlderThan14FlagType old_flag;
        MonsterResistanceType flag;
    };
    const std::vector<flag_list_ver14> flag_list = {
        { SavedataLoreOlderThan14FlagType::RFR_IM_ACID, MonsterResistanceType::IMMUNE_ACID },
        { SavedataLoreOlderThan14FlagType::RFR_IM_ELEC, MonsterResistanceType::IMMUNE_ELEC },
        { SavedataLoreOlderThan14FlagType::RFR_IM_FIRE, MonsterResistanceType::IMMUNE_FIRE },
        { SavedataLoreOlderThan14FlagType::RFR_IM_COLD, MonsterResistanceType::IMMUNE_COLD },
        { SavedataLoreOlderThan14FlagType::RFR_IM_POIS, MonsterResistanceType::IMMUNE_POISON },
        { SavedataLoreOlderThan14FlagType::RFR_RES_LITE, MonsterResistanceType::RESIST_LITE },
        { SavedataLoreOlderThan14FlagType::RFR_RES_DARK, MonsterResistanceType::RESIST_DARK },
        { SavedataLoreOlderThan14FlagType::RFR_RES_NETH, MonsterResistanceType::RESIST_NETHER },
        { SavedataLoreOlderThan14FlagType::RFR_RES_WATE, MonsterResistanceType::RESIST_WATER },
        { SavedataLoreOlderThan14FlagType::RFR_RES_PLAS, MonsterResistanceType::RESIST_PLASMA },
        { SavedataLoreOlderThan14FlagType::RFR_RES_SHAR, MonsterResistanceType::RESIST_SHARDS },
        { SavedataLoreOlderThan14FlagType::RFR_RES_SOUN, MonsterResistanceType::RESIST_SOUND },
        { SavedataLoreOlderThan14FlagType::RFR_RES_CHAO, MonsterResistanceType::RESIST_CHAOS },
        { SavedataLoreOlderThan14FlagType::RFR_RES_NEXU, MonsterResistanceType::RESIST_NEXUS },
        { SavedataLoreOlderThan14FlagType::RFR_RES_DISE, MonsterResistanceType::RESIST_DISENCHANT },
        { SavedataLoreOlderThan14FlagType::RFR_RES_WALL, MonsterResistanceType::RESIST_FORCE },
        { SavedataLoreOlderThan14FlagType::RFR_RES_INER, MonsterResistanceType::RESIST_INERTIA },
        { SavedataLoreOlderThan14FlagType::RFR_RES_TIME, MonsterResistanceType::RESIST_TIME },
        { SavedataLoreOlderThan14FlagType::RFR_RES_GRAV, MonsterResistanceType::RESIST_GRAVITY },
        { SavedataLoreOlderThan14FlagType::RFR_RES_ALL, MonsterResistanceType::RESIST_ALL },
        { SavedataLoreOlderThan14FlagType::RFR_RES_TELE, MonsterResistanceType::RESIST_TELEPORT }
    };

    if (old_flags == 0) {
        return;
    }

    for (const auto &f : flag_list) {
        if (any_bits(old_flags, f.old_flag)) {
            record.learn_resistance(f.flag);
        }
    }
}

static void migrate_old_drop_flags(MonraceRecord &record, BIT_FLAGS old_flags1)
{
    if (!loading_savefile_version_is_older_than(18)) {
        {
            auto flags = record.get_known_drops();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_drops(flags);
        }
        return;
    }

    struct flag_list_ver18 {
        SavedataLoreOlderThan18FlagType old_flag;
        MonsterDropType flag;
    };

    std::vector<flag_list_ver18> flag_list = {
        { SavedataLoreOlderThan18FlagType::RF1_ONLY_GOLD, MonsterDropType::ONLY_GOLD },
        { SavedataLoreOlderThan18FlagType::RF1_ONLY_ITEM, MonsterDropType::ONLY_ITEM },
        { SavedataLoreOlderThan18FlagType::RF1_DROP_GOOD, MonsterDropType::DROP_GOOD },
        { SavedataLoreOlderThan18FlagType::RF1_DROP_GREAT, MonsterDropType::DROP_GREAT },
        { SavedataLoreOlderThan18FlagType::RF1_DROP_60, MonsterDropType::DROP_60 },
        { SavedataLoreOlderThan18FlagType::RF1_DROP_90, MonsterDropType::DROP_90 },
        { SavedataLoreOlderThan18FlagType::RF1_DROP_1D2, MonsterDropType::DROP_1D2 },
        { SavedataLoreOlderThan18FlagType::RF1_DROP_2D2, MonsterDropType::DROP_2D2 },
        { SavedataLoreOlderThan18FlagType::RF1_DROP_3D2, MonsterDropType::DROP_3D2 },
        { SavedataLoreOlderThan18FlagType::RF1_DROP_4D2, MonsterDropType::DROP_4D2 },
    };

    for (const auto &l : flag_list) {
        if (any_bits(old_flags1, enum2i(l.old_flag))) {
            record.learn_drop(l.flag);
        }
    }
}

static void migrate_old_no_debuff_flags(MonraceRecord &record, BIT_FLAGS old_flags3)
{
    if (!loading_savefile_version_is_older_than(19)) {
        return;
    }

    struct flag_list_ver19 {
        SavedataLoreOlderThan19FlagType_No_Debuff old_flag;
        MonsterResistanceType flag;
    };

    const std::vector<flag_list_ver19> flag_list = {
        { SavedataLoreOlderThan19FlagType_No_Debuff::RF3_NO_FEAR, MonsterResistanceType::NO_FEAR },
        { SavedataLoreOlderThan19FlagType_No_Debuff::RF3_NO_STUN, MonsterResistanceType::NO_STUN },
        { SavedataLoreOlderThan19FlagType_No_Debuff::RF3_NO_CONF, MonsterResistanceType::NO_CONF },
        { SavedataLoreOlderThan19FlagType_No_Debuff::RF3_NO_SLEEP, MonsterResistanceType::NO_SLEEP },
    };

    for (const auto &l : flag_list) {
        if (any_bits(old_flags3, l.old_flag)) {
            record.learn_resistance(l.flag);
        }
    }
}

static void migrate_old_resistance_and_ability_flags(MonraceDefinition &monrace, MonraceRecord &record, BIT_FLAGS f3, const MonraceId r_idx)
{
    if (loading_savefile_version_is_older_than(3)) {
        BIT_FLAGS r_flagsr = 0;
        uint32_t f4 = rd_u32b();
        uint32_t f5 = rd_u32b();
        uint32_t f6 = rd_u32b();
        if (h_older_than(1, 5, 0, 3)) {
            set_old_lore(monrace, record, f3, f4, r_idx);
        } else {
            r_flagsr = rd_u32b();
        }

        auto abilities = record.get_known_abilities();
        migrate_bitflag_to_flaggroup(abilities, f4, sizeof(uint32_t) * 8 * 0);
        migrate_bitflag_to_flaggroup(abilities, f5, sizeof(uint32_t) * 8 * 1);
        migrate_bitflag_to_flaggroup(abilities, f6, sizeof(uint32_t) * 8 * 2);
        record.set_known_abilities(abilities);

        migrate_old_resistance_flags(record, r_flagsr);
    } else if (loading_savefile_version_is_older_than(14)) {
        BIT_FLAGS r_flagsr = rd_u32b();
        {
            auto flags = record.get_known_abilities();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_abilities(flags);
        }

        migrate_old_resistance_flags(record, r_flagsr);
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

static void migrate_old_kind_flags(MonraceRecord &record, BIT_FLAGS old_flags1, BIT_FLAGS old_flags2, BIT_FLAGS old_flags3)
{
    if (!loading_savefile_version_is_older_than(12)) {
        {
            auto flags = record.get_known_creature_kinds();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_creature_kinds(flags);
        }
        return;
    }

    struct flag_list_ver12 {
        SavedataLoreOlderThan12FlagType check_flag;
        MonsterKindType flag;
    };

    const std::vector<flag_list_ver12> flag1 = {
        { SavedataLoreOlderThan12FlagType::RF1_UNIQUE, MonsterKindType::UNIQUE },
    };

    const std::vector<flag_list_ver12> flag2 = {
        { SavedataLoreOlderThan12FlagType::RF2_HUMAN, MonsterKindType::HUMAN },
        { SavedataLoreOlderThan12FlagType::RF2_QUANTUM, MonsterKindType::QUANTUM },
    };

    const std::vector<flag_list_ver12> flag3 = {
        { SavedataLoreOlderThan12FlagType::RF3_ORC, MonsterKindType::ORC },
        { SavedataLoreOlderThan12FlagType::RF3_TROLL, MonsterKindType::TROLL },
        { SavedataLoreOlderThan12FlagType::RF3_GIANT, MonsterKindType::GIANT },
        { SavedataLoreOlderThan12FlagType::RF3_DRAGON, MonsterKindType::DRAGON },
        { SavedataLoreOlderThan12FlagType::RF3_DEMON, MonsterKindType::DEMON },
        { SavedataLoreOlderThan12FlagType::RF3_AMBERITE, MonsterKindType::AMBERITE },
        { SavedataLoreOlderThan12FlagType::RF3_ANGEL, MonsterKindType::ANGEL },
        { SavedataLoreOlderThan12FlagType::RF3_DRAGON, MonsterKindType::DRAGON },
        { SavedataLoreOlderThan12FlagType::RF3_EVIL, MonsterKindType::EVIL },
        { SavedataLoreOlderThan12FlagType::RF3_GOOD, MonsterKindType::GOOD },
        { SavedataLoreOlderThan12FlagType::RF3_ANIMAL, MonsterKindType::ANIMAL },
        { SavedataLoreOlderThan12FlagType::RF3_UNDEAD, MonsterKindType::UNDEAD },

    };

    for (const auto &f : flag1) {
        if (any_bits(old_flags1, f.check_flag)) {
            record.learn_creature_kind(f.flag);
        }
    }

    for (const auto &f : flag2) {
        if (any_bits(old_flags2, f.check_flag)) {
            record.learn_creature_kind(f.flag);
        }
    }

    for (const auto &f : flag3) {
        if (any_bits(old_flags3, f.check_flag)) {
            record.learn_creature_kind(f.flag);
        }
    }
}

static void migrate_old_behavior_flags(MonraceRecord &record, BIT_FLAGS old_flags1, BIT_FLAGS old_flags2)
{
    if (!loading_savefile_version_is_older_than(11)) {
        {
            auto flags = record.get_known_habits();
            rd_FlagGroup(flags, rd_byte);
            record.set_known_habits(flags);
        }
        return;
    }

    struct flag_list_ver11 {
        SavedataLoreOlderThan11FlagType check_flag;
        MonsterBehaviorType flag;
    };

    const std::vector<flag_list_ver11> flag1 = {
        { SavedataLoreOlderThan11FlagType::RF1_NEVER_BLOW, MonsterBehaviorType::NEVER_BLOW },
        { SavedataLoreOlderThan11FlagType::RF1_NEVER_MOVE, MonsterBehaviorType::NEVER_MOVE },
        { SavedataLoreOlderThan11FlagType::RF1_RAND_25, MonsterBehaviorType::RAND_MOVE_25 },
        { SavedataLoreOlderThan11FlagType::RF1_RAND_50, MonsterBehaviorType::RAND_MOVE_50 },
    };

    const std::vector<flag_list_ver11> flag2 = {
        { SavedataLoreOlderThan11FlagType::RF2_OPEN_DOOR, MonsterBehaviorType::OPEN_DOOR },
        { SavedataLoreOlderThan11FlagType::RF2_BASH_DOOR, MonsterBehaviorType::BASH_DOOR },
        { SavedataLoreOlderThan11FlagType::RF2_MOVE_BODY, MonsterBehaviorType::MOVE_BODY },
        { SavedataLoreOlderThan11FlagType::RF2_KILL_BODY, MonsterBehaviorType::KILL_BODY },
        { SavedataLoreOlderThan11FlagType::RF2_TAKE_ITEM, MonsterBehaviorType::TAKE_ITEM },
        { SavedataLoreOlderThan11FlagType::RF2_KILL_ITEM, MonsterBehaviorType::KILL_ITEM },
        { SavedataLoreOlderThan11FlagType::RF2_STUPID, MonsterBehaviorType::STUPID },
        { SavedataLoreOlderThan11FlagType::RF2_SMART, MonsterBehaviorType::SMART },
    };

    for (const auto &f : flag1) {
        if (any_bits(old_flags1, f.check_flag)) {
            record.learn_habit(f.flag);
        }
    }

    for (const auto &f : flag2) {
        if (any_bits(old_flags2, f.check_flag)) {
            record.learn_habit(f.flag);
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
        auto r_flags1 = rd_u32b();
        auto r_flags2 = rd_u32b();
        auto r_flags3 = rd_u32b();

        migrate_old_no_debuff_flags(record, r_flags3);
        migrate_old_resistance_and_ability_flags(monrace, record, r_flags3, r_idx);
        migrate_old_aura_flags(record, r_flags2, r_flags3);
        migrate_old_behavior_flags(record, r_flags1, r_flags2);
        migrate_old_kind_flags(record, r_flags1, r_flags2, r_flags3);
        migrate_old_drop_flags(record, r_flags1);
        migrate_old_feature_flags(record, r_flags2);
        if (!loading_savefile_version_is_older_than(20)) {
            {
                auto flags = record.get_known_special_traits();
                rd_FlagGroup(flags, rd_byte);
                record.set_known_special_traits(flags);
            }
        }
        migrate_old_misc_flags(record, r_flags1, r_flags2);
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
