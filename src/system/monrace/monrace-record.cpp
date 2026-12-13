/*!
 * @file monrace-record.cpp
 * @brief モンスター種族のプレイ中の記録
 */

#include "system/monrace/monrace-record.h"
#include "system/h-type.h"
#include <limits>

void MonraceRecord::reset_all()
{
    this->seen_count = 0;
    this->killed_player_count = 0;
    this->witnessed_kills_this_game = 0;
    this->kills_this_game = 0;
    this->kills_all_games = 0;
}

bool MonraceRecord::has_been_seen() const
{
    return this->seen_count > 0;
}

void MonraceRecord::increment_seen_count()
{
    if (this->seen_count < std::numeric_limits<short>::max()) {
        this->seen_count++;
    }
}

short MonraceRecord::get_seen_count() const
{
    return this->seen_count;
}

void MonraceRecord::set_seen_count(short count)
{
    this->seen_count = count;
}

/*!
 * @brief このモンスターがプレイヤーを殺したことがあるかを返す
 */
bool MonraceRecord::has_killed_player() const
{
    return this->killed_player_count > 0;
}

/*!
 * @brief このモンスターに殺されたプレイヤーの人数を返す
 */
int MonraceRecord::get_killed_player_count() const
{
    return this->killed_player_count;
}

/*!
 * @brief このゲームで、倒すところを見たことがあるかを返す
 */
bool MonraceRecord::has_witnessed_kill() const
{
    return this->witnessed_kills_this_game > 0;
}

/*!
 * @brief このゲームで、倒すところを見た数を返す
 */
int MonraceRecord::get_witnessed_kills_this_game() const
{
    return this->witnessed_kills_this_game;
}

/*!
 * @brief このゲームで倒した数を返す
 * @details 見ていない撃破も含む。
 */
int MonraceRecord::get_kills_this_game() const
{
    return this->kills_this_game;
}

/*!
 * @brief 全ゲームを通じて、このモンスターを倒したことがあるかを返す
 */
bool MonraceRecord::has_been_killed() const
{
    return this->kills_all_games > 0;
}

/*!
 * @brief 全ゲームで倒した数を返す
 */
int MonraceRecord::get_kills_all_games() const
{
    return this->kills_all_games;
}

/*!
 * @brief このモンスターに殺されたプレイヤーの人数を 1 増やす
 * @details セーブの幅である MAX_SHORT で止める。闘技場では増やさない判断は呼び出し側に残す。
 */
void MonraceRecord::increment_killed_player_count()
{
    if (this->killed_player_count < MAX_SHORT) {
        this->killed_player_count++;
    }
}

/*!
 * @brief このゲームで、倒すところを見た数を 1 増やす
 */
void MonraceRecord::increment_witnessed_kills_this_game()
{
    if (this->witnessed_kills_this_game < MAX_SHORT) {
        this->witnessed_kills_this_game++;
    }
}

/*!
 * @brief このゲームで倒した数を 1 増やす
 */
void MonraceRecord::increment_kills_this_game()
{
    if (this->kills_this_game < MAX_SHORT) {
        this->kills_this_game++;
    }
}

/*!
 * @brief 全ゲームで倒した数を 1 増やす
 */
void MonraceRecord::increment_kills_all_games()
{
    if (this->kills_all_games < MAX_SHORT) {
        this->kills_all_games++;
    }
}

/*!
 * @brief このゲームの撃破数だけを 0 にする
 * @details 見た撃破数と、見ていない撃破を含むこのゲームの撃破数だけを消す。全ゲームの撃破数は残す。
 */
void MonraceRecord::clear_this_game_kills()
{
    this->witnessed_kills_this_game = 0;
    this->kills_this_game = 0;
}

/*!
 * @brief このモンスターに殺されたプレイヤーの人数をロード結果で上書きする
 */
void MonraceRecord::set_killed_player_count(int count)
{
    this->killed_player_count = count;
}

/*!
 * @brief このゲームで、倒すところを見た数をロード結果で上書きする
 */
void MonraceRecord::set_witnessed_kills_this_game(int count)
{
    this->witnessed_kills_this_game = count;
}

/*!
 * @brief このゲームで倒した数をロード結果で上書きする
 */
void MonraceRecord::set_kills_this_game(int count)
{
    this->kills_this_game = count;
}

/*!
 * @brief 全ゲームで倒した数をロード結果で上書きする
 */
void MonraceRecord::set_kills_all_games(int count)
{
    this->kills_all_games = count;
}
