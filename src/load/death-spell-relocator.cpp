/*!
 * @file death-spell-relocator.cpp
 * @brief 古いセーブデータの暗黒領域の呪文番号を、今の並びへ読み替えるクラスの実装
 */

#include "load/death-spell-relocator.h"
#include "player/player-realm.h"
#include "realm/realm-types.h"
#include "system/player-type-definition.h"
#include <algorithm>
#include <array>
#include <bit>
#include <vector>

namespace {
//! 領域 1 つ分の呪文の数
constexpr auto SPELLS_PER_REALM = 32;

//! 今の並びに無い呪文
constexpr auto REMOVED = -1;

//! セーブデータのバージョン 35 までの呪文番号を添字にした、今の呪文番号の表
constexpr std::array<int, SPELLS_PER_REALM> CURRENT_SPELL_IDS{ {
    REMOVED, // 無生命感知
    1, // 呪殺弾
    0, // 邪悪感知
    REMOVED, // 悪臭雲
    REMOVED, // 黒い眠り
    REMOVED, // 耐毒
    REMOVED, // 恐慌
    REMOVED, // アンデッド従属
    8, // エントロピーの球
    REMOVED, // 地獄の矢
    REMOVED, // 殺戮雲
    12, // モンスター消滅
    REMOVED, // 毒の刃
    11, // 吸血の矢
    14, // 反魂の術
    22, // 抹殺
    REMOVED, // 狂戦士化
    16, // 悪霊召喚
    9, // 暗黒の矢
    REMOVED, // 狂乱戦士
    REMOVED, // 吸血の刃
    21, // 生命吸収
    15, // 死の言魂
    28, // 暗黒の嵐
    24, // 死の光線
    25, // 死者召喚
    13, // 死者の秘伝
    20, // 吸血鬼変化
    REMOVED, // 経験値復活
    27, // 周辺抹殺
    30, // 地獄の劫火
    31, // 幽体化
} };

/*!
 * @brief 領域 1 つ分の習得状態を、今の並びへ読み替える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param is_realm1 第1領域なら true、第2領域なら false
 * @details 無くなった呪文は、習得も忘却も取り消し、呪文 1 つにつき 1 を覚えた数から引く。空いた分は学び直せる。
 * さらに学んで増えた分は、その回数を呪文ごとに保存していないので引かない。その学習で上げた熟練度も引き継がない。
 * 無くなった呪文の番号に入った呪文は、熟練度 0 から始める
 */
void relocate_realm(PlayerType *player_ptr, bool is_realm1)
{
    auto &learned = is_realm1 ? player_ptr->spell_learned1 : player_ptr->spell_learned2;
    auto &worked = is_realm1 ? player_ptr->spell_worked1 : player_ptr->spell_worked2;
    auto &forgotten = is_realm1 ? player_ptr->spell_forgotten1 : player_ptr->spell_forgotten2;
    const auto num_removed = DeathSpellRelocator::count_removed(learned | forgotten);
    player_ptr->learned_spells = static_cast<short>(std::max(player_ptr->learned_spells - num_removed, 0));
    learned = DeathSpellRelocator::relocate_flags(learned);
    worked = DeathSpellRelocator::relocate_flags(worked);
    forgotten = DeathSpellRelocator::relocate_flags(forgotten);

    const auto offset = is_realm1 ? 0 : SPELLS_PER_REALM;
    std::array<short, SPELLS_PER_REALM> exps{};
    for (auto old_id = 0; old_id < SPELLS_PER_REALM; old_id++) {
        if (const auto new_id = DeathSpellRelocator::relocate(old_id); new_id) {
            exps[*new_id] = player_ptr->spell_exp[offset + old_id];
        }
    }

    std::ranges::copy(exps, player_ptr->spell_exp + offset);

    std::vector<int> order;
    for (const auto spell_id : player_ptr->spell_order_learned) {
        if ((spell_id < SPELLS_PER_REALM) != is_realm1) {
            order.push_back(spell_id);
            continue;
        }

        if (const auto new_id = DeathSpellRelocator::relocate(spell_id - offset); new_id) {
            order.push_back(offset + *new_id);
        }
    }

    player_ptr->spell_order_learned = std::move(order);
}
}

/*!
 * @brief 古い呪文番号を、今の呪文番号へ読み替える
 * @param old_spell_id セーブデータのバージョン 35 までの呪文番号 (0～31)
 * @return 今の呪文番号。今の並びに無い呪文と、範囲外の番号は tl::nullopt
 */
tl::optional<int> DeathSpellRelocator::relocate(int old_spell_id)
{
    if ((old_spell_id < 0) || (old_spell_id >= SPELLS_PER_REALM)) {
        return tl::nullopt;
    }

    const auto new_spell_id = CURRENT_SPELL_IDS[old_spell_id];
    if (new_spell_id == REMOVED) {
        return tl::nullopt;
    }

    return new_spell_id;
}

/*!
 * @brief 呪文ごとのビットフラグを、今の並びへ読み替える
 * @param old_flags 古い呪文番号をビット位置にしたフラグ
 * @return 今の呪文番号をビット位置にしたフラグ。今の並びに無い呪文のビットは落とす
 */
uint32_t DeathSpellRelocator::relocate_flags(uint32_t old_flags)
{
    uint32_t flags = 0;
    for (auto old_id = 0; old_id < SPELLS_PER_REALM; old_id++) {
        const auto new_id = relocate(old_id);
        if (new_id && ((old_flags & (1U << old_id)) != 0)) {
            flags |= 1U << *new_id;
        }
    }

    return flags;
}

/*!
 * @brief フラグが立っている呪文のうち、今の並びに無いものを数える
 * @param old_flags 古い呪文番号をビット位置にしたフラグ
 * @return 今の並びに無い呪文の数
 */
int DeathSpellRelocator::count_removed(uint32_t old_flags)
{
    uint32_t removed_flags = 0;
    for (auto old_id = 0; old_id < SPELLS_PER_REALM; old_id++) {
        if (!relocate(old_id)) {
            removed_flags |= 1U << old_id;
        }
    }

    return std::popcount(old_flags & removed_flags);
}

/*!
 * @brief プレイヤーが暗黒領域を選んでいたら、呪文の習得状態を今の並びへ読み替える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details 読み替えるのは、習得・試行・忘却のフラグ、熟練度、覚えた順の記録と、覚えた数である。
 * 熟練度と覚えた順の記録は、第1領域の呪文を 0～31、第2領域の呪文を 32～63 で持つ
 */
void DeathSpellRelocator::relocate_player(PlayerType *player_ptr)
{
    PlayerRealm pr(player_ptr);
    if (pr.realm1().equals(RealmType::DEATH)) {
        relocate_realm(player_ptr, true);
    }

    if (pr.realm2().equals(RealmType::DEATH)) {
        relocate_realm(player_ptr, false);
    }
}
