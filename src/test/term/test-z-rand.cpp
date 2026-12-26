/*!
 * @file test-z-rand.cpp
 * @brief 乱数ユーティリティのテスト
 *
 * term/z-rand.h で宣言されている乱数関数を検証する。
 *
 * 分布の変換は自前のアルゴリズムで実装しており、同じシードからはプラットフォームや
 * 標準ライブラリの実装によらず同じ乱数列が得られなければならない。これを、あらかじめ求めておいた
 * 期待値 (ゴールデン値) との比較で検証する。分布のアルゴリズムを意図して変更した場合は
 * ゴールデン値も更新すること。
 *
 * なお rand_range() のゴールデン値は、変更前の実装 (std::uniform_int_distribution) で
 * MSVC と libstdc++ が出力していた値と一致している。
 */

#include "term/z-rand.h"

#include "test/scoped-rng.h"
#include "util/enum-range.h"
#include "util/finalizer.h"
#include "util/probability-table.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdint>
#include <map>
#include <numeric>
#include <span>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace {

/*!
 * @brief 関数を指定回数呼び出した結果の並びを返す
 * @param count 呼び出す回数
 * @param func 呼び出す関数
 * @return 結果の並び
 */
template <typename Func>
auto generate(int count, Func func)
{
    std::vector<decltype(func())> result;
    for (auto i = 0; i < count; ++i) {
        result.push_back(func());
    }

    return result;
}

/*!
 * @brief 乱数生成器の現在の状態を取得する
 * @param rng 乱数生成器 (省略時はゲームの乱数生成器)
 * @return 乱数生成器の状態
 */
auto get_rng_state(const xso::rng32 &rng = get_game_rng())
{
    std::array<uint32_t, xso::rng32::word_count()> state{};
    rng.get_state(state.begin());
    return state;
}

//! カイ二乗分布の上側 0.1% 点。自由度 1 は成否の 2 区分、自由度 9 は 10 区分の一様分布。
constexpr auto chi_square_upper_0_1_percent_df1 = 10.8275661706627;
constexpr auto chi_square_upper_0_1_percent_df9 = 27.8771648712556;

/*!
 * @brief ピアソンのカイ二乗統計量を返す
 * @param observed 観測度数
 * @param expected 期待度数
 * @return 統計量
 * @details 期待度数が 0 の区分は、観測も 0 なら寄与しない。観測が正なら、棄却できる大きさにして返す。
 * 0% と 100% は片方の期待度数が 0 になる。0 割る 0 を 0 とみなすと、実装が外れたときだけ統計量が増える。
 */
double pearson_chi_square(const std::vector<int> &observed, const std::vector<double> &expected)
{
    auto statistic = 0.0;
    for (size_t index = 0; index < observed.size(); ++index) {
        const auto mean = expected[index];
        const auto count = observed[index];
        if (mean == 0.0) {
            statistic += count == 0 ? 0.0 : 1.0e9;
            continue;
        }

        const auto difference = count - mean;
        statistic += difference * difference / mean;
    }

    return statistic;
}

enum class TestEnum {
    ZERO,
    ONE,
    TWO,
    THREE,
};

}

TEST_CASE("Random sequences from a fixed seed are platform-independent")
{
    const auto restore_rng = test::scoped_rng();

    SUBCASE("rand_range")
    {
        const std::vector<int> expected{ 86, 30, 91, 80, 64, 99, 99, 37, 33, 46, 1, 59, 94, 32, 95, 25, 97, 28, 65, 43 };
        CHECK_EQ(generate(20, [] { return rand_range(1, 100); }), expected);
    }

    SUBCASE("randnor")
    {
        const std::vector<int16_t> expected{ 150, 75, 98, 103, 159, 109, 121, 128, 144, 60, 85, 88, 81, 105, 107, 74, 141, 132, 45, 125 };
        CHECK_EQ(generate(20, [] { return randnor(100, 25); }), expected);
    }

    SUBCASE("rand_shuffle")
    {
        std::vector<int> values(20);
        std::iota(values.begin(), values.end(), 0);
        rand_shuffle(values.begin(), values.end());
        const std::vector<int> expected{ 6, 15, 9, 11, 1, 8, 2, 7, 18, 0, 12, 3, 4, 19, 14, 10, 13, 16, 5, 17 };
        CHECK_EQ(values, expected);
    }

    SUBCASE("ProbabilityTable")
    {
        ProbabilityTable<int> table;
        table.entry_item(0, 1);
        table.entry_item(1, 2);
        table.entry_item(2, 3);
        const std::vector<int> expected{ 2, 1, 2, 2, 2, 2, 2, 1, 1, 1, 0, 2, 2, 1, 2, 1, 2, 1, 2, 1 };
        CHECK_EQ(generate(20, [&table] { return table.pick_one_at_random(); }), expected);
    }
}

