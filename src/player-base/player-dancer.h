/*!
 * @file player-dancer.h
 * @brief 踊り子の拍・舞台の広さ・観客の処理
 */

#pragma once

#include "util/point-2d.h"
#include <memory>
#include <tl/optional.hpp>

class MonsterEntity;
class PlayerType;
struct dancer_data_type;
class PlayerDancer {
public:
    explicit PlayerDancer(PlayerType *player_ptr);

    bool is_dancer() const;
    bool has_heavy_armor() const;
    int get_beat() const;
    int get_audience() const;
    int calc_ac_bonus() const;
    void on_move(const Pos2D &pos_from, const Pos2D &pos_to);
    void finish_action();
    void reset_beat();
    void gain_beat(int amount);
    void on_damaged(int damage);
    void update_stage();
    int calc_light_bonus() const;
    bool has_light_step() const;
    bool try_leap_over_trap();
    int evade_area_attack(int damage);
    bool is_evading() const;
    void finish_evasion(bool was_evading);
    bool is_melee_blocked() const;
    bool wields_poison_needle() const;
    tl::optional<Pos2D> roll_afterimage(const MonsterEntity &monster) const;

private:
    PlayerType *player_ptr;
    std::shared_ptr<dancer_data_type> data;

    void set_beat(int beat);
    int count_audience() const;
    int count_stage_floor() const;
};
