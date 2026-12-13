/*!
 * @file monrace-record.h
 * @brief モンスター種族のプレイ中の記録
 */

#pragma once

#include <array>
#include <cstdint>

/*! モンスターが1ターンに攻撃する最大回数 (射撃を含む) / The maximum number of times a monster can attack in a turn (including SHOOT) */
inline constexpr int MAX_NUM_BLOWS = 4;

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

    void make_lore_treasure(MonraceDefinition &monrace, int num_item, int num_gold);
    bool is_blow_damage_known(const MonraceDefinition &monrace, int blow_index) const;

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
};
