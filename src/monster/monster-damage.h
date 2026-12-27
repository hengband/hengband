/*!
 * @file monster-damage.h
 * @brief モンスターがダメージを受けた時の処理と経験値の加算処理の定義
 */

#pragma once

#include "effect/attribute-types.h"
#include "system/angband.h"
#include "util/flag-group.h"
#include <string_view>
#include <tuple>
#include <vector>

enum class MonraceId : short;
class MonraceDefinition;
class MonsterEntity;
class PlayerType;

//! モンスターにダメージを与えた結果
struct MonsterHitResult {
    bool is_dead = false; //!< モンスターが死んだか
    int lost_hp = 0; //!< このダメージでモンスターが失ったHP
};

/*!
 * @brief ダメージを受けるモンスターが失うHPを求める
 */
class MonsterHpLoss {
public:
    MonsterHpLoss() = delete;

    static int calc(int hp, int dam);
};

class MonsterDamageProcessor {
public:
    MonsterDamageProcessor(PlayerType *player_ptr, MONSTER_IDX m_idx, int dam, bool *fear, AttributeType type);
    MonsterDamageProcessor(PlayerType *player_ptr, MONSTER_IDX m_idx, int dam, bool *fear, AttributeFlags attribute_flags);
    virtual ~MonsterDamageProcessor() = default;
    MonsterHitResult mon_take_hit_with_result(std::string_view note);
    bool mon_take_hit(std::string_view note);

private:
    PlayerType *player_ptr;
    MONSTER_IDX m_idx;
    int dam;
    bool *fear;
    AttributeFlags attribute_flags{};
    void get_exp_from_mon(const MonsterEntity &monster, int exp_dam);
    bool genocide_chaos_patron();
    bool process_dead_exp_virtue(std::string_view note, const MonsterEntity &exp_mon);
    void death_special_flag_monster();
    void increase_kill_numbers();
    void death_amberites(std::string_view m_name);
    void dying_scream(std::string_view m_name);
    void show_kill_message(std::string_view note, std::string_view m_name);
    void show_explosion_message(std::string_view died_mes, std::string_view m_name);
    void show_bounty_message();
    void set_redraw();
    void add_monster_fear();
};
