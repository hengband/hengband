/*!
 * @file test-death-spell-relocator.cpp
 * @brief 古いセーブデータの暗黒領域の呪文番号の読み替えのテスト
 */

#include "load/death-spell-relocator.h"
#include <cstdint>
#include <doctest/doctest.h>
#include <set>

TEST_CASE("DeathSpellRelocator::relocate moves kept spells to their current ids")
{
    CHECK_EQ(DeathSpellRelocator::relocate(1), 1); // 呪殺弾
    CHECK_EQ(DeathSpellRelocator::relocate(2), 0); // 邪悪感知
    CHECK_EQ(DeathSpellRelocator::relocate(8), 8); // エントロピーの球
    CHECK_EQ(DeathSpellRelocator::relocate(11), 12); // モンスター消滅
    CHECK_EQ(DeathSpellRelocator::relocate(13), 11); // 吸血の矢
    CHECK_EQ(DeathSpellRelocator::relocate(14), 14); // 反魂の術
    CHECK_EQ(DeathSpellRelocator::relocate(15), 22); // 抹殺
    CHECK_EQ(DeathSpellRelocator::relocate(17), 16); // 悪霊召喚
    CHECK_EQ(DeathSpellRelocator::relocate(18), 9); // 暗黒の矢
    CHECK_EQ(DeathSpellRelocator::relocate(21), 21); // 生命吸収
    CHECK_EQ(DeathSpellRelocator::relocate(22), 15); // 死の言魂
    CHECK_EQ(DeathSpellRelocator::relocate(23), 28); // 暗黒の嵐
    CHECK_EQ(DeathSpellRelocator::relocate(24), 24); // 死の光線
    CHECK_EQ(DeathSpellRelocator::relocate(25), 25); // 死者召喚
    CHECK_EQ(DeathSpellRelocator::relocate(26), 13); // 死者の秘伝
    CHECK_EQ(DeathSpellRelocator::relocate(27), 20); // 吸血鬼変化
    CHECK_EQ(DeathSpellRelocator::relocate(29), 27); // 周辺抹殺
    CHECK_EQ(DeathSpellRelocator::relocate(30), 30); // 地獄の劫火
    CHECK_EQ(DeathSpellRelocator::relocate(31), 31); // 幽体化
}

TEST_CASE("DeathSpellRelocator::relocate returns nullopt for removed spells")
{
    for (const auto old_id : { 0, 3, 4, 5, 6, 7, 9, 10, 12, 16, 19, 20, 28 }) {
        CAPTURE(old_id);
        CHECK_UNARY_FALSE(DeathSpellRelocator::relocate(old_id).has_value());
    }
}

TEST_CASE("DeathSpellRelocator::relocate returns nullopt for out-of-range ids")
{
    CHECK_UNARY_FALSE(DeathSpellRelocator::relocate(-1).has_value());
    CHECK_UNARY_FALSE(DeathSpellRelocator::relocate(32).has_value());
    CHECK_UNARY_FALSE(DeathSpellRelocator::relocate(63).has_value());
}

TEST_CASE("DeathSpellRelocator::relocate never maps two spells to the same id")
{
    std::set<int> new_ids;
    for (auto old_id = 0; old_id < 32; old_id++) {
        const auto new_id = DeathSpellRelocator::relocate(old_id);
        if (!new_id) {
            continue;
        }

        CAPTURE(old_id);
        CHECK_GE(*new_id, 0);
        CHECK_LT(*new_id, 32);
        CHECK_UNARY(new_ids.insert(*new_id).second);
    }

    CHECK_EQ(new_ids.size(), 19);
}

TEST_CASE("DeathSpellRelocator::relocate_flags moves bits and drops removed spells")
{
    CHECK_EQ(DeathSpellRelocator::relocate_flags(0), 0U);

    // 邪悪感知 (2 -> 0) と呪殺弾 (1 -> 1)
    CHECK_EQ(DeathSpellRelocator::relocate_flags((1U << 2) | (1U << 1)), (1U << 0) | (1U << 1));

    // 無生命感知 (0)、悪臭雲 (3)、経験値復活 (28) は今の並びに無い
    CHECK_EQ(DeathSpellRelocator::relocate_flags((1U << 0) | (1U << 3) | (1U << 28)), 0U);

    // 暗黒の矢 (18 -> 9)、暗黒の嵐 (23 -> 28)、幽体化 (31 -> 31) と、無くなった狂戦士化 (16)
    constexpr uint32_t old_flags = (1U << 18) | (1U << 23) | (1U << 31) | (1U << 16);
    CHECK_EQ(DeathSpellRelocator::relocate_flags(old_flags), (1U << 9) | (1U << 28) | (1U << 31));
}

TEST_CASE("DeathSpellRelocator::relocate_flags keeps nineteen spells of a full set")
{
    const auto flags = DeathSpellRelocator::relocate_flags(0xffffffffU);
    auto num_bits = 0;
    for (auto spell_id = 0; spell_id < 32; spell_id++) {
        if ((flags & (1U << spell_id)) != 0) {
            num_bits++;
        }
    }

    CHECK_EQ(num_bits, 19);

    // 新しく入った呪文の番号には、古いセーブからは何も移らない
    for (const auto new_id : { 2, 3, 4, 5, 6, 7, 10, 17, 18, 19, 23, 26, 29 }) {
        CAPTURE(new_id);
        CHECK_EQ(flags & (1U << new_id), 0U);
    }
}

TEST_CASE("DeathSpellRelocator::count_removed counts only removed spells")
{
    CHECK_EQ(DeathSpellRelocator::count_removed(0), 0);
    CHECK_EQ(DeathSpellRelocator::count_removed(0xffffffffU), 13);
    CHECK_EQ(DeathSpellRelocator::count_removed((1U << 1) | (1U << 2)), 0);
    CHECK_EQ(DeathSpellRelocator::count_removed((1U << 0) | (1U << 1) | (1U << 3)), 2);
    CHECK_EQ(DeathSpellRelocator::count_removed((1U << 28) | (1U << 30)), 1);
}
