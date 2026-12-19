#pragma once

/*!
 * @file snatcher.h
 * @brief プレイヤーを憑依術師として扱うための窓口
 * @details 身体そのものの性質は SnatcherBody が持つ。このクラスは、プレイヤーが憑依術師かどうかや、
 * プレイヤーの状態 (レベル・装備・性格) を加味した問い合わせを受け持つ。
 * 憑依術師でない場合は、問い合わせは 0・false・空を返す。
 */

#include "mind/snatcher-body.h"
#include "object-enchant/tr-flags.h"
#include <memory>
#include <string>

enum class MonsterResistanceType;
class PlayerType;
class SnatcherData;

class Snatcher {
public:
    explicit Snatcher(PlayerType *player_ptr);

    bool is_snatcher() const;
    std::shared_ptr<SnatcherData> get_data() const;
    SnatcherBody get_body() const;

    TrFlags get_tr_flags() const;
    bool has_resistance_flag(MonsterResistanceType flag) const;
    bool has_pass_wall() const;
    bool has_kill_wall() const;
    int16_t get_stat_bonus(int ability) const;
    int16_t get_speed_bonus() const;
    int16_t get_ac_bonus() const;
    int16_t get_infravision_bonus() const;
    const SnatcherSymbolBonus &get_skill_bonus() const;

    bool is_unwieldable_slot(int slot) const;
    bool uses_body_attack() const;
    int16_t get_melee_skill_bonus() const;

    int get_max_level() const;
    bool is_level_capped() const;
    int get_hit_dice() const;

    std::string get_title() const;
    bool is_skeleton() const;
    bool is_undead() const;

private:
    PlayerType *player_ptr;
};
