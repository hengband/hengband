/*!
 * @file monrace-record.h
 * @brief モンスター種族のプレイ中の記録
 */

#pragma once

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

private:
    short seen_count = 0; //!< これまでにプレイヤーが目撃した数.
    int killed_player_count = 0; //!< このモンスターに殺されたプレイヤーの人数.
    int witnessed_kills_this_game = 0; //!< このゲームで、倒すところを見た数.
    int kills_this_game = 0; //!< このゲームで倒した数。見ていない撃破も含む.
    int kills_all_games = 0; //!< 全ゲームで倒した数.
};