TEST_CASE("rand_range returns a uniformly distributed value in [a, b]")
{
    const auto restore_rng = test::scoped_rng();

    SUBCASE("a >= b returns a without consuming the RNG")
    {
        const auto state = get_rng_state();
        CHECK_EQ(rand_range(5, 5), 5);
        CHECK_EQ(rand_range(5, 3), 5);
        CHECK_EQ(get_rng_state(), state);
    }

    SUBCASE("values are in the range")
    {
        for (auto i = 0; i < 10000; ++i) {
            const auto value = rand_range(-5, 5);
            REQUIRE_GE(value, -5);
            REQUIRE_LE(value, 5);
        }
    }

    SUBCASE("the full range of int is accepted")
    {
        auto has_negative = false;
        auto has_positive = false;
        for (auto i = 0; i < 100; ++i) {
            const auto value = rand_range(INT_MIN, INT_MAX);
            has_negative |= value < 0;
            has_positive |= value > 0;
        }

        CHECK_UNARY(has_negative);
        CHECK_UNARY(has_positive);
    }

    // 符号だけでは [-1, 1] しか返さない実装も通る。固定シードの並びで幅を固定する。
    SUBCASE("the full range of int matches the fixed-seed sequence")
    {
        const std::vector<int> expected{ 1522596269, -884803072, 1748175699, 1269009082, 599739883, 2075243216, 2095613626, -564380331 };
        CHECK_EQ(generate(8, [] { return rand_range(INT_MIN, INT_MAX); }), expected);
    }

    SUBCASE("every value appears with the same probability")
    {
        constexpr auto count = 60000;
        std::map<int, int> frequencies;
        for (auto i = 0; i < count; ++i) {
            frequencies[rand_range(0, 5)]++;
        }

        REQUIRE_EQ(frequencies.size(), 6);
        // 出現回数は二項分布に従うため、その標準偏差の6倍を許容誤差とする
        const auto allowable_error = 6.0 * std::sqrt(count * (1.0 / 6) * (5.0 / 6));
        for (const auto &[value, frequency] : frequencies) {
            CAPTURE(value);
            CHECK_LE(std::abs(frequency - count / 6.0), allowable_error);
        }
    }

    // 第1象限の単位円の面積は π/4 である。一様な点が円内に入る割合の 4 倍が π の推定になる。
    // 標準誤差は、その割合の二項分布の標準誤差を 4 倍したもの。許容誤差は他の分布テストと同じ 6σ。
    SUBCASE("Monte Carlo integration estimates pi")
    {
        constexpr auto trials = 200000;
        auto inside = 0;
        for (auto i = 0; i < trials; ++i) {
            const auto x = (rand_range(0, 999999) + 0.5) / 1000000.0;
            const auto y = (rand_range(0, 999999) + 0.5) / 1000000.0;
            if (x * x + y * y <= 1.0) {
                ++inside;
            }
        }

        constexpr auto quarter_disk_area = 0.7853981633974483;
        const auto standard_error = 4.0 * std::sqrt(quarter_disk_area * (1.0 - quarter_disk_area) / trials);
        const auto estimate = 4.0 * static_cast<double>(inside) / trials;
        CAPTURE(estimate);
        CHECK_LE(std::abs(estimate - 4.0 * quarter_disk_area), 6.0 * standard_error);
    }

    // 区分ごとの許容誤差は、区分の間の食い違いを見ない。10 区分をまとめたピアソンのカイ二乗を、
    // 自由度 9 の上側 0.1% 点と比べる。
    SUBCASE("a chi-square test accepts the uniform frequencies")
    {
        constexpr auto count = 100000;
        constexpr auto bins = 10;
        std::vector<int> observed(bins);
        for (auto i = 0; i < count; ++i) {
            observed.at(rand_range(0, bins - 1))++;
        }

        const std::vector<double> expected(bins, count / static_cast<double>(bins));
        const auto statistic = pearson_chi_square(observed, expected);
        CAPTURE(statistic);
        CHECK_LE(statistic, chi_square_upper_0_1_percent_df9);
    }
}

