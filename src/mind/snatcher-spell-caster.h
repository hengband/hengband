/*!
 * @file snatcher-spell-caster.h
 * @date 2026/12/20
 * @brief 憑依術師が、憑依先の身体の魔法・ブレスを唱える処理
 * @details 魔法は、青魔道士・ものまね師と共通の monster_powers (消費MP・失敗率・レベル) と、
 * cast_learned_spell() を使う。魔法の選択は、現在の身体が持つ能力フラグから行う。
 */

#pragma once

#include "monster-race/race-ability-flags.h"
#include <vector>

struct monster_power;
class PlayerType;

class SnatcherSpellCaster {
public:
    explicit SnatcherSpellCaster(PlayerType *player_ptr);

    bool cast();

    static int calc_fail(PlayerType *player_ptr, const monster_power &mp, int need_mana);
    static int calc_cost(PlayerType *player_ptr, MonsterAbilityType spell, const monster_power &mp);

private:
    PlayerType *player_ptr;

    bool can_start() const;
    std::vector<MonsterAbilityType> list_spells() const;
    bool confirms_lack_of_mana(int need_mana) const;
    bool try_cast(MonsterAbilityType spell, const monster_power &mp, int need_mana) const;
    void consume_mana(int need_mana) const;
};
