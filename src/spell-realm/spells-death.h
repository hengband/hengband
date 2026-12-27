/*!
 * @file spells-death.h
 * @brief 暗黒領域の時限効果と呪文の威力の定義
 */

#pragma once

#include "util/dice.h"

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
};
