#pragma once

#include "lore/lore-calculator.h"
#include <span>

struct lore_type;
class PlayerType;
std::span<const MonsterAbilityLabel> get_breath_labels();
void set_breath_types(PlayerType *player_ptr, lore_type *lore_ptr);
void set_ball_types(PlayerType *player_ptr, lore_type *lore_ptr);
void set_particular_types(PlayerType *player_ptr, lore_type *lore_ptr);
void set_bolt_types(PlayerType *player_ptr, lore_type *lore_ptr);
void set_status_types(PlayerType *player_ptr, lore_type *lore_ptr);
void set_teleport_types(PlayerType *player_ptr, lore_type *lore_ptr);
void set_floor_types(PlayerType *player_ptr, lore_type *lore_ptr);
void set_summon_types(PlayerType *player_ptr, lore_type *lore_ptr);