TEST_CASE("randnum0, randnum1 and their variants return values in the documented range")
{
    const auto restore_rng = test::scoped_rng();

    CHECK_EQ(randnum0<int>(0), 0);
    CHECK_EQ(randnum1<int>(0), 1);
    CHECK_EQ(randnum1<int>(1), 1);
    CHECK_EQ(randnum1<int>(-1), -1);
    CHECK_EQ(randint0(1), 0);

    for (auto i = 0; i < 1000; ++i) {
        const auto r0_positive = randint0(5);
        REQUIRE_GE(r0_positive, 0);
        REQUIRE_LT(r0_positive, 5);
        const auto r0_negative = randnum0<int>(-5);
        REQUIRE_GT(r0_negative, -5);
        REQUIRE_LE(r0_negative, 0);
        const auto r1_positive = randint1(5);
        REQUIRE_GE(r1_positive, 1);
        REQUIRE_LE(r1_positive, 5);
        const auto r1_negative = randnum1<int>(-5);
        REQUIRE_GE(r1_negative, -5);
        REQUIRE_LE(r1_negative, -1);
        const auto spread = rand_spread(10, -3);
        REQUIRE_GE(spread, 7);
        REQUIRE_LE(spread, 13);
        const auto enum_value = randnum0<TestEnum>(TestEnum::THREE);
        REQUIRE_GE(enum_value, TestEnum::ZERO);
        REQUIRE_LT(enum_value, TestEnum::THREE);
    }

    CHECK_UNARY(one_in_(1));
    CHECK_UNARY(one_in_(0));
    CHECK_UNARY_FALSE(evaluate_percent(0));
    CHECK_UNARY(evaluate_percent(100));
}

TEST_CASE("randnor returns a value approximately following the normal distribution")
{
    const auto restore_rng = test::scoped_rng();

    SUBCASE("stand <= 0 returns mean without consuming the RNG")
    {
        const auto state = get_rng_state();
        CHECK_EQ(randnor(100, 0), 100);
        CHECK_EQ(randnor(-100, -5), -100);
        CHECK_EQ(randnor(100000, 0), INT16_MAX);
        CHECK_EQ(get_rng_state(), state);
    }

    SUBCASE("mean and standard deviation match the arguments")
    {
        constexpr auto count = 100000;
        constexpr auto mean = 50;
        constexpr auto stand = 1000;
        auto sum = 0.0;
        auto square_sum = 0.0;
        auto max_deviation = 0;
        for (auto i = 0; i < count; ++i) {
            const auto value = randnor(mean, stand);
            sum += value;
            square_sum += static_cast<double>(value) * value;
            max_deviation = std::max(max_deviation, std::abs(value - mean));
        }

        const auto sample_mean = sum / count;
        const auto sample_stand = std::sqrt(square_sum / count - sample_mean * sample_mean);
        // 標本平均の標準誤差は stand / sqrt(count)、標本標準偏差の標準誤差はおよそ stand / sqrt(2 * count)
        CHECK_LE(std::abs(sample_mean - mean), 6.0 * stand / std::sqrt(count));
        CHECK_LE(std::abs(sample_stand - stand), 6.0 * stand / std::sqrt(2.0 * count));
        // 平均±6σで打ち切られる
        CHECK_LE(max_deviation, 6 * stand);
    }

    SUBCASE("the result is clamped to the range of int16_t")
    {
        auto has_max = false;
        auto has_min = false;
        for (auto i = 0; i < 1000; ++i) {
            const auto value = randnor(0, 1000000);
            has_max |= value == INT16_MAX;
            has_min |= value == INT16_MIN;
        }

        CHECK_UNARY(has_max);
        CHECK_UNARY(has_min);
    }

    // 16bit の一様乱数 12 個の和で正規分布を近似している。連続一様分布の過剰尖度は -1.2 なので、
    // 独立な 12 個の和では -0.1 になり、歪度は 0 である。正規分布の過剰尖度 0 を期待すると、正しい実装を棄却する。
    SUBCASE("skewness and excess kurtosis match the Irwin-Hall approximation")
    {
        constexpr auto count = 200000;
        constexpr auto mean = 50;
        constexpr auto stand = 1000;
        constexpr auto expected_skewness = 0.0;
        constexpr auto expected_excess_kurtosis = -0.1;
        std::vector<double> samples;
        samples.reserve(count);
        auto sum = 0.0;
        for (auto i = 0; i < count; ++i) {
            const auto standardized = (randnor(mean, stand) - mean) / static_cast<double>(stand);
            samples.push_back(standardized);
            sum += standardized;
        }

        const auto sample_mean = sum / count;
        auto second_moment = 0.0;
        auto third_moment = 0.0;
        auto fourth_moment = 0.0;
        for (const auto value : samples) {
            const auto delta = value - sample_mean;
            const auto square = delta * delta;
            second_moment += square;
            third_moment += square * delta;
            fourth_moment += square * square;
        }

        second_moment /= count;
        third_moment /= count;
        fourth_moment /= count;
        const auto skewness = third_moment / (second_moment * std::sqrt(second_moment));
        const auto excess_kurtosis = fourth_moment / (second_moment * second_moment) - 3.0;
        CAPTURE(skewness);
        CAPTURE(excess_kurtosis);
        // 標本歪度の標準誤差は sqrt(6/n)、標本過剰尖度の標準誤差は sqrt(24/n)。許容誤差は 6σ。
        CHECK_LE(std::abs(skewness - expected_skewness), 6.0 * std::sqrt(6.0 / count));
        CHECK_LE(std::abs(excess_kurtosis - expected_excess_kurtosis), 6.0 * std::sqrt(24.0 / count));
    }
}

