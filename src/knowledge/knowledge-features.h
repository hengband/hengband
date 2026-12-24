#pragma once

#include "system/angband.h"
#include "system/terrain/terrain-definition.h"
#include <vector>

class PlayerType;
std::vector<FEAT_IDX> collect_features();
void do_cmd_knowledge_features(bool *need_redraw, bool visual_only, IDX direct_f_idx, FeatureLighting *lighting_level);
void do_cmd_knowledge_dungeon(PlayerType *player_ptr);
