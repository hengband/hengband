/*!
 * @file test-mind-priest.cpp
 * @brief プリーストの処理 (mind/mind-priest.cpp) のテスト
 *
 * プリーストにふさわしい祝福が第一領域の善悪で決まることと、武器に祝福を与える判定を確かめる。
 */

#include "mind/mind-priest.h"
#include "object-enchant/object-ego.h"
#include "object-enchant/tr-types.h"
#include "object-enchant/trc-types.h"
#include "object/tval-types.h"
#include "player/player-realm.h"
#include "realm/realm-types.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/baseitem/baseitem-list.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "test/scoped-ego-list.h"
#include "test/scoped-rng.h"
#include "test/scoped-vector-wrapper.h"
#include <doctest/doctest.h>
#include <memory>

namespace {

/*!
 * @brief 特性を持たない剣のベースアイテムを 1 種類だけ用意し、修正値 (+3,+3) のそのアイテムを返す
 * @details 呼び出し側は、先に ScopedVectorWrapper<BaseitemList> でベースアイテムの一覧を退避しておく。
 */
ItemEntity make_plain_sword()
{
    auto &baseitems = BaseitemList::get_instance();
    baseitems.resize(2);
    auto &baseitem = baseitems.get_baseitem(1);
    baseitem.name = "Test";
    baseitem.bi_key = BaseitemKey(ItemKindType::SWORD, 1);
    ItemEntity item;
    item.bi_id = 1;
    item.bi_key = baseitem.bi_key;
    item.to_h = 3;
    item.to_d = 3;
    return item;
}

}

TEST_CASE("get_priest_blessing follows the alignment of the first realm")
{
    auto player_unique = std::make_unique<PlayerType>();
    auto *const player_ptr = player_unique.get();
    PlayerRealm pr(player_ptr);

    // 善の領域 (生命・破邪) は善の神の祝福
    pr.set(RealmType::LIFE);
    CHECK_EQ(get_priest_blessing(player_ptr), TR_BLESSED);
    pr.set(RealmType::CRUSADE);
    CHECK_EQ(get_priest_blessing(player_ptr), TR_BLESSED);

    // 悪の領域 (暗黒・悪魔) は邪の神の祝福
    pr.set(RealmType::DEATH);
    CHECK_EQ(get_priest_blessing(player_ptr), TR_BLESSED_EVIL);
    pr.set(RealmType::DAEMON);
    CHECK_EQ(get_priest_blessing(player_ptr), TR_BLESSED_EVIL);
}

TEST_CASE("get_priest_blessing ignores the second realm")
{
    auto player_unique = std::make_unique<PlayerType>();
    auto *const player_ptr = player_unique.get();
    PlayerRealm pr(player_ptr);

    pr.set(RealmType::LIFE, RealmType::SORCERY);
    CHECK_EQ(get_priest_blessing(player_ptr), TR_BLESSED);
    pr.set(RealmType::DEATH, RealmType::SORCERY);
    CHECK_EQ(get_priest_blessing(player_ptr), TR_BLESSED_EVIL);
}

TEST_CASE("get_other_blessing returns the blessing of the other gods")
{
    CHECK_EQ(get_other_blessing(TR_BLESSED), TR_BLESSED_EVIL);
    CHECK_EQ(get_other_blessing(TR_BLESSED_EVIL), TR_BLESSED);
}

TEST_CASE("apply_blessing_to_weapon always blesses a weapon that is neither an artifact nor an ego")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };
    auto item = make_plain_sword();

    const auto outcome = apply_blessing_to_weapon(item, TR_BLESSED);
    CHECK_EQ(outcome.result, BlessWeaponResult::BLESSED);
    CHECK_UNARY_FALSE(outcome.is_curse_removed);
    CHECK_UNARY_FALSE(outcome.is_disenchanted);
    CHECK_UNARY(item.art_flags.has(TR_BLESSED));
    CHECK_EQ(item.discount, 99);
    CHECK_EQ(item.to_h, 3);
    CHECK_EQ(item.to_d, 3);
}

