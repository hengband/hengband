/*!
 * @file lore-writer.cpp
 * @brief モンスターの思い出のセーブ
 */

#include "save/lore-writer.h"
#include "load/old/monster-flag-types-savefile50.h"
#include "save/save-util.h"
#include "system/monrace/monrace-populations.h"
#include "system/monrace/monrace-records.h"
#include "util/bit-flags-calculator.h"

/*!
 * @brief モンスターの思い出を書き込む / Write a "lore" record
 * @param r_idx モンスター種族ID
 */
void wr_lore(MonraceId monrace_id)
{
    const auto &monrace_records = MonraceRecords::get_instance();
    wr_s16b(monrace_records.get_seen_count(monrace_id));
    if (monrace_id == MonraceId::PLAYER) {
        wr_s16b(0);
        wr_s16b(0);
        wr_s16b(0);
        wr_s16b(0);
        wr_byte(0);
        wr_byte(0);
        wr_byte(0);
        wr_byte(0);
        wr_byte(0);
        wr_byte(0); /* unused now */
        wr_byte(0);
        wr_byte(0);
        wr_byte(0);
        wr_byte(0);
        wr_byte(0);
    } else {
        const auto &record = monrace_records.get_record(monrace_id);
        wr_s16b(static_cast<short>(record.get_killed_player_count()));
        wr_s16b(static_cast<short>(record.get_witnessed_kills_this_game()));
        wr_s16b(static_cast<short>(record.get_kills_this_game()));
        wr_s16b(static_cast<short>(record.get_kills_all_games()));
        wr_byte(record.get_woken_count());
        wr_byte(record.get_unnoticed_count());
        const uint8_t knows_evolution = record.knows_evolution() ? 1 : 0;
        wr_byte(knows_evolution);
        wr_byte(static_cast<uint8_t>(record.get_most_gold_dropped()));
        wr_byte(static_cast<uint8_t>(record.get_most_items_dropped()));
        wr_byte(0); /* unused now */
        wr_byte(record.get_seen_spell_kinds_count());
        wr_byte(record.get_seen_blows_count(0));
        wr_byte(record.get_seen_blows_count(1));
        wr_byte(record.get_seen_blows_count(2));
        wr_byte(record.get_seen_blows_count(3));
    }

    MonraceRecord empty_record;
    const auto &flag_record = monrace_id == MonraceId::PLAYER ? empty_record : monrace_records.get_record(monrace_id);
    wr_FlagGroup(flag_record.get_known_resistances(), wr_byte);
    wr_FlagGroup(flag_record.get_known_abilities(), wr_byte);
    wr_FlagGroup(flag_record.get_known_auras(), wr_byte);
    wr_FlagGroup(flag_record.get_known_habits(), wr_byte);
    wr_FlagGroup(flag_record.get_known_creature_kinds(), wr_byte);
    wr_FlagGroup(flag_record.get_known_drops(), wr_byte);
    wr_FlagGroup(flag_record.get_known_movements(), wr_byte);
    wr_FlagGroup(flag_record.get_known_special_traits(), wr_byte);
    wr_FlagGroup(flag_record.get_known_other_traits(), wr_byte);

    const auto &population = MonracePopulations::get_instance().get_population(monrace_id);
    wr_byte(static_cast<uint8_t>(population.get_max_number()));
    wr_s16b(static_cast<int16_t>(population.get_floor_id()));

    wr_s16b(flag_record.get_defeat_level());
    wr_u32b(flag_record.get_defeat_time());
    wr_byte(0);
}
