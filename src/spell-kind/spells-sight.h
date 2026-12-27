/*!
 * @file spells-sight.h
 * @brief 視界とモンスター調査の魔法の定義
 */

#pragma once

#include "effect/attribute-types.h"
#include "system/angband.h"
#include <string>

//! 視界内のモンスターへ効果を与えた結果
struct SightProjectionResult {
    bool obvious = false; //!< 効力があったか
    int lost_hp = 0; //!< モンスターが失ったHPの合計
};

class MonraceDefinition;
class MonsterEntity;
class PlayerType;
SightProjectionResult project_all_los_with_result(PlayerType *player_ptr, AttributeType typ, int dam);
bool project_all_los(PlayerType *player_ptr, AttributeType typ, int dam);
bool speed_monsters(PlayerType *player_ptr);
bool slow_monsters(PlayerType *player_ptr, int power);
bool sleep_monsters(PlayerType *player_ptr, int power);
void aggravate_monsters(PlayerType *player_ptr, MONSTER_IDX src_idx);
bool banish_evil(PlayerType *player_ptr, int dist);
bool turn_undead(PlayerType *player_ptr);
bool dispel_evil(PlayerType *player_ptr, int dam);
bool dispel_good(PlayerType *player_ptr, int dam);
bool dispel_undead(PlayerType *player_ptr, int dam);
bool dispel_monsters(PlayerType *player_ptr, int dam);
bool dispel_living(PlayerType *player_ptr, int dam);
bool dispel_demons(PlayerType *player_ptr, int dam);
bool crusade(PlayerType *player_ptr);
bool confuse_monsters(PlayerType *player_ptr, int dam);
bool charm_monsters(PlayerType *player_ptr, int dam);
bool charm_animals(PlayerType *player_ptr, int dam);
bool stun_monsters(PlayerType *player_ptr, int dam);
bool stasis_monsters(PlayerType *player_ptr, int dam);
bool mindblast_monsters(PlayerType *player_ptr, int dam);
bool banish_monsters(PlayerType *player_ptr, int dist);
bool turn_evil(PlayerType *player_ptr, int dam);
bool turn_monsters(PlayerType *player_ptr, int dam);
bool deathray_monsters(PlayerType *player_ptr);
std::string probed_monster_info(PlayerType *player_ptr, MonsterEntity &monster, const MonraceDefinition &monrace);
bool probing(PlayerType *player_ptr);