TEST_CASE("apply_blessing_to_weapon leaves a blessed weapon as it is")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };
    auto item = make_plain_sword();
    item.art_flags.set(TR_BLESSED);

    const auto outcome = apply_blessing_to_weapon(item, TR_BLESSED);
    CHECK_EQ(outcome.result, BlessWeaponResult::ALREADY_BLESSED);
    CHECK_EQ(item.discount, 0);
}

TEST_CASE("apply_blessing_to_weapon removes a light curse and then blesses the weapon")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };
    auto item = make_plain_sword();
    item.curse_flags.set(CurseTraitType::CURSED);

    const auto outcome = apply_blessing_to_weapon(item, TR_BLESSED);
    CHECK_EQ(outcome.result, BlessWeaponResult::BLESSED);
    CHECK_UNARY(outcome.is_curse_removed);
    CHECK_UNARY_FALSE(item.is_cursed());
    CHECK_UNARY(item.art_flags.has(TR_BLESSED));
}

TEST_CASE("apply_blessing_to_weapon is disturbed by a curse that cannot be removed")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };
    for (const auto curse : { CurseTraitType::PERMA_CURSE, CurseTraitType::PERSISTENT_CURSE }) {
        CAPTURE(static_cast<int>(curse));
        auto item = make_plain_sword();
        item.curse_flags.set({ CurseTraitType::CURSED, curse });

        const auto outcome = apply_blessing_to_weapon(item, TR_BLESSED);
        CHECK_EQ(outcome.result, BlessWeaponResult::DISTURBED);
        CHECK_UNARY_FALSE(outcome.is_curse_removed);
        CHECK_UNARY(item.curse_flags.has(curse));
        CHECK_UNARY(item.art_flags.has_not(TR_BLESSED));
    }
}

TEST_CASE("apply_blessing_to_weapon is resisted by an ego weapon two times out of three")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };
    test::ScopedEgoList saved_egos;
    egos_info.try_emplace(EgoType::A_MORGUL);

    constexpr auto trials = 300U;
    auto blessed_count = 0;
    for (auto seed = 1U; seed <= trials; seed++) {
        const auto restore_rng = test::scoped_rng(seed);
        auto item = make_plain_sword();
        item.ego_idx = EgoType::A_MORGUL;

        const auto outcome = apply_blessing_to_weapon(item, TR_BLESSED);
        CAPTURE(seed);
        if (outcome.result == BlessWeaponResult::BLESSED) {
            blessed_count++;
            CHECK_UNARY(item.art_flags.has(TR_BLESSED));
            CHECK_EQ(item.to_h, 3);
            CHECK_EQ(item.to_d, 3);
            continue;
        }

        // 抵抗されると祝福は付かず、正の修正値が 1 ずつ下がる
        REQUIRE_EQ(outcome.result, BlessWeaponResult::RESISTED);
        CHECK_UNARY(outcome.is_disenchanted);
        CHECK_UNARY(item.art_flags.has_not(TR_BLESSED));
        CHECK_EQ(item.to_h, 2);
        CHECK_EQ(item.to_d, 2);
        CHECK_EQ(item.discount, 0);
    }

    // シードを固定しているので回数は毎回同じ。3 分の 1 (100 回) の前後であることだけを確かめる
    CHECK_GT(blessed_count, 70);
    CHECK_LT(blessed_count, 130);
}

TEST_CASE("apply_blessing_to_weapon gives the blessing of the gods of evil")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };
    auto item = make_plain_sword();

    const auto outcome = apply_blessing_to_weapon(item, TR_BLESSED_EVIL);
    CHECK_EQ(outcome.result, BlessWeaponResult::BLESSED);
    CHECK_UNARY(item.art_flags.has(TR_BLESSED_EVIL));
    CHECK_UNARY(item.art_flags.has_not(TR_BLESSED));
    CHECK_EQ(item.discount, 99);

    // 同じ祝福をもう一度与えても何も起きない
    item.discount = 0;
    const auto second_outcome = apply_blessing_to_weapon(item, TR_BLESSED_EVIL);
    CHECK_EQ(second_outcome.result, BlessWeaponResult::ALREADY_BLESSED);
    CHECK_EQ(item.discount, 0);
}

