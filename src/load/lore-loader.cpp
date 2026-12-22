/*!
 * @file lore-loader.cpp
 * @brief モンスターの思い出のロード
 */

#include "load/lore-loader.h"
#include "load/angband-version-comparer.h"
#include "load/load-util.h"
#include "load/old/lore-flags-before-v21.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-populations.h"
#include "system/monrace/monrace-records.h"
#include "system/monrace/monrace-service.h"
#include "util/enum-converter.h"
#include "util/flag-group.h"

namespace {
template <typename Flag, typename Store>
void rd_known_flag_group(EnumClassFlagGroup<Flag> flags, Store store)
{
    rd_FlagGroup(flags, rd_byte);
    store(flags);
}
}

/*!
 * @brief バージョン21以降のフラグ群を読む
 * @param record 読み込み先。抵抗、魔法、オーラ、習性、種族、ドロップ、移動、特殊、その他の順
 */
static void rd_current_lore_flags(MonraceRecord &record)
{
    rd_known_flag_group(record.get_known_resistances(), [&](const auto &flags) { record.set_known_resistances(flags); });
    rd_known_flag_group(record.get_known_abilities(), [&](const auto &flags) { record.set_known_abilities(flags); });
    rd_known_flag_group(record.get_known_auras(), [&](const auto &flags) { record.set_known_auras(flags); });
    rd_known_flag_group(record.get_known_habits(), [&](const auto &flags) { record.set_known_habits(flags); });
    rd_known_flag_group(record.get_known_creature_kinds(), [&](const auto &flags) { record.set_known_creature_kinds(flags); });
    rd_known_flag_group(record.get_known_drops(), [&](const auto &flags) { record.set_known_drops(flags); });
    rd_known_flag_group(record.get_known_movements(), [&](const auto &flags) { record.set_known_movements(flags); });
    rd_known_flag_group(record.get_known_special_traits(), [&](const auto &flags) { record.set_known_special_traits(flags); });
    rd_known_flag_group(record.get_known_other_traits(), [&](const auto &flags) { record.set_known_other_traits(flags); });
}

/*!
 * @brief モンスター1体分の思い出を読み込む
 * @param monrace 知っているフラグを残すときの種族定義
 * @param r_idx 種族ID。PLAYER のときは記録を空の記録へ読み捨てる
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
        rd_lore_flags_before_version_21(monrace, record, r_idx);
    } else {
        rd_current_lore_flags(record);
    }

    const auto max_num = rd_byte();
    const auto floor_id = rd_s16b();
    if (MonraceList::get_instance().contains(r_idx)) {
        auto &population = MonracePopulations::get_instance().get_population(r_idx);
        population.set_max_number(max_num);
        population.set_floor_id(floor_id);
    }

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
        MonraceService::reset_max_number(monrace_id);
    }

    load_note(_("モンスターの思い出をロードしました", "Loaded Monster Memory"));
}
