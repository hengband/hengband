/*!
 * @file monster-lore-snapshot.cpp
 * @brief モンスターの思い出の表示を決める値の写し
 */

#include "lore/monster-lore-snapshot.h"
#include "game-option/cheat-options.h"
#include "game-option/text-display-options.h"
#include "system/monrace/monrace-records.h"
#include "system/player-type-definition.h"
#include "world/world.h"

/*!
 * @brief 思い出の表示を決める今の値を写す
 * @param player プレイヤーへの参照
 * @param monrace 思い出を表示するモンスター種族
 * @details 種族の思い出 (r_*) のうち、表示に使わない r_kind_flags は写さない
 * (種族の種別は倒した数と定義から表示する)。
 * 魔法の威力の計算には破滅の手で HP を使うが、思い出の破滅の手の威力は固定の文言 (40%-60%) なので、HP も写さない。
 */
MonsterLoreSnapshot::MonsterLoreSnapshot(const PlayerType &player, const MonraceDefinition &monrace)
    : monrace_id(monrace.idx)
    , player_level(player.lev)
    , player_max_level(player.max_plv)
    , is_wizard(AngbandWorld::get_instance().wizard)
    , knows_everything(cheat_know)
    , shows_summary(show_lore_summary)
    , shows_depth_in_feet(depth_in_feet)
    , has_been_seen(MonraceRecords::get_instance().has_been_seen(monrace.idx))
    , max_num(monrace.max_num)
    , r_ability_flags(monrace.r_ability_flags)
    , r_aura_flags(monrace.r_aura_flags)
    , r_behavior_flags(monrace.r_behavior_flags)
    , r_resistance_flags(monrace.r_resistance_flags)
    , r_drop_flags(monrace.r_drop_flags)
    , r_feature_flags(monrace.r_feature_flags)
    , r_special_flags(monrace.r_special_flags)
    , r_misc_flags(monrace.r_misc_flags)
{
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
    for (auto blow_index = 0; blow_index < MAX_NUM_BLOWS; ++blow_index) {
        this->seen_blows_count[blow_index] = record.get_seen_blows_count(blow_index);
    }
}
