/*!
 * @file spells-death.h
 * @brief 暗黒領域の時限効果の定義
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
