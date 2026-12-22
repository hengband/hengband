/*!
 * @file snatcher-body-change.h
 * @date 2026/12/20
 * @brief 憑依術師の「ボディ・チェンジ」(憑依) の判定と手順
 * @details XAngband の body_snatch を移植したもの。
 */

#pragma once

#include "system/angband.h"
#include "util/point-2d.h"
#include <string>

class Direction;
class FloorType;
class MonraceDefinition;
class MonsterEntity;
class PlayerType;

class SnatcherBodyChange {
public:
    SnatcherBodyChange(PlayerType *player_ptr, MONSTER_IDX m_idx);
    SnatcherBodyChange(const SnatcherBodyChange &) = delete;
    SnatcherBodyChange(SnatcherBodyChange &&) = delete;
    SnatcherBodyChange &operator=(const SnatcherBodyChange &) = delete;
    SnatcherBodyChange &operator=(SnatcherBodyChange &&) = delete;

    bool execute();

    static bool execute_toward(PlayerType *player_ptr, const Direction &dir);
    static void pay_cost(PlayerType *player_ptr);

    static int calc_power(int player_level, bool is_fearful, bool is_confused);
    static int calc_resistance(int monster_level, int monster_hp, int monster_max_hp, bool is_strong_target);
    static bool is_successful(int power, int resistance, int roll);

private:
    PlayerType *player_ptr;
    MONSTER_IDX m_idx;
    FloorType &floor;
    MonsterEntity &monster;
    MonraceDefinition &monrace;
    bool is_visible;
    std::string m_name;

    bool is_unaffected_target() const;
    bool is_rejected_target() const;
    bool is_too_healthy() const;
    bool cannot_secure_equipment_destination() const;
    bool confirms_immobile_target() const;
    bool resists() const;
    bool is_strong_target() const;

    void show_unaffected_message() const;
    void dismount_if_riding() const;
    void take_over_body() const;
    void drop_all_items(const Pos2D &pos) const;
    void request_updates() const;
};
