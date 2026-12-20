/*!
 * @file monrace-record.h
 * @brief モンスター種族のプレイ中の記録
 */

#pragma once

#include "monster-race/monster-aura-types.h"
#include "monster-race/race-ability-flags.h"
#include "monster-race/race-behavior-flags.h"
#include "monster-race/race-drop-flags.h"
#include "monster-race/race-feature-flags.h"
#include "monster-race/race-flags-resistance.h"
#include "monster-race/race-kind-flags.h"
#include "monster-race/race-misc-flags.h"
#include "monster-race/race-special-flags.h"
#include "system/gamevalue.h"
#include "util/flag-group.h"
#include <array>
#include <cstdint>

class MonraceDefinition;

/*!
 * @brief モンスター種族に関するプレイ中の動的な記録を管理するクラス
 */
class MonraceRecord {
public:
    MonraceRecord() = default;
    MonraceRecord(const MonraceRecord &other) = delete;
    MonraceRecord(MonraceRecord &&other) noexcept = delete;
    MonraceRecord &operator=(const MonraceRecord &other) = delete;
    MonraceRecord &operator=(MonraceRecord &&other) noexcept = delete;
    ~MonraceRecord() = default;

    void reset_all();

    bool has_been_seen() const;
    void increment_seen_count();
    short get_seen_count() const; //!< セーブ用.
    void set_seen_count(short count); //!< ロード用.

    bool has_killed_player() const;
    int get_killed_player_count() const;
    bool has_witnessed_kill() const;
    int get_witnessed_kills_this_game() const;
    int get_kills_this_game() const;
    bool has_been_killed() const;
    int get_kills_all_games() const;

    void increment_killed_player_count();
    void increment_witnessed_kills_this_game();
    void increment_kills_this_game();
    void increment_kills_all_games();

    void clear_this_game_kills();

    void set_killed_player_count(int count);
    void set_witnessed_kills_this_game(int count);
    void set_kills_this_game(int count);
    void set_kills_all_games(int count);

    uint8_t get_woken_count() const;
    void increment_woken_count();
    void set_woken_count(int count);

    uint8_t get_unnoticed_count() const;
    void increment_unnoticed_count();
    void set_unnoticed_count(int count);

    bool knows_evolution() const;
    void notice_evolution();
    void set_knows_evolution(bool known);

    int get_most_gold_dropped() const;
    int get_most_items_dropped() const;
    void raise_most_gold_dropped(int amount);
    void raise_most_items_dropped(int amount);
    void set_most_gold_dropped(int amount);
    void set_most_items_dropped(int amount);

    uint8_t get_seen_spell_kinds_count() const;
    bool has_seen_spell() const;
    void increment_seen_spell_kinds_count();
    void set_seen_spell_kinds_count(int count);

    uint8_t get_seen_blows_count(int blow_index) const;
    bool has_seen_blow(int blow_index) const;
    void increment_seen_blows_count(int blow_index);
    void set_seen_blows_count(int blow_index, int count);

    void learn_ability(MonsterAbilityType flag);
    void learn_abilities(const EnumClassFlagGroup<MonsterAbilityType> &flags);
    bool has_known_ability(MonsterAbilityType flag) const;
    bool has_any_known_abilities() const;
    const EnumClassFlagGroup<MonsterAbilityType> &get_known_abilities() const;
    void set_known_abilities(const EnumClassFlagGroup<MonsterAbilityType> &flags);
    void clear_known_abilities();
    void retain_known_abilities(const EnumClassFlagGroup<MonsterAbilityType> &mask);

    void learn_aura(MonsterAuraType flag);
    void learn_auras(const EnumClassFlagGroup<MonsterAuraType> &flags);
    bool has_known_aura(MonsterAuraType flag) const;
    bool has_any_known_auras() const;
    const EnumClassFlagGroup<MonsterAuraType> &get_known_auras() const;
    void set_known_auras(const EnumClassFlagGroup<MonsterAuraType> &flags);
    void clear_known_auras();
    void retain_known_auras(const EnumClassFlagGroup<MonsterAuraType> &mask);

    void learn_habit(MonsterBehaviorType flag);
    void learn_habits(const EnumClassFlagGroup<MonsterBehaviorType> &flags);
    bool has_known_habit(MonsterBehaviorType flag) const;
    bool has_any_known_habits() const;
    const EnumClassFlagGroup<MonsterBehaviorType> &get_known_habits() const;
    void set_known_habits(const EnumClassFlagGroup<MonsterBehaviorType> &flags);
    void clear_known_habits();
    void retain_known_habits(const EnumClassFlagGroup<MonsterBehaviorType> &mask);

    void learn_creature_kind(MonsterKindType flag);
    void learn_creature_kinds(const EnumClassFlagGroup<MonsterKindType> &flags);
    bool has_known_creature_kind(MonsterKindType flag) const;
    bool has_any_known_creature_kinds() const;
    const EnumClassFlagGroup<MonsterKindType> &get_known_creature_kinds() const;
    void set_known_creature_kinds(const EnumClassFlagGroup<MonsterKindType> &flags);
    void clear_known_creature_kinds();
    void retain_known_creature_kinds(const EnumClassFlagGroup<MonsterKindType> &mask);

