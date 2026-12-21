/*!
 * @file snatcher.h
 * @date 2026/12/20
 * @brief プレイヤーを憑依術師として扱うための窓口
 * @details 身体そのものの性質は SnatcherBody が持つ。このクラスは、プレイヤーが憑依術師かどうかや、
 * プレイヤーの状態 (レベル・装備・性格) を加味した問い合わせを受け持つ。
 * 憑依術師でない場合の戻り値は、問い合わせによって異なる。
 * - 職業を確認する問い合わせ (get_tr_flags, has_resistance_flag, has_pass_wall, has_kill_wall, get_stat_bonus,
 *   get_speed_bonus, get_ac_bonus, get_infravision_bonus, get_skill_bonus, is_unwieldable_slot, uses_body_attack,
 *   get_melee_skill_bonus, is_level_capped, is_skeleton, is_undead): 0・false・空 (スキル補正は全て0) を返す。
 * - get_data(): nullptr を返す。
 * - 職業を確認しない問い合わせ (get_body, get_max_level, get_hit_dice, get_title): 初期の身体 (見習戦士) の値を返す。
 *   呼び出し側で is_snatcher() を確認してから使うこと。
 */

#pragma once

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
