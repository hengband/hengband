/*!
 * @file death-ray-resistance.h
 * @brief 死の光線に対するモンスターの抵抗判定の定義
 */

#pragma once

//! 死の光線に対するモンスターの抵抗判定。レベルの勝負に負けても、まれに光線が貫通する
class DeathRayResistance {
public:
    DeathRayResistance(int monster_level, int caster_level, bool is_unique);

    int get_resistance_power_max() const;
    bool roll() const;

private:
    int monster_level; //!< 光線を受けるモンスターのレベル
    int caster_level; //!< 術者のレベル
    bool is_unique; //!< 光線を受けるモンスターがユニークか
};
