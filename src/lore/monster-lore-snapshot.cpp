/*!
 * @file monster-lore-snapshot.cpp
 * @brief モンスターの思い出の表示を決める値の写し
 */

#include "lore/monster-lore-snapshot.h"
#include "game-option/cheat-options.h"
#include "game-option/text-display-options.h"
#include "system/gamevalue.h"
#include "system/monrace/monrace-populations.h"
#include "system/monrace/monrace-records.h"
#include "system/player/player-level.h"
#include "world/world.h"

/*!
 * @brief 思い出の表示を決める今の値を写す
 * @param monrace 思い出を表示するモンスター種族
 * @details 種族の種別は倒した数と定義から表示するので、知っている種族のフラグは写さない
 * (種族の種別は倒した数と定義から表示する)。
 * 魔法の威力の計算には破滅の手で HP を使うが、思い出の破滅の手の威力は固定の文言 (40%-60%) なので、HP も写さない。
 */
MonsterLoreSnapshot::MonsterLoreSnapshot(const MonraceDefinition &monrace)
    : monrace_id(monrace.idx)
    , is_wizard(AngbandWorld::get_instance().wizard)
    , knows_everything(cheat_know)
    , shows_summary(show_lore_summary)
    , shows_depth_in_feet(depth_in_feet)
    , has_been_seen(MonraceRecords::get_instance().has_been_seen(monrace.idx))
    , max_num(MonracePopulations::get_instance().get_population(monrace.idx).get_max_number())
{
    auto &pl = PlayerLevel::get_instance();
    this->player_level = pl.current();
    this->player_max_level = pl.max_level();
    const auto &record = MonraceRecords::get_instance().get_record(monrace.idx);
    this->killed_player_count = record.get_killed_player_count();
    this->witnessed_kills_this_game = record.get_witnessed_kills_this_game();
    this->kills_this_game = record.get_kills_this_game();
    this->kills_all_games = record.get_kills_all_games();
    this->woken_count = record.get_woken_count();
    this->unnoticed_count = record.get_unnoticed_count();
    this->knows_evolution = record.knows_evolution();
    this->most_gold_dropped = record.get_most_gold_dropped();
    this->most_items_dropped = record.get_most_items_dropped();
    this->seen_spell_kinds_count = record.get_seen_spell_kinds_count();
    this->known_abilities = record.get_known_abilities();
    this->known_auras = record.get_known_auras();
    this->known_habits = record.get_known_habits();
    this->known_resistances = record.get_known_resistances();
    this->known_drops = record.get_known_drops();
    this->known_movements = record.get_known_movements();
    this->known_special_traits = record.get_known_special_traits();
    this->known_other_traits = record.get_known_other_traits();
    for (auto blow_index = 0; blow_index < MAX_NUM_BLOWS; ++blow_index) {
        this->seen_blows_count[blow_index] = record.get_seen_blows_count(blow_index);
    }
}
