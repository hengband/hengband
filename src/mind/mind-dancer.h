#pragma once

#include <tl/optional.hpp>

enum class MindDancerType : int;
class PlayerType;
bool cast_dancer_spell(PlayerType *player_ptr, MindDancerType spell);
tl::optional<int> get_dancer_spell_energy(MindDancerType spell);
