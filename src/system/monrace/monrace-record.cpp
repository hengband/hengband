/*!
 * @file monrace-record.cpp
 * @brief モンスター種族のプレイ中の記録
 */

#include "system/monrace/monrace-record.h"
#include "system/monrace/monrace-definition.h"
#include <limits>

void MonraceRecord::reset_all()
{
    this->seen_count = 0;
    this->killed_player_count = 0;
    this->witnessed_kills_this_game = 0;
    this->kills_this_game = 0;
    this->kills_all_games = 0;
    this->woken_count = 0;
    this->unnoticed_count = 0;
    this->evolution_known = false;
    this->most_gold_dropped = 0;
    this->most_items_dropped = 0;
    this->seen_spell_kinds_count = 0;
    this->seen_blows_count.fill(0);
    this->clear_known_abilities();
    this->clear_known_auras();
    this->clear_known_habits();
    this->clear_known_creature_kinds();
    this->clear_known_resistances();
    this->clear_known_drops();
    this->clear_known_movements();
    this->clear_known_special_traits();
    this->clear_known_other_traits();
    this->clear_defeat();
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

/*!
 * @brief プレイヤーに気づいて起きた回数を返す
 */
uint8_t MonraceRecord::get_woken_count() const
{
    return this->woken_count;
}

/*!
 * @brief プレイヤーに気づいて起きた回数を 1 増やす
 * @details セーブの幅である 1 バイトで止める。
 */
void MonraceRecord::increment_woken_count()
{
    if (this->woken_count < MAX_UCHAR) {
        this->woken_count++;
    }
}

/*!
 * @brief 起きた回数をロード結果で上書きする
 * @param count 読み込んだ回数
 */
void MonraceRecord::set_woken_count(int count)
{
    this->woken_count = static_cast<uint8_t>(count);
}

/*!
 * @brief プレイヤーに気づかなかった回数を返す
 */
uint8_t MonraceRecord::get_unnoticed_count() const
{
    return this->unnoticed_count;
}

/*!
 * @brief プレイヤーに気づかなかった回数を 1 増やす
 * @details セーブの幅である 1 バイトで止める。
 */
void MonraceRecord::increment_unnoticed_count()
{
    if (this->unnoticed_count < MAX_UCHAR) {
        this->unnoticed_count++;
    }
}

/*!
 * @brief 気づかなかった回数をロード結果で上書きする
 * @param count 読み込んだ回数
 */
void MonraceRecord::set_unnoticed_count(int count)
{
    this->unnoticed_count = static_cast<uint8_t>(count);
}

/*!
 * @brief 進化することを知っているかを返す
 */
bool MonraceRecord::knows_evolution() const
{
    return this->evolution_known;
}

/*!
 * @brief 進化することを覚えたことにする
 */
void MonraceRecord::notice_evolution()
{
    this->evolution_known = true;
}

/*!
 * @brief 進化を知っているかをロード結果で上書きする
 * @param known 知っているなら true
 */
void MonraceRecord::set_knows_evolution(bool known)
{
    this->evolution_known = known;
}

/*!
 * @brief 撃破時に一度に落とした財宝の最大数を返す
 */
int MonraceRecord::get_most_gold_dropped() const
{
    return this->most_gold_dropped;
}

/*!
 * @brief 撃破時に一度に落としたアイテムの最大数を返す
 */
int MonraceRecord::get_most_items_dropped() const
{
    return this->most_items_dropped;
}

/*!
 * @brief 一度に落とした財宝の最大を、今回の数で更新する
 * @param amount 今回落とした数
 * @details これまでより多いときだけ覚える。
 */
void MonraceRecord::raise_most_gold_dropped(int amount)
{
    if (this->most_gold_dropped < amount) {
        this->most_gold_dropped = amount;
    }
}

/*!
 * @brief 一度に落としたアイテムの最大を、今回の数で更新する
 * @param amount 今回落とした数
 * @details これまでより多いときだけ覚える。
 */
void MonraceRecord::raise_most_items_dropped(int amount)
{
    if (this->most_items_dropped < amount) {
        this->most_items_dropped = amount;
    }
}

/*!
 * @brief 落とした財宝の最大数をロード結果で上書きする
 * @param amount 読み込んだ数
 */
void MonraceRecord::set_most_gold_dropped(int amount)
{
    this->most_gold_dropped = amount;
}

/*!
 * @brief 落としたアイテムの最大数をロード結果で上書きする
 * @param amount 読み込んだ数
 */
void MonraceRecord::set_most_items_dropped(int amount)
{
    this->most_items_dropped = amount;
}

/*!
 * @brief 見た魔法とブレスの種類数を返す
 */
uint8_t MonraceRecord::get_seen_spell_kinds_count() const
{
    return this->seen_spell_kinds_count;
}

/*!
 * @brief 魔法かブレスを 1 種類でも見たか返す
 */
bool MonraceRecord::has_seen_spell() const
{
    return this->seen_spell_kinds_count > 0;
}

/*!
 * @brief 見た魔法とブレスの種類数を 1 増やす
 * @details セーブの幅である 1 バイトで止める。
 */
void MonraceRecord::increment_seen_spell_kinds_count()
{
    if (this->seen_spell_kinds_count < MAX_UCHAR) {
        this->seen_spell_kinds_count++;
    }
}

/*!
 * @brief 見た魔法とブレスの種類数をロード結果で上書きする
 * @param count 読み込んだ種類数
 */
void MonraceRecord::set_seen_spell_kinds_count(int count)
{
    this->seen_spell_kinds_count = static_cast<uint8_t>(count);
}

/*!
 * @brief 指定した手番の打撃を見た回数を返す
 * @param blow_index 打撃の手番
 */
uint8_t MonraceRecord::get_seen_blows_count(int blow_index) const
{
    return this->seen_blows_count[blow_index];
}

/*!
 * @brief 指定した手番の打撃を 1 回でも見たか返す
 * @param blow_index 打撃の手番
 */
bool MonraceRecord::has_seen_blow(int blow_index) const
{
    return this->seen_blows_count[blow_index] > 0;
}

/*!
 * @brief 指定した手番の打撃を見た回数を 1 増やす
 * @param blow_index 打撃の手番
 * @details セーブの幅である 1 バイトで止める。
 */
void MonraceRecord::increment_seen_blows_count(int blow_index)
{
    if (this->seen_blows_count[blow_index] < MAX_UCHAR) {
        this->seen_blows_count[blow_index]++;
    }
}

/*!
 * @brief 指定した手番の打撃を見た回数をロード結果で上書きする
 * @param blow_index 打撃の手番
 * @param count 読み込んだ回数
 */
void MonraceRecord::set_seen_blows_count(int blow_index, int count)
{
    this->seen_blows_count[blow_index] = static_cast<uint8_t>(count);
}

/*!
 * @brief 倒したときのプレイヤーレベルを返す
 */
short MonraceRecord::get_defeat_level() const
{
    return this->defeat_level;
}

/*!
 * @brief 倒したときのプレイヤーレベルを上書きする
 * @param level 倒したレベル
 */
void MonraceRecord::set_defeat_level(int level)
{
    this->defeat_level = static_cast<short>(level);
}

/*!
 * @brief 倒したときの実時刻を返す
 */
uint32_t MonraceRecord::get_defeat_time() const
{
    return this->defeat_time;
}

/*!
 * @brief 倒したときの実時刻を上書きする
 * @param time 倒した時刻
 */
void MonraceRecord::set_defeat_time(uint32_t time)
{
    this->defeat_time = time;
}

/*!
 * @brief 撃破レベルと撃破時刻が記録されているか返す
 * @details どちらかが 0 のときは、まだ倒した記録が無い。
 */
bool MonraceRecord::has_defeat() const
{
    return this->defeat_level > 0 && this->defeat_time != 0;
}

/*!
 * @brief ユニークを倒したレベルと時刻を消す
 */
void MonraceRecord::clear_defeat()
{
    this->defeat_level = 0;
    this->defeat_time = 0;
}
