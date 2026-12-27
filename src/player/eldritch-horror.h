/*!
 * @file eldritch-horror.h
 * @brief エルドリッチホラー処理の定義
 */

#pragma once

#include <tl/optional.hpp>

enum class PlayerRaceLifeType;
class PlayerType;

//! エルドリッチホラーへの、種族と時限効果による耐性
class EldritchHorrorResistance {
public:
    EldritchHorrorResistance() = delete;

    static int calc_percent(PlayerRaceLifeType life, bool has_timed_resistance, int level, bool is_nightmare);
};

void sanity_blast(PlayerType *player_ptr, tl::optional<short> m_idx = tl::nullopt, bool necro = false);