    void learn_resistance(MonsterResistanceType flag);
    void learn_resistances(const EnumClassFlagGroup<MonsterResistanceType> &flags);
    bool has_known_resistance(MonsterResistanceType flag) const;
    bool has_any_known_resistances() const;
    const EnumClassFlagGroup<MonsterResistanceType> &get_known_resistances() const;
    void set_known_resistances(const EnumClassFlagGroup<MonsterResistanceType> &flags);
    void clear_known_resistances();
    void retain_known_resistances(const EnumClassFlagGroup<MonsterResistanceType> &mask);

    void learn_drop(MonsterDropType flag);
    void learn_drops(const EnumClassFlagGroup<MonsterDropType> &flags);
    bool has_known_drop(MonsterDropType flag) const;
    bool has_any_known_drops() const;
    const EnumClassFlagGroup<MonsterDropType> &get_known_drops() const;
    void set_known_drops(const EnumClassFlagGroup<MonsterDropType> &flags);
    void clear_known_drops();
    void retain_known_drops(const EnumClassFlagGroup<MonsterDropType> &mask);

    void learn_movement(MonsterFeatureType flag);
    void learn_movements(const EnumClassFlagGroup<MonsterFeatureType> &flags);
    bool has_known_movement(MonsterFeatureType flag) const;
    bool has_any_known_movements() const;
    const EnumClassFlagGroup<MonsterFeatureType> &get_known_movements() const;
    void set_known_movements(const EnumClassFlagGroup<MonsterFeatureType> &flags);
    void clear_known_movements();
    void retain_known_movements(const EnumClassFlagGroup<MonsterFeatureType> &mask);

    void learn_special_trait(MonsterSpecialType flag);
    void learn_special_traits(const EnumClassFlagGroup<MonsterSpecialType> &flags);
    bool has_known_special_trait(MonsterSpecialType flag) const;
    bool has_any_known_special_traits() const;
    const EnumClassFlagGroup<MonsterSpecialType> &get_known_special_traits() const;
    void set_known_special_traits(const EnumClassFlagGroup<MonsterSpecialType> &flags);
    void clear_known_special_traits();
    void retain_known_special_traits(const EnumClassFlagGroup<MonsterSpecialType> &mask);

    void learn_other_trait(MonsterMiscType flag);
    void learn_other_traits(const EnumClassFlagGroup<MonsterMiscType> &flags);
    bool has_known_other_trait(MonsterMiscType flag) const;
    bool has_any_known_other_traits() const;
    const EnumClassFlagGroup<MonsterMiscType> &get_known_other_traits() const;
    void set_known_other_traits(const EnumClassFlagGroup<MonsterMiscType> &flags);
    void clear_known_other_traits();
    void retain_known_other_traits(const EnumClassFlagGroup<MonsterMiscType> &mask);

    short get_defeat_level() const;
    void set_defeat_level(int level);
    uint32_t get_defeat_time() const;
    void set_defeat_time(uint32_t time);
    bool has_defeat() const;
    void clear_defeat();

private:
    short seen_count = 0; //!< これまでにプレイヤーが目撃した数.
    int killed_player_count = 0; //!< このモンスターに殺されたプレイヤーの人数.
    int witnessed_kills_this_game = 0; //!< このゲームで、倒すところを見た数.
    int kills_this_game = 0; //!< このゲームで倒した数。見ていない撃破も含む.
    int kills_all_games = 0; //!< 全ゲームで倒した数.
    uint8_t woken_count = 0; //!< プレイヤーに気づいて起きた回数.
    uint8_t unnoticed_count = 0; //!< プレイヤーに気づかなかった回数.
    bool evolution_known = false; //!< 進化することを知っているか.
    int most_gold_dropped = 0; //!< 撃破時に一度に落とした財宝の最大数.
    int most_items_dropped = 0; //!< 撃破時に一度に落としたアイテムの最大数.
    uint8_t seen_spell_kinds_count = 0; //!< 見た魔法とブレスの種類数.
    std::array<uint8_t, MAX_NUM_BLOWS> seen_blows_count{}; //!< 打撃ごとに見た回数.
    EnumClassFlagGroup<MonsterAbilityType> known_abilities{}; //!< 知っている魔法とブレス.
    EnumClassFlagGroup<MonsterAuraType> known_auras{}; //!< 知っているオーラ.
    EnumClassFlagGroup<MonsterBehaviorType> known_habits{}; //!< 知っている習性.
    EnumClassFlagGroup<MonsterKindType> known_creature_kinds{}; //!< 知っている種族や性質.
    EnumClassFlagGroup<MonsterResistanceType> known_resistances{}; //!< 知っている耐性.
    EnumClassFlagGroup<MonsterDropType> known_drops{}; //!< 知っているドロップの中身.
    EnumClassFlagGroup<MonsterFeatureType> known_movements{}; //!< 知っている地形の通り方.
    EnumClassFlagGroup<MonsterSpecialType> known_special_traits{}; //!< 知っている特殊な性質.
    EnumClassFlagGroup<MonsterMiscType> known_other_traits{}; //!< 知っているその他の性質.
    short defeat_level = 0; //!< 倒したときのプレイヤーレベル.
    uint32_t defeat_time = 0; //!< 倒したときの実時刻.
};