TEST_CASE("apply_blessing_to_weapon gives the blessing of the gods of evil without touching curses")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };

    // 善の神の祝福なら邪魔される呪いでも、邪の神の祝福は邪魔されず、呪いも解かない
    for (const auto curse : { CurseTraitType::CURSED, CurseTraitType::HEAVY_CURSE, CurseTraitType::PERMA_CURSE, CurseTraitType::PERSISTENT_CURSE }) {
        CAPTURE(static_cast<int>(curse));
        auto item = make_plain_sword();
        item.curse_flags.set({ CurseTraitType::CURSED, curse });

        const auto outcome = apply_blessing_to_weapon(item, TR_BLESSED_EVIL);
        CHECK_EQ(outcome.result, BlessWeaponResult::BLESSED);
        CHECK_UNARY_FALSE(outcome.is_curse_removed);
        CHECK_UNARY(item.curse_flags.has(CurseTraitType::CURSED));
        CHECK_UNARY(item.curse_flags.has(curse));
        CHECK_UNARY(item.art_flags.has(TR_BLESSED_EVIL));
    }
}

TEST_CASE("apply_blessing_to_weapon is rejected by a weapon blessed by the other gods")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };

    SUBCASE("the gods of good do not bless a weapon of the gods of evil")
    {
        auto item = make_plain_sword();
        item.art_flags.set(TR_BLESSED_EVIL);
        item.curse_flags.set(CurseTraitType::CURSED);

        const auto outcome = apply_blessing_to_weapon(item, TR_BLESSED);
        CHECK_EQ(outcome.result, BlessWeaponResult::REJECTED);
        // 拒まれたときは呪いも解かない
        CHECK_UNARY_FALSE(outcome.is_curse_removed);
        CHECK_UNARY(item.is_cursed());
        CHECK_UNARY(item.art_flags.has_not(TR_BLESSED));
        CHECK_UNARY(item.art_flags.has(TR_BLESSED_EVIL));
        CHECK_EQ(item.discount, 0);
    }

    SUBCASE("the gods of evil do not bless a weapon of the gods of good")
    {
        auto item = make_plain_sword();
        item.art_flags.set(TR_BLESSED);

        const auto outcome = apply_blessing_to_weapon(item, TR_BLESSED_EVIL);
        CHECK_EQ(outcome.result, BlessWeaponResult::REJECTED);
        CHECK_UNARY(item.art_flags.has_not(TR_BLESSED_EVIL));
        CHECK_UNARY(item.art_flags.has(TR_BLESSED));
        CHECK_EQ(item.discount, 0);
    }

    SUBCASE("the blessing of the base item also rejects the other gods")
    {
        auto item = make_plain_sword();
        BaseitemList::get_instance().get_baseitem(1).flags.set(TR_BLESSED);

        const auto outcome = apply_blessing_to_weapon(item, TR_BLESSED_EVIL);
        CHECK_EQ(outcome.result, BlessWeaponResult::REJECTED);
        CHECK_UNARY(item.art_flags.has_not(TR_BLESSED_EVIL));
    }
}

TEST_CASE("apply_blessing_to_weapon of the gods of evil is also resisted by an ego weapon")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };
    test::ScopedEgoList saved_egos;
    egos_info.try_emplace(EgoType::A_MORGUL);

    constexpr auto trials = 300U;
    auto blessed_count = 0;
    for (auto seed = 1U; seed <= trials; seed++) {
        const auto restore_rng = test::scoped_rng(seed);
        auto item = make_plain_sword();
        item.ego_idx = EgoType::A_MORGUL;

        const auto outcome = apply_blessing_to_weapon(item, TR_BLESSED_EVIL);
        CAPTURE(seed);
        if (outcome.result == BlessWeaponResult::BLESSED) {
            blessed_count++;
            CHECK_UNARY(item.art_flags.has(TR_BLESSED_EVIL));
            continue;
        }

        REQUIRE_EQ(outcome.result, BlessWeaponResult::RESISTED);
        CHECK_UNARY(outcome.is_disenchanted);
        CHECK_UNARY(item.art_flags.has_not(TR_BLESSED_EVIL));
        CHECK_EQ(item.to_h, 2);
        CHECK_EQ(item.to_d, 2);
    }

    // 善の神の祝福と同じ 3 分の 1 (シードが同じなので回数も同じ)
    CHECK_GT(blessed_count, 70);
    CHECK_LT(blessed_count, 130);
}
