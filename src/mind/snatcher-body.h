#pragma once

/*!
 * @file snatcher-body.h
 * @brief 憑依術師の身体 (モンスター種族) が持つ性質
 * @details XAngband の snatch.c を移植したもの。
 * 身体 (モンスター種族) だけから決まる性質を扱い、プレイヤーの状態には依存しない。
 */

#include "object-enchant/tr-flags.h"
#include "player-ability/player-ability-types.h"
#include <array>
#include <cstdint>

enum class MonsterResistanceType;
class MonraceDefinition;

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

/*!
 * @brief 憑依術師の身体
 * @details 装備できない部位の数に応じて、身体から得られるものが決まる。
 * - 装備できない部位が0 (人間型): 魔法・特技だけ
 * - 装備できない部位が1つ以上: さらに耐性・能力 (耐性、反射、オーラ、浮遊、再生、光源、透明視認、維持、弱点)
 * - 装備できない部位が COMBAT_TRAITS_MIN_UNWIELDABLE_SLOTS 以上 (獣型): さらに打撃、加速、壁抜け、能力値補正
 */
class SnatcherBody {
public:
    static constexpr auto COMBAT_TRAITS_MIN_UNWIELDABLE_SLOTS = 4; //!< 打撃・加速・壁抜け・能力値補正を身体から得るために必要な、装備できない部位の数

    explicit SnatcherBody(const MonraceDefinition &monrace);
    SnatcherBody(const SnatcherBody &) = default;
    SnatcherBody(SnatcherBody &&) = default;
    SnatcherBody &operator=(const SnatcherBody &) = delete;
    SnatcherBody &operator=(SnatcherBody &&) = delete;

    const MonraceDefinition &get_monrace() const;

    bool can_wield(int slot) const;
    int count_unwieldable_slots() const;
    bool has_resistance_traits() const;
    bool has_combat_traits() const;

    bool can_move() const;
    bool has_spells() const;
    int adjust_max_mana(int max_mana) const;

    TrFlags get_tr_flags() const;
    bool has_resistance_flag(MonsterResistanceType flag) const;
    bool has_pass_wall() const;
    bool has_kill_wall() const;

    int16_t get_stat_bonus(int ability) const;
    int16_t get_speed_bonus() const;
    int16_t get_ac_bonus() const;
    int16_t get_infravision_bonus() const;
    const SnatcherSymbolBonus &get_skill_bonus() const;

    int get_max_level() const;
    int get_hit_dice() const;
    static int calc_hit_dice(int average_hp, bool is_unique, bool has_no_abilities, int symbol_hit_dice_bonus);

private:
    const MonraceDefinition &monrace;

    const SnatcherSymbolBonus *find_symbol_bonus() const;
    int16_t get_behavior_stat_bonus(int ability) const;
    void add_element_flags(TrFlags &flags) const;
    void add_breath_flags(TrFlags &flags) const;
    void add_vulnerability_flags(TrFlags &flags) const;
    void add_status_flags(TrFlags &flags) const;
    void add_kind_flags(TrFlags &flags) const;
};
