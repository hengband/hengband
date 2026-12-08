/*!
 * @file monster-entity.h
 * @date 2026/12/08
 * @author Hourier
 * @brief フロア上のモンスター個体
 */

#pragma once

#include "monster/monster-flag-types.h"
#include "monster/monster-timed-effects.h"
#include "monster/smart-learn-types.h"
#include "object/object-index-list.h"
#include "system/angband.h"
#include "util/flag-group.h"
#include "util/point-2d.h"
#include <flat_map>
#include <memory>
#include <string>

constexpr int MONSTER_MAXHP = 30000; //!< モンスターの最大HP

/* Sub-alignment flags for neutral monsters */
constexpr auto SUB_ALIGN_NEUTRAL = 0x0000; /*!< モンスターのサブアライメント:中立 */
constexpr auto SUB_ALIGN_EVIL = 0x0001; /*!< モンスターのサブアライメント:悪 */
constexpr auto SUB_ALIGN_GOOD = 0x0002; /*!< モンスターのサブアライメント:善 */

enum class MonraceId : short;
class FloorType;
class MonraceDefinition;
class MonsterEntityWriter;

/*!
 * @brief Monster information, for a specific monster.
 * @Note
 * fy, fx constrain dungeon size to 256x256
 * The "hold_o_idx" field points to the first object of a stack
 * of objects (if any) being carried by the monster (see above).
 */
class MonsterEntity {
public:
    friend class MonsterEntityWriter;
    MonsterEntity();
    MonsterEntity(MonsterEntity &&) = default;
    MonsterEntity &operator=(MonsterEntity &&) = default;

    MonraceId r_idx{}; /*!< モンスターの実種族ID (これが0の時は死亡扱いになる) / Monster race index 0 = dead. */
    MonraceId ap_r_idx{}; /*!< モンスターの外見種族ID（あやしい影、たぬき、ジュラル星人誤認などにより変化する）Monster race appearance index */
    FloorType *current_floor_ptr{}; /*!< 所在フロアID（現状はFloorType構造体によるオブジェクトは1つしかないためソースコード設計上の意義以外はない）*/

    BIT_FLAGS8 sub_align{}; /*!< 中立属性のモンスターが召喚主のアライメントに従い一時的に立っている善悪陣営 / Sub-alignment for a neutral monster */

    POSITION fy{}; /*!< 所在グリッドY座標 / Y location on map */
    POSITION fx{}; /*!< 所在グリッドX座標 / X location on map */
    int hp{}; /*!< 現在のHP / Current Hit points */
    int maxhp{}; /*!< 現在の最大HP(衰弱効果などにより低下したものの反映) / Max Hit points */
    int max_maxhp{}; /*!< 生成時の初期最大HP / Max Max Hit points */
    int dealt_damage{}; /*!< これまでに蓄積して与えてきたダメージ / Sum of damages dealt by player */
    byte mspeed{}; /*!< モンスターの個体加速値 / Monster "speed" */
    ACTION_ENERGY energy_need{}; /*!< モンスター次ターンまでに必要な行動エネルギー / Monster "energy" */
    POSITION cdis{}; /*!< 現在のプレイヤーから距離(逐一計算を避けるためのテンポラリ変数) Current dis from player */
    EnumClassFlagGroup<MonsterTemporaryFlagType> mflag{}; /*!< モンスター個体に与えられた一時的な特殊フラグ / Extra monster flags */
    EnumClassFlagGroup<MonsterConstantFlagType> mflag2{}; /*!< モンスター個体に与えられた特殊フラグ2 (セーブ必要) / Extra monster flags */
    bool ml{}; /*!< モンスターがプレイヤーにとって視認できるか Monster is "visible" */
    ObjectIndexList hold_o_idx_list{}; /*!< モンスターが所持しているアイテムのリスト / Object list being held (if any) */
    POSITION target_y{}; /*!< モンスターの攻撃目標対象Y座標 / Can attack !los player */
    POSITION target_x{}; /*!< モンスターの攻撃目標対象X座標 /  Can attack !los player */
    std::string nickname{}; /*!< ペットに与えられた名前 / Monster's Nickname */
    EXP exp{}; /*!< モンスターの現在所持経験値 */

