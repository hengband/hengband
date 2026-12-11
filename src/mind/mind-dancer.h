/*!
 * @file mind-dancer.h
 * @date 2026/12/11
 * @author Habu
 * @brief 踊り子の技 (足さばき・舞・決め技) の処理
 */

#pragma once

#include <tl/optional.hpp>

enum class MindDancerType : int;
class PlayerType;
bool cast_dancer_spell(PlayerType *player_ptr, MindDancerType spell);
bool choose_dance(PlayerType *player_ptr);

class MindDancer {
public:
    static tl::optional<int> get_spell_energy(MindDancerType spell);
};
