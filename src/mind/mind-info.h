/*!
 * @file mind-info.h
 * @date 2026/12/11
 * @author Habu
 * @brief 特殊能力の成功率と効果の欄の計算
 */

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

class MindCostLabel {
public:
    static std::string_view get(MindKindType use_mind);
};
