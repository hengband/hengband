/*!
 * @file racial-vampire.h
 * @brief 隣のモンスターから生命力を吸う処理の定義
 */

#pragma once

class PlayerType;

//! 隣のモンスターから生命力を吸う処理 (吸血鬼の種族能力、突然変異、暗黒領域の呪文で使う)
class VampiricDrain {
public:
    VampiricDrain() = delete;

    static int get_damage(int level);
    static int calc_food(int food, int damage);
    static void gain_nutrition(PlayerType *player_ptr, int damage);
    static bool bite(PlayerType *player_ptr, bool heals_when_full);
};
