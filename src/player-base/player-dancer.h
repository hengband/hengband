/*!
 * @file player-dancer.h
 * @date 2026/12/11
 * @author Habu
 * @brief 踊り子の拍・舞台の広さ・観客の処理
 */

#pragma once

#include "util/point-2d.h"
#include <memory>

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
    void on_damaged(int damage);
    void update_stage();

private:
    PlayerType *player_ptr;
    std::shared_ptr<dancer_data_type> data;

    void set_beat(int beat);
    int count_audience() const;
    int count_stage_floor() const;
};