TEST_CASE("evaluate_percent follows the requested percentage")
{
    const auto restore_rng = test::scoped_rng();

    // randint0(100) は 0 以上 99 以下なので、10% 刻みはちょうどその割合になる。
    // 0% と 100% は比較だけで結果が決まる。ここでは割合のカイ二乗だけを見る。
    constexpr auto trials = 20000;
    for (auto percent = 10; percent <= 90; percent += 10) {
        CAPTURE(percent);
        auto successes = 0;
        for (auto i = 0; i < trials; ++i) {
            if (evaluate_percent(percent)) {
                ++successes;
            }
        }

        const auto expected_successes = static_cast<double>(trials * percent) / 100.0;
        const std::vector<int> observed{ successes, trials - successes };
        const std::vector<double> expected{ expected_successes, trials - expected_successes };
        const auto statistic = pearson_chi_square(observed, expected);
        CAPTURE(statistic);
        CHECK_LE(statistic, chi_square_upper_0_1_percent_df1);
    }
}

TEST_CASE("evaluate_percent is always false at 0% and always true at 100%")
{
    const auto restore_rng = test::scoped_rng();

    // 出目は 100 通りなので、同じ判定を 1000 回繰り返す。抜けたときだけ合格とし、途中で違えばその回数で止める。
    constexpr auto trials = 1000;
    for (auto trial = 1; trial <= trials; ++trial) {
        CAPTURE(trial);
        REQUIRE_UNARY_FALSE(evaluate_percent(0));
    }
    for (auto trial = 1; trial <= trials; ++trial) {
        CAPTURE(trial);
        REQUIRE_UNARY(evaluate_percent(100));
    }
}

TEST_CASE("rand_shuffle permutes the elements")
{
    const auto restore_rng = test::scoped_rng();

    std::vector<int> values(100);
    std::iota(values.begin(), values.end(), 0);
    auto shuffled = values;
    rand_shuffle(shuffled.begin(), shuffled.end());

    CHECK_NE(shuffled, values);
    CHECK_UNARY(std::is_permutation(shuffled.begin(), shuffled.end(), values.begin()));

    std::vector<int> empty;
    rand_shuffle(empty.begin(), empty.end());
    CHECK_UNARY(empty.empty());
}

