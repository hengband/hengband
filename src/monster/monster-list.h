#pragma once

#include <cstdint>
#include <tl/optional.hpp>

enum class MonraceId : short;
class FloorType;
class MonraceDefinition;
class PlayerType;

/*!
 * @brief nasty が最大生成階へ足す階層の上限
 */
inline constexpr int MAX_DEPTH_NASTY_MONSTER = 25;

/*!
 * @brief 迷宮で、nasty の前に最大生成階へ足す階層
 */
inline constexpr int MAZE_MONSTER_LEVEL_BONUS = 3;

/*!
 * @brief 迷宮で、nasty の加算幅へ足す階層
 */
inline constexpr int MAZE_NASTY_LEVEL_BONUS = 2;

MonraceId get_mon_num(PlayerType *player_ptr, int min_level, int max_level, uint32_t mode);
void choose_chameleon_polymorph(PlayerType *player_ptr, short m_idx, short terrain_id, tl::optional<short> summoner_m_idx = tl::nullopt);
int get_monster_crowd_number(const FloorType &floor, short m_idx);
