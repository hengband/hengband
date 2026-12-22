/*!
 * @file snatcher-body-attack.h
 * @date 2026/12/20
 * @brief 憑依術師が武器を持たずに、憑依先モンスターの打撃で近接攻撃する処理
 * @details XAngband の py_attack_monster() を移植したもの。
 */

#pragma once

#include "player-attack/melee-attack-result.h"
#include "system/angband.h"
#include "util/point-2d.h"
#include <string>

enum class RaceBlowMethodType;
class FloorType;
class MonraceDefinition;
class MonsterEntity;
class PlayerType;
class MonsterBlow;
struct SnatcherBlowEffect;

class SnatcherBodyAttack {
public:
    SnatcherBodyAttack(PlayerType *player_ptr, const Pos2D &target_pos);
    SnatcherBodyAttack(const SnatcherBodyAttack &) = delete;
    SnatcherBodyAttack(SnatcherBodyAttack &&) = delete;
    SnatcherBodyAttack &operator=(const SnatcherBodyAttack &) = delete;
    SnatcherBodyAttack &operator=(SnatcherBodyAttack &&) = delete;

    MeleeAttackResult execute();

private:
    /*! 打撃のメソッドごとのメッセージと性質 */
    struct BlowMethodInfo;

    PlayerType *player_ptr;
    FloorType &floor;
    Pos2D target_pos;
    MONSTER_IDX m_idx;
    MonsterEntity &target;
    const MonraceDefinition &target_race;
    const MonraceDefinition &body_race;
    bool is_visible;
    std::string m_name;
    int chance;
    bool is_thief_blinking = false;
    bool fear = false;
    bool mdeath = false;

    bool is_original_target_gone() const;
    bool is_target_dead() const;
    bool can_continue() const;
    void wake_target() const;
    bool hits() const;
    void show_miss_message(const BlowMethodInfo *method_info) const;
    void show_blow_message(const BlowMethodInfo *method_info) const;
    int calc_damage(const MonsterBlow &blow, const SnatcherBlowEffect &effect) const;
    bool execute_blow(const MonsterBlow &blow);

    bool attack_physically(int &damage);
    bool attack_with_attribute(const SnatcherBlowEffect &effect, int damage) const;
    void drain_life(const SnatcherBlowEffect &effect, bool target_died, int hp_before) const;
    void react_to_survivor(bool touched, bool is_physical, int damage) const;
    void confuse_target() const;
    void cause_earthquake(const SnatcherBlowEffect &effect, int damage) const;
    void teleport_if_thief() const;
};
