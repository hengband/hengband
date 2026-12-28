/*!
 * @file spells-death.h
 * @brief 暗黒領域の時限効果と呪文の威力、呪文の処理の定義
 */

#pragma once

#include "util/dice.h"
#include <tl/optional.hpp>

class PlayerType;

//! 暗黒領域の呪文が掛ける時限効果
class DeathRealmEffect {
public:
    DeathRealmEffect() = delete;

    static bool set_night_sight(PlayerType *player_ptr, int v, bool do_dec);
    static bool set_horror_resistance(PlayerType *player_ptr, int v, bool do_dec);
    static bool set_dark_aura(PlayerType *player_ptr, int v, bool do_dec);
    static bool set_reaper_hand(PlayerType *player_ptr, int v, bool do_dec);
    static Dice get_dark_aura_dice(int level);
    static short get_reaper_hand_multiplier(int level);
};

//! 暗黒領域の呪文の威力
class DeathSpellPower {
public:
    DeathSpellPower() = delete;

    static Dice get_dark_bolt_dice(int level);
    static int get_vampiric_bolt_damage(int level);
    static Dice get_nether_wave_dice(int level);
    static int calc_nether_wave_heal(int lost_hp, int level);
    static int get_darkness_storm_base(int level);
    static Dice get_darkness_storm_dice();
    static int get_dark_mist_damage(int level);
    static int get_bone_count(int level);
    static int get_dark_grasp_damage(int level);
    static int get_soul_incineration_damage(int level);
    static int get_death_breath_damage(int current_hp);
    static int get_genocide_power(int level, tl::optional<int> aptitude);
};

//! 暗黒領域の補助の呪文に、レベルが上がると加わる効果
class DeathSpellExtraEffect {
public:
    DeathSpellExtraEffect() = delete;

    static bool has_horror_resistance(int level);
    static bool has_see_invisible(int level);
    static bool has_poison_resistance(int level);
    static bool has_nether_resistance(int level);
};

//! 暗黒領域の呪文のうち、複数の処理を組み合わせるもの
class DeathSpellCaster {
public:
    DeathSpellCaster() = delete;

    static void cast_undead_mind(PlayerType *player_ptr, int duration);
    static void cast_undead_eyes(PlayerType *player_ptr, int duration);
    static void cast_undead_shroud(PlayerType *player_ptr, int duration);
    static void summon_bones(PlayerType *player_ptr);
    static void detect_nonliving(PlayerType *player_ptr);
};
