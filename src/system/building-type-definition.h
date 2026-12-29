#pragma once

class FloorType;

#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct building_type {
    std::string name; //!< 施設の名前
    std::string owner_name; //!< 主人の名前
    std::string owner_race; //!< 主人の種族

    std::array<std::string, 8> act_names{}; //!< 行動の名前
    int member_costs[8]{}; /* Costs for class members of building */
    int other_costs[8]{}; /* Costs for nonguild members */
    char letters[8]{}; /* action letters */
    short actions[8]{}; /*!< 町の施設処理における行動ID */
    short action_restr[8]{}; /*!< 町の施設処理の規制処理ID */

    std::vector<short> member_class{}; /* which classes are part of guild */
    std::vector<short> member_race{}; /* which races are part of guild */
    std::vector<short> member_realm{}; /* 店主ごとの魔法領域 / which realms are part of guild */
};

constexpr auto MAX_BUILDINGS = 32; /*!< 施設の種類最大数 / Number of buildings */
extern std::array<building_type, MAX_BUILDINGS> buildings;

enum class MonraceId : short;
class MonraceDefinition;
class MeleeGladiator {
public:
    MeleeGladiator() = default;
    MeleeGladiator(MonraceId monrace_id, uint32_t odds);
    MonraceId monrace_id{};
    uint32_t odds = 0;

    const MonraceDefinition &get_monrace() const;
};

//!< モンスター闘技場定義.
constexpr auto NUM_GLADIATORS = 4;
class PlayerType; //!< @todo 暫定、後で消す.
class MeleeArena {
public:
    ~MeleeArena() = default;
    MeleeArena(MeleeArena &&) = delete;
    MeleeArena(const MeleeArena &) = delete;
    MeleeArena &operator=(const MeleeArena &) = delete;
    MeleeArena &operator=(MeleeArena &&) = delete;
    static MeleeArena &get_instance();

    bool matches_bet_number(int value) const;
    void set_bet_number(int value);
    void set_wager(int value);
    static int calc_payback(int wager, uint32_t odds);
    int get_payback(bool is_draw = false) const;
    MeleeGladiator &get_gladiator(int n);
    const MeleeGladiator &get_gladiator(int n) const;
    void set_gladiator(int n, const MeleeGladiator &gladiator);
    const std::array<MeleeGladiator, NUM_GLADIATORS> &get_gladiators() const; //!< @detail セーブデータへの書き込みにしか使わないこと.
    std::vector<std::string> build_gladiators_names() const; //!< @detail 要素数は常にNUM_GLADIATORSと同じ.
    void update_gladiators(const FloorType &floor);

private:
    MeleeArena() = default;
    static MeleeArena instance;

    int bet_number = 0;
    int wager = 0;
    std::array<MeleeGladiator, NUM_GLADIATORS> gladiators{};

    std::pair<int64_t, bool> set_gladiators(const FloorType &floor, int mon_level);
    MonraceId search_gladiator(const FloorType &floor, int mon_level, int num_gladiator) const;
    int matches_gladiator(MonraceId monrace_id, int current_num) const;
    std::pair<int, int64_t> set_odds(int64_t current_total, bool is_applicable);
};
