/*!
 * @file mutation-attack.h
 * @date 2026/12/20
 * @brief プレイヤーの変異 (角・クチバシ・尻尾・象の鼻・触手) による打撃処理
 */

#pragma once

#include "player-attack/melee-attack-result.h"
#include "system/angband.h"
#include <span>

class MonsterEntity;
class PlayerType;

class MutationAttack {
public:
    MutationAttack(PlayerType *player_ptr, MONSTER_IDX m_idx, bool fear);
    MutationAttack(const MutationAttack &) = delete;
    MutationAttack(MutationAttack &&) = delete;
    MutationAttack &operator=(const MutationAttack &) = delete;
    MutationAttack &operator=(MutationAttack &&) = delete;

    static bool is_available(PlayerType *player_ptr);

    MeleeAttackResult execute();

private:
    /*! 変異ごとの打撃の性質 */
    struct Blow;

    PlayerType *player_ptr;
    MONSTER_IDX m_idx;
    MonsterEntity &monster;
    bool fear;
    bool mdeath = false;

    static std::span<const Blow> get_blows();

    void attack_with(const Blow &blow);
    bool hits(int bonus) const;
    int calc_damage(const Blow &blow, int bonus) const;
    void deal_damage(const Blow &blow, int damage);
};