TEST_CASE("rand_choice chooses an element of the range")
{
    const auto restore_rng = test::scoped_rng();

    SUBCASE("container")
    {
        const std::vector<int> values{ 3, 1, 4, 1, 5 };
        for (auto i = 0; i < 100; ++i) {
            REQUIRE_NE(std::ranges::find(values, rand_choice(values)), values.end());
        }
    }

    SUBCASE("returns a reference to the element")
    {
        std::vector<int> values{ 1 };
        rand_choice(values) = 2;
        CHECK_EQ(values.front(), 2);
    }

    SUBCASE("borrowed range")
    {
        // 1回では先頭の要素を返す実装も通る。範囲内の値だけが繰り返されることを確かめる。
        constexpr int values[]{ 1, 2, 3 };
        for (auto i = 0; i < 100; ++i) {
            const auto value = rand_choice(std::span(values));
            CAPTURE(value);
            REQUIRE_GE(value, 1);
            REQUIRE_LE(value, 3);
        }
    }

    SUBCASE("EnumRange")
    {
        constexpr auto range = EnumRange(TestEnum::ONE, TestEnum::THREE);
        for (auto i = 0; i < 100; ++i) {
            const auto value = rand_choice(range);
            CAPTURE(static_cast<int>(value));
            REQUIRE_UNARY(value == TestEnum::ONE || value == TestEnum::TWO);
        }
    }

    SUBCASE("initializer_list")
    {
        // 1回では先頭の要素を返す実装も通る。候補のどれかが繰り返されることを確かめる。
        constexpr std::array<int, 3> values{ { 10, 20, 30 } };
        for (auto i = 0; i < 100; ++i) {
            const auto value = rand_choice({ 10, 20, 30 });
            CAPTURE(value);
            REQUIRE_NE(std::ranges::find(values, value), values.end());
        }
    }

    SUBCASE("empty range throws an exception")
    {
        const std::vector<int> empty;
        CHECK_THROWS_AS(rand_choice(empty), std::out_of_range);
    }
}

TEST_CASE("div_round rounds the quotient randomly")
{
    const auto restore_rng = test::scoped_rng();

    CHECK_EQ(div_round(7, 0), 7);
    CHECK_EQ(div_round(10, 5), 2);
    CHECK_EQ(div_round(-10, 5), -2);
    CHECK_EQ(div_round(INT32_MIN, INT32_MIN), 1);
    CHECK_EQ(div_round(INT32_MIN, -1), INT32_MAX);

    for (auto i = 0; i < 100; ++i) {
        const auto positive = div_round(7, 2);
        REQUIRE_UNARY((positive == 3 || positive == 4));
        const auto negative = div_round(-7, 2);
        REQUIRE_UNARY((negative == -3 || negative == -4));
        const auto negative_divisor = div_round(7, -2);
        REQUIRE_UNARY((negative_divisor == -3 || negative_divisor == -4));
    }

    // 期待値が n / d に一致する
    constexpr auto count = 40000;
    auto sum = 0;
    for (auto i = 0; i < count; ++i) {
        sum += div_round(1, 4);
    }

    CHECK_LE(std::abs(static_cast<double>(sum) / count - 0.25), 6.0 * std::sqrt(0.25 * 0.75 / count));
}

TEST_CASE("Functions taking an RNG consume only the given RNG")
{
    const auto restore_rng = test::scoped_rng();

    const auto game_rng_state = get_rng_state();
    xso::rng32 rng(test::DEFAULT_RNG_SEED);
    const auto rng_state = get_rng_state(rng);
    const std::vector<int> values{ 3, 1, 4 };
    ProbabilityTable<int> table;
    table.entry_item(0, 1);
    table.entry_item(1, 1);

    std::ignore = rand_range(rng, 1, 6);
    std::ignore = randint0(rng, 10);
    std::ignore = randint1(rng, 10);
    std::ignore = randnum0<int>(rng, 10);
    std::ignore = randnum1<int>(rng, 10);
    std::ignore = one_in_(rng, 3);
    std::ignore = evaluate_percent(rng, 50);
    std::ignore = rand_choice(rng, values);
    std::ignore = rand_choice(rng, { 1, 2 });
    std::ignore = table.pick_one_at_random(rng);

    CHECK_EQ(get_rng_state(), game_rng_state);
    CHECK_NE(get_rng_state(rng), rng_state);
}

TEST_CASE("Rand_external does not consume the game RNG")
{
    const auto restore_rng = test::scoped_rng();

    const auto state = get_rng_state();
    for (auto i = 0; i < 100; ++i) {
        const auto value = Rand_external(10);
        REQUIRE_UNARY((value >= 0 && value < 10));
    }

    CHECK_EQ(Rand_external(0), 0);
    CHECK_EQ(Rand_external(-1), 0);
    CHECK_EQ(get_rng_state(), state);
}

