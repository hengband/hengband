#pragma once

/*!
 * @file mutation-attack.h
 * @brief プレイヤーの変異 (角・クチバシ・尻尾・象の鼻・触手) による打撃処理
 */

#include "system/angband.h"
#include <span>

class MonsterEntity;
class PlayerType;

class MutationAttack {
public:
    MutationAttack(PlayerType *player_ptr, MONSTER_IDX m_idx, bool *fear, bool *mdeath);
    MutationAttack(const MutationAttack &) = delete;
    MutationAttack(MutationAttack &&) = delete;
    MutationAttack &operator=(const MutationAttack &) = delete;
    MutationAttack &operator=(MutationAttack &&) = delete;

    static bool is_available(PlayerType *player_ptr);

    void execute();

private:
    /*! 変異ごとの打撃の性質 */
    struct Blow;

    PlayerType *player_ptr;
    MONSTER_IDX m_idx;
    MonsterEntity &monster;
    bool *fear;
    bool *mdeath;

    static std::span<const Blow> get_blows();

    void attack_with(const Blow &blow);
    bool hits(int bonus) const;
    int calc_damage(const Blow &blow, int bonus) const;
    void deal_damage(const Blow &blow, int damage);
};
