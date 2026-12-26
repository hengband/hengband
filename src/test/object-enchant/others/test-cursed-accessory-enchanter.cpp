/*!
 * @file test-cursed-accessory-enchanter.cpp
 * @brief 指輪とアミュレットを呪われたエゴにする処理のテスト
 */

#include "object-enchant/object-ego.h"
#include "object-enchant/others/cursed-accessory-enchanter.h"
#include "object-enchant/tr-types.h"
#include "object-enchant/trc-types.h"
#include "object/tval-types.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/baseitem/baseitem-list.h"
#include "system/item/item-entity.h"
#include "test/scoped-rng.h"
#include "test/scoped-vector-wrapper.h"
#include <array>
#include <doctest/doctest.h>
#include <initializer_list>
#include <set>

namespace {

constexpr std::array CANDIDATES{
    CursedEgoCandidate{ EgoType::RING_DRAIN_EXP, TR_DRAIN_EXP },
    CursedEgoCandidate{ EgoType::RING_NO_MELEE, tl::nullopt },
    CursedEgoCandidate{ EgoType::RING_AGGRAVATE, TR_AGGRAVATE },
};

/*!
 * @brief 指定の特性を持つ指輪のベースアイテムを 1 種類だけ用意し、そのアイテムを返す
 * @details 呼び出し側は、先に ScopedVectorWrapper<BaseitemList> でベースアイテムの一覧を退避しておく。
 */
ItemEntity make_ring(std::initializer_list<tr_type> flags)
{
    auto &baseitems = BaseitemList::get_instance();
    baseitems.resize(2);
    auto &baseitem = baseitems.get_baseitem(1);
    baseitem.name = "Test";
    baseitem.bi_key = BaseitemKey(ItemKindType::RING, 1);
    baseitem.flags.clear();
    baseitem.flags.set(flags);
    ItemEntity item;
    item.bi_id = 1;
    item.bi_key = baseitem.bi_key;
    return item;
}

std::set<EgoType> collect_egos(const ItemEntity &ring)
{
    std::set<EgoType> egos;
    for (auto i = 0; i < 200; i++) {
        auto item = ring.clone();
        CursedAccessoryEnchanter::enchant(item, CANDIDATES);
        egos.insert(item.ego_idx);
    }

    return egos;
}

}

TEST_CASE("CursedAccessoryEnchanter negates positive modifiers and keeps negative ones")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };
    const auto rng = test::scoped_rng();
    auto item = make_ring({});
    item.to_h = 5;
    item.to_d = -3;
    item.to_a = 7;
    item.pval = 2;

    CursedAccessoryEnchanter::enchant(item, CANDIDATES);
    CHECK_EQ(item.to_h, -5);
    CHECK_EQ(item.to_d, -3);
    CHECK_EQ(item.to_a, -7);
    CHECK_EQ(item.pval, -2);

    auto opposite = make_ring({});
    opposite.to_h = -5;
    opposite.to_d = 3;
    opposite.to_a = -7;
    opposite.pval = -2;

    CursedAccessoryEnchanter::enchant(opposite, CANDIDATES);
    CHECK_EQ(opposite.to_h, -5);
    CHECK_EQ(opposite.to_d, -3);
    CHECK_EQ(opposite.to_a, -7);
    CHECK_EQ(opposite.pval, -2);
}

TEST_CASE("CursedAccessoryEnchanter drops random abilities and marks the item as heavily cursed")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };
    const auto rng = test::scoped_rng();
    auto item = make_ring({});
    item.art_flags.set(TR_RES_POIS);

    CursedAccessoryEnchanter::enchant(item, CANDIDATES);
    CHECK_UNARY(item.art_flags.none());
    CHECK_UNARY(item.has_identification_flag(IdentificationFlag::BROKEN));
    CHECK_UNARY(item.curse_flags.has_all_of({ CurseTraitType::CURSED, CurseTraitType::HEAVY_CURSE }));
}

TEST_CASE("CursedAccessoryEnchanter chooses from every candidate when the base item has no such flags")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };
    const auto rng = test::scoped_rng();
    const std::set<EgoType> expected{ EgoType::RING_DRAIN_EXP, EgoType::RING_NO_MELEE, EgoType::RING_AGGRAVATE };
    CHECK_UNARY(collect_egos(make_ring({})) == expected);
}

TEST_CASE("CursedAccessoryEnchanter skips the egos whose flag the base item already has")
{
    test::ScopedVectorWrapper<BaseitemList> saved_baseitems{ BaseitemList::get_instance() };
    const auto rng = test::scoped_rng();
    const std::set<EgoType> without_drain_exp{ EgoType::RING_NO_MELEE, EgoType::RING_AGGRAVATE };
    CHECK_UNARY(collect_egos(make_ring({ TR_DRAIN_EXP })) == without_drain_exp);

    const std::set<EgoType> only_no_melee{ EgoType::RING_NO_MELEE };
    CHECK_UNARY(collect_egos(make_ring({ TR_DRAIN_EXP, TR_AGGRAVATE })) == only_no_melee);
}