TEST_CASE("Rand_external_state_init with a seed reproduces the external RNG sequence")
{
    const auto restore_rng = test::scoped_rng();
    const auto external_rng_backup = get_external_rng();
    const auto restore_external_rng = util::make_finalizer([external_rng_backup] { get_external_rng() = external_rng_backup; });

    constexpr uint32_t seed = 12345;
    const auto draw_sequence = [] {
        std::array<int32_t, 16> values{};
        for (auto &value : values) {
            value = Rand_external(1000000);
        }

        return values;
    };

    Rand_external_state_init(seed);
    const auto first = draw_sequence();
    Rand_external_state_init(seed);
    CHECK_EQ(draw_sequence(), first);

    // 同じシードを指定しても、ゲームの乱数生成器とは別の乱数列になる
    Rand_state_init(seed);
    Rand_external_state_init(seed);
    CHECK_NE(get_rng_state(get_external_rng()), get_rng_state());

    // シードを省くと、固定シードの状態から実行毎に異なる状態に初期化し直す
    Rand_external_state_init(seed);
    const auto seeded_state = get_rng_state(get_external_rng());
    Rand_external_state_init();
    CHECK_NE(get_rng_state(get_external_rng()), seeded_state);
}

TEST_CASE("make_keyed_rng returns the same sequence for the same seed, purpose and keys")
{
    const auto restore_rng = test::scoped_rng();
    const auto external_rng_backup = get_external_rng();
    // make_keyed_rng() のシードは実行毎に異なる値に戻し、外部の乱数生成器は元の状態に戻す
    const auto restore_external_rng = util::make_finalizer([external_rng_backup] {
        Rand_external_state_init();
        get_external_rng() = external_rng_backup;
    });

    const auto draw_sequence = [](KeyedRngPurpose purpose, std::initializer_list<int> keys) {
        auto rng = make_keyed_rng(purpose, keys);
        return generate(16, [&rng] { return rng(); });
    };

    constexpr uint32_t seed = 12345;
    Rand_external_state_init(seed);
    const auto first = draw_sequence(KeyedRngPurpose::MAP_SYMBOL, { 100, 5, 7 });

    SUBCASE("the same seed, purpose and keys give the same sequence")
    {
        CHECK_EQ(draw_sequence(KeyedRngPurpose::MAP_SYMBOL, { 100, 5, 7 }), first);
        Rand_external_state_init(seed);
        CHECK_EQ(draw_sequence(KeyedRngPurpose::MAP_SYMBOL, { 100, 5, 7 }), first);
    }

    SUBCASE("a different key, order of keys, purpose or seed gives a different sequence")
    {
        CHECK_NE(draw_sequence(KeyedRngPurpose::MAP_SYMBOL, { 101, 5, 7 }), first);
        CHECK_NE(draw_sequence(KeyedRngPurpose::MAP_SYMBOL, { 100, 7, 5 }), first);
        CHECK_NE(draw_sequence(KeyedRngPurpose::BOLT_COLOR, { 100, 5, 7 }), first);
        Rand_external_state_init(seed + 1);
        CHECK_NE(draw_sequence(KeyedRngPurpose::MAP_SYMBOL, { 100, 5, 7 }), first);
    }

    SUBCASE("the sequence is platform-independent")
    {
        auto rng = make_keyed_rng(KeyedRngPurpose::MAP_SYMBOL, { 100, 5, 7 });
        const std::vector<int> expected{ 66, 53, 1, 24, 37, 23, 62, 56, 88, 67, 100, 49, 56, 92, 27, 30, 90, 68, 26, 89 };
        CHECK_EQ(generate(20, [&rng] { return rand_range(rng, 1, 100); }), expected);
    }

    SUBCASE("neither the game RNG nor the external RNG is consumed")
    {
        const auto game_rng_state = get_rng_state();
        const auto external_rng_state = get_rng_state(get_external_rng());
        std::ignore = draw_sequence(KeyedRngPurpose::MAP_SYMBOL, { 100, 5, 7 });
        CHECK_EQ(get_rng_state(), game_rng_state);
        CHECK_EQ(get_rng_state(get_external_rng()), external_rng_state);
    }
}
