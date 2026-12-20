/*!
 * @file monster-lore-snapshot.h
 * @brief モンスターの思い出の表示を決める値の写し
 * @details
 * 思い出 (倒した数、知っている耐性・呪文・打撃、警戒度など) は書き換える箇所が多く、
 * 書き換えるたびに思い出のサブウィンドウの描き直しを要求すると漏れやすい。
 * そこで表示したときの値を写しておき、今の値と比べて描き直すかを決める。
 */

#pragma once

#include "system/enums/monrace/monrace-id.h"
#include "system/gamevalue.h"
#include "system/monrace/monrace-definition.h"
#include <array>

class PlayerType;
class MonsterLoreSnapshot {
public:
    MonsterLoreSnapshot(const PlayerType &player, const MonraceDefinition &monrace);

    bool operator==(const MonsterLoreSnapshot &other) const = default;

private:
    MonraceId monrace_id{};
    PLAYER_LEVEL player_level = 0; //!< 経験値の説明に使う
    PLAYER_LEVEL player_max_level = 0; //!< 経験値の計算に使う
    bool is_wizard = false; //!< ウィザードモードなら種族の番号を表示する
    bool knows_everything = false; //!< cheat_know なら全ての思い出を表示する
    bool shows_summary = false; //!< show_lore_summary なら要約を表示する
    bool shows_depth_in_feet = false; //!< depth_in_feet なら出現する階をフィートで表示する
    bool has_been_seen = false; //!< オベロンと混沌のサーペントで、倒したい衝動の説明に使う
    MONSTER_NUMBER max_num = 0; //!< ユニークの生死やナズグルの残りの数の説明に使う
    int killed_player_count = 0;
    int witnessed_kills_this_game = 0;
    int kills_this_game = 0;
    int kills_all_games = 0;
    uint8_t woken_count = 0;
    uint8_t unnoticed_count = 0;
    bool knows_evolution = false;
    int most_gold_dropped = 0;
    int most_items_dropped = 0;
    uint8_t seen_spell_kinds_count = 0;
    std::array<uint8_t, MAX_NUM_BLOWS> seen_blows_count{};
    EnumClassFlagGroup<MonsterAbilityType> known_abilities;
    EnumClassFlagGroup<MonsterAuraType> known_auras;
    EnumClassFlagGroup<MonsterBehaviorType> known_habits;
    EnumClassFlagGroup<MonsterResistanceType> known_resistances;
    EnumClassFlagGroup<MonsterDropType> known_drops;
    EnumClassFlagGroup<MonsterFeatureType> known_movements;
    EnumClassFlagGroup<MonsterSpecialType> known_special_traits;
    EnumClassFlagGroup<MonsterMiscType> known_other_traits;
};
