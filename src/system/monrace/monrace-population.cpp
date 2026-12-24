/*!
 * @file monrace-population.cpp
 * @brief モンスター種族の現在の存在数と所在階
 */

#include "system/monrace/monrace-population.h"

/*!
 * @brief 残せる数を返す
 */
int MonracePopulation::get_max_number() const
{
    return this->max_num;
}

/*!
 * @brief 残せる数を入れる
 * @param number 残せる数
 */
void MonracePopulation::set_max_number(int number)
{
    this->max_num = number;
}

/*!
 * @brief 残せる数を 1 減らす
 */
void MonracePopulation::decrement_max_number()
{
    this->max_num--;
}

/*!
 * @brief ユニークモンスターの撃破状態を更新する
 */
void MonracePopulation::kill_unique()
{
    this->max_num = 0;
}

/*!
 * @brief 今の階にいる数を返す
 */
int MonracePopulation::get_current_number() const
{
    return this->cur_num;
}

/*!
 * @brief 今の階にいる数を入れる
 * @param number 今の階にいる数
 */
void MonracePopulation::set_current_number(int number)
{
    this->cur_num = number;
}

void MonracePopulation::reset_current_numbers()
{
    this->cur_num = 0;
}

void MonracePopulation::increment_current_numbers()
{
    this->cur_num++;
}

void MonracePopulation::decrement_current_numbers()
{
    this->cur_num--;
}

/*!
 * @brief 該当モンスター種族が1体以上実体化されているかを返す
 * @return 実体の有無
 */
bool MonracePopulation::has_entity() const
{
    return this->cur_num > 0;
}

/*!
 * @brief ユニークがいる保存階の ID を返す
 * @return 保存階の ID。0 は不在
 */
int MonracePopulation::get_floor_id() const
{
    return this->floor_id;
}

/*!
 * @brief ユニークがいる保存階の ID を入れる
 * @param next_floor_id 保存階の ID。0 は不在
 */
void MonracePopulation::set_floor_id(int next_floor_id)
{
    this->floor_id = next_floor_id;
}