    /* TODO: クローン、ペット、有効化は意義が異なるので別変数に切り離すこと。save/loadのバージョン更新が面倒そうだけど */
    EnumClassFlagGroup<MonsterSmartLearnType> smart{}; /*!< モンスターのプレイヤーに対する学習状態 / Field for "smart_learn" - Some bit-flags for the "smart" field */
    MONSTER_IDX parent_m_idx{}; /*!< 召喚主のモンスターID */

    static bool check_sub_alignments(const byte sub_align1, const byte sub_align2);

    void wipe();
    MonsterEntity clone() const;
    bool is_friendly() const;
    bool is_pet() const;
    bool is_hostile() const;
    bool is_hostile_to_melee(const MonsterEntity &other) const;
    bool is_hostile_align(const byte other_sub_align) const;
    bool is_named() const;
    bool is_named_pet() const;
    bool is_original_ap() const;
    bool is_mimicry() const;
    bool is_valid() const;
    MonraceId get_monrace_id() const;
    MonraceId get_real_monrace_id() const;
    MonraceDefinition &get_real_monrace() const;
    MonraceDefinition &get_apparent_monrace() const;
    std::shared_ptr<MonraceDefinition> get_apparent_monrace_shared();
    std::shared_ptr<const MonraceDefinition> get_apparent_monrace_shared() const;
    MonraceDefinition &get_monrace() const;
    std::shared_ptr<MonraceDefinition> get_monrace_shared();
    std::shared_ptr<const MonraceDefinition> get_monrace_shared() const;
    short get_timed_effect(MonsterTimedEffect mte) const;
    void set_timed_effect(MonsterTimedEffect mte, int duration);
    void consume_invulnerability_energy(bool consume_energy);
    void mark_health_bar(short m_idx) const;
    void request_timed_effect_redraw(short m_idx, MonsterTimedEffect effect) const;
    short get_remaining_sleep() const;
    short get_remaining_acceleration() const;
    short get_remaining_deceleration() const;
    short get_remaining_stun() const;
    short get_remaining_confusion() const;
    short get_remaining_fear() const;
    short get_remaining_invulnerability() const;
    bool is_dead() const;
    bool is_asleep() const;
    bool is_accelerated() const;
    bool is_decelerated() const;
    bool is_stunned() const;
    bool is_confused() const;
    bool is_fearful() const;
    bool is_invulnerable() const;
    byte get_temporary_speed() const;
    bool has_living_flag(bool is_apperance = false) const;
    bool has_demon_flag(bool is_apperance = false) const;
    bool has_undead_flag(bool is_apperance = false) const;
    bool is_explodable() const;
    bool has_parent() const;
    std::string get_died_message() const;
    std::pair<TERM_COLOR, int> get_hp_bar_data() const;
    std::string get_pronoun_of_summoned_kin() const;
    tl::optional<std::string> get_pain_message(std::string_view monster_name, int damage) const;
    tl::optional<bool> order_pet_whistle(const MonsterEntity &other) const;
    tl::optional<bool> order_pet_dismission(const MonsterEntity &other) const;
    bool is_riding() const;
    Pos2D get_position() const;
    Pos2D get_target_position() const;
    bool can_ring_boss_call_nazgul() const;
    std::string build_looking_description(bool needs_attitude) const;

    void set_individual_speed(bool force_fixed_speed);
    void set_position(const Pos2D &pos);
    void set_hostile();
    void make_lore_treasure(int num_item, int num_gold) const;
    void reset_chameleon_polymorph();
    void set_target(const Pos2D &pos);
    void reset_target();
    void set_friendly();
    void increment_seen_count() const;

private:
    MonsterEntity(const MonsterEntity &) = default;
    MonsterEntity &operator=(const MonsterEntity &) = default;

    std::flat_map<MonsterTimedEffect, short> timed_effects; /*!< 時限効果の残りターン。種類はコンストラクタで固定し、外部からは値だけを変える */

    tl::optional<bool> order_pet_named(const MonsterEntity &other) const;
    tl::optional<bool> order_pet_hp(const MonsterEntity &other) const;
    std::string build_damage_description() const;
    std::string build_attitude_description() const;
};
