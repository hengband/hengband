#pragma once

#include "system/angband.h"
#include <string>
#include <string_view>

class PlayerType;
enum class MindKindType;

/*! 特殊技能の失敗率と消費量 */
struct MindPowerChance {
    PERCENTAGE chance; //!< 失敗率
    MANA_POINT mana_cost; //!< 消費 MP (狂戦士と忍者は消費 HP、踊り子は必要な拍)
};

MindPowerChance calc_mind_power_chance(PlayerType *player_ptr, MindKindType use_mind, int index);
std::string mindcraft_info(PlayerType *player_ptr, MindKindType use_mind, int power);
std::string_view get_mind_cost_label(MindKindType use_mind);
