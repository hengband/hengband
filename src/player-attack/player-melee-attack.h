/*!
 * @file player-melee-attack.h
 * @date 2026/12/20
 * @brief プレイヤーが近接攻撃をしようとするときの、攻撃の可否の判定と、攻撃方法の振り分け
 * @details 攻撃できるかを確かめ、攻撃の前後の処理 (徳・熟練度・恐怖の表示など) を行う。
 * 実際の攻撃は、状況に応じて次のクラス・関数に振り分ける。
 * - 憑依術師が武器を持たずに攻撃するとき: SnatcherBodyAttack
 * - それ以外の、武器や素手での攻撃: exe_player_attack_to_monster()
 * - 変異で得た部位による攻撃: MutationAttack
 */

#pragma once

#include "combat/combat-options-type.h"
#include "player-attack/melee-attack-result.h"
#include "system/angband.h"
#include "util/point-2d.h"
#include <string>

class MonraceDefinition;
class MonsterEntity;
class PlayerType;

class PlayerMeleeAttack {
public:
    PlayerMeleeAttack(PlayerType *player_ptr, const Pos2D &pos, combat_options mode);
    PlayerMeleeAttack(const PlayerMeleeAttack &) = delete;
    PlayerMeleeAttack(PlayerMeleeAttack &&) = delete;
    PlayerMeleeAttack &operator=(const PlayerMeleeAttack &) = delete;
    PlayerMeleeAttack &operator=(PlayerMeleeAttack &&) = delete;

    bool execute();

private:
    PlayerType *player_ptr;
    Pos2D pos;
    combat_options mode;
    MONSTER_IDX m_idx;
    MonsterEntity &monster;
    const MonraceDefinition &monrace;
    std::string m_name;
    MeleeAttackResult result;

    bool is_target_in_reach() const;
    bool can_attack() const;
    void show_cannot_attack_message() const;
    void track_target() const;
    bool is_clear_headed() const;

    bool is_blocked() const;
    bool is_blocked_by_zantetsu() const;
    bool is_blocked_by_dungeon() const;
    bool is_declined() const;
    bool is_blocked_by_fear() const;

    void lose_virtues_by_hitting_peaceful() const;
    void lose_virtues_by_hitting_sleeper() const;
    void gain_skill_exp() const;

    void strike();
    void strike_with_weapons();
    void show_fear_message() const;
    void cancel_iai_stance() const;
};
