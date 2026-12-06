#pragma once

/*!
 * @file mind-snatcher.h
 * @brief 憑依術師 (Snatcher) の処理ヘッダ
 * @details XAngband の snatch.c / mspells3.c を移植したもの。
 * 憑依術師は敵モンスターの身体を乗っ取り、その種族の能力・耐性・打撃・魔法を得る。
 */

#include "object-enchant/tr-flags.h"
#include "player-ability/player-ability-types.h"
#include "player-info/snatcher-data-type.h"
#include "system/angband.h"
#include <array>
#include <cstdint>

enum class MonraceId : short;
enum class MonsterResistanceType;
class MonraceDefinition;
class PlayerType;

/*! 打撃・加速・壁抜けを身体から得るために必要な、装備できない部位の数 (犬やドラゴンなど) */
constexpr auto SNATCHER_COMBAT_TRAITS_MIN_UNWIELDABLE_SLOTS = 4;

/*! 憑依先のシンボル文字ごとの能力補正 */
struct SnatcherSymbolBonus {
    char symbol; //!< モンスターのシンボル文字
    std::array<int16_t, A_MAX> stat; //!< 能力値補正
    int16_t dis; //!< 解除
    int16_t dev; //!< 魔法道具使用
    int16_t sav; //!< 魔法防御
    int16_t stl; //!< 隠密
    int16_t srh; //!< 探索
    int16_t fos; //!< 探索頻度
    int16_t thn; //!< 打撃命中
    int16_t thb; //!< 射撃・投擲命中
    int16_t infra; //!< 赤外線視力
    int16_t mhp; //!< ヒットダイス補正
};

bool is_snatcher(PlayerType *player_ptr);
const MonraceDefinition &get_snatcher_monrace(PlayerType *player_ptr);
const SnatcherSymbolBonus *find_snatcher_symbol_bonus(const MonraceDefinition &monrace);
const SnatcherSymbolBonus &get_snatcher_skill_bonus(PlayerType *player_ptr);

void set_snatcher_monrace(PlayerType *player_ptr, MonraceId monrace_id);
int get_snatcher_max_level(PlayerType *player_ptr);
bool is_snatcher_level_capped(PlayerType *player_ptr);

bool can_snatcher_wield(PlayerType *player_ptr, int slot);
int count_snatcher_unwieldable_slots(PlayerType *player_ptr);
bool has_snatcher_resistance_traits(PlayerType *player_ptr);
bool has_snatcher_combat_traits(PlayerType *player_ptr);
bool can_snatcher_move(PlayerType *player_ptr);
bool uses_snatcher_body_attack(PlayerType *player_ptr);
bool has_snatcher_spells(PlayerType *player_ptr);

int get_snatcher_blows(PlayerType *player_ptr);
int get_snatcher_average_damage(PlayerType *player_ptr);
int16_t get_snatcher_melee_skill_bonus(PlayerType *player_ptr);

TrFlags get_snatcher_tr_flags(PlayerType *player_ptr);
bool has_snatcher_resistance_flag(PlayerType *player_ptr, MonsterResistanceType flag);
bool has_snatcher_pass_wall(PlayerType *player_ptr);
bool has_snatcher_kill_wall(PlayerType *player_ptr);

int16_t get_snatcher_stat_bonus(PlayerType *player_ptr, int ability);
int16_t get_snatcher_speed_bonus(PlayerType *player_ptr);
int16_t get_snatcher_ac_bonus(PlayerType *player_ptr);
int16_t get_snatcher_infravision_bonus(PlayerType *player_ptr);
int get_snatcher_monster_hit_dice(const MonraceDefinition &monrace);
void update_snatcher_hit_dice(PlayerType *player_ptr);

void pay_snatcher_body_change_cost(PlayerType *player_ptr);
bool body_snatch(PlayerType *player_ptr, short m_idx);
bool do_cmd_snatcher_spell(PlayerType *player_ptr);
