/*!
 * @file player-level.h
 * @brief プレイヤーの今のレベルと到達した最大レベル
 */

#pragma once

/*!
 * @brief プレイヤーレベルの上限
 * @details プレイ中には変わらない。到達した最大レベルとは別の固定値である。
 */
inline constexpr int PLAYER_MAX_MAX_LEVEL = 50;

/*!
 * @brief プレイヤーの今のレベルと、到達した最大レベル
 * @details 取得は get_instance() だけである。経験値、報酬、能力値は持たない。
 */
class PlayerLevel {
public:
    PlayerLevel(const PlayerLevel &) = delete;
    PlayerLevel(PlayerLevel &&) = delete;
    PlayerLevel &operator=(const PlayerLevel &) = delete;
    PlayerLevel &operator=(PlayerLevel &&) = delete;
    static PlayerLevel &get_instance();

    int current() const;
    int max_level() const;
    bool is_drained() const;
    int pseudo_monster_level() const;
    void reset();
    void assign_current(int level);
    void assign_max_level(int level);
    void raise_max_level_to_current();
    void down();
    bool up();
    void restore_current_to_max_level();

private:
    /*!
     * @brief 今のレベルと到達した最大レベルを 1 で作る
     */
    PlayerLevel() = default;

    static PlayerLevel instance;

    int current_level = 1;
    int reached_max_level = 1;
};

/*!
 * @brief 二つのレベルを一時的に差し替え、スコープを抜けるときに戻す
 */
class ScopedLevels {
public:
    ScopedLevels(int current_level, int max_level);
    ~ScopedLevels();
    ScopedLevels(const ScopedLevels &) = delete;
    ScopedLevels(ScopedLevels &&) = delete;
    ScopedLevels &operator=(const ScopedLevels &) = delete;
    ScopedLevels &operator=(ScopedLevels &&) = delete;

private:
    int saved_current;
    int saved_max;
};
