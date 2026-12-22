/*!
 * @file monrace-population.h
 * @brief モンスター種族の現在の存在数と所在階
 */

#pragma once

class MonracePopulation {
public:
    MonracePopulation() = default;
    MonracePopulation(const MonracePopulation &) = delete;
    MonracePopulation &operator=(const MonracePopulation &) = delete;
    MonracePopulation(MonracePopulation &&) = default;
    // std::flat_map が要素をずらすので、ムーブ代入できる必要がある。
    MonracePopulation &operator=(MonracePopulation &&) = default;

    int get_max_number() const;
    void set_max_number(int number);
    void decrement_max_number();
    void kill_unique();

    int get_current_number() const;
    void set_current_number(int number);
    void reset_current_numbers();
    void increment_current_numbers();
    void decrement_current_numbers();
    bool has_entity() const;

    int get_floor_id() const;
    void set_floor_id(int next_floor_id);

private:
    int max_num = 0; //!< 残せる数。ユニークは撃破で 0 になる。
    int cur_num = 0; //!< 今の階にいる数。
    int floor_id = 0; //!< ユニークがいる保存階の ID。0 は不在。
};
