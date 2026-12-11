/*!
 * @file player-dancer.h
 * @brief 踊り子の拍・舞台の広さ・観客の処理
 */

#pragma once

#include "util/point-2d.h"
#include <cstdint>
#include <memory>
#include <string_view>
#include <tl/optional.hpp>
#include <utility>
#include <vector>

enum class AttributeType : int;
enum class DancerDanceType : uint8_t;
enum class MonsterAbilityType;
class FloorType;
class MonsterEntity;
class PlayerType;
struct dancer_data_type;

class PlayerDancer {
public:
    explicit PlayerDancer(PlayerType *player_ptr);

    static std::string_view get_dance_name(DancerDanceType dance);
    static std::string_view get_dance_short_name(DancerDanceType dance);
    static bool is_visible_enemy_at(const FloorType &floor, const Pos2D &pos);

    bool is_dancer() const;
    bool has_heavy_armor() const;
    int get_beat() const;
    int get_audience() const;
    int calc_ac_bonus() const;
    void on_move(const Pos2D &pos_from, const Pos2D &pos_to);
    void finish_action();
    void reset_beat();
    void gain_beat(int amount);
    void start_breathless();
    bool is_breathless() const;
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
    tl::optional<Pos2D> roll_deflection(const MonsterEntity &monster) const;
    DancerDanceType get_dance() const;
    bool switch_dance(DancerDanceType dance);
    bool is_lured(const MonsterEntity &monster) const;
    int calc_speed_bonus() const;
    tl::optional<std::pair<Pos2D, bool>> redirect_spell(MonsterAbilityType spell, const MonsterEntity &monster) const;
    bool has_adjacent_enemy() const;
    bool is_attackable_enemy_at(const Pos2D &pos) const;
    int attack_adjacent_enemies();
    void project_audience(const std::vector<short> &audience, AttributeType type, int power, int chance = 100);
    std::vector<short> collect_audience() const;
    bool can_discern(int distance) const;

private:
    PlayerType *player_ptr;
    std::shared_ptr<dancer_data_type> data;

    void set_beat(int beat);
    bool is_audience(const MonsterEntity &monster) const;
    bool is_dancing(DancerDanceType dance) const;
    int count_audience() const;
    void perform_dance();
    void bewilder_audience();
    void inspire_pets();
    void dance_with_blades();
    int count_stage_floor() const;
    bool wears_ame_no_uzume() const;
};
