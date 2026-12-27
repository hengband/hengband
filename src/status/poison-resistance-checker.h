/*!
 * @file poison-resistance-checker.h
 * @brief プレイヤーに毒が効くかを決める耐性の判定
 */

#pragma once

class PlayerType;

/*!
 * @brief 毒状態や、毒による追加効果を防ぐ耐性の判定
 * @details 二つの耐性が重なるとさらに減る、ダメージの計算には使わない。
 */
class PoisonResistanceChecker {
public:
    static bool has_resistance(PlayerType *player_ptr);
};
