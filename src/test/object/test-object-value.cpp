#include "object-enchant/object-ego.h"
#include "object/object-value.h"
#include "object/tval-types.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/baseitem/baseitem-list.h"
#include "system/baseitem/baseitem-record.h"
#include "system/baseitem/baseitem-records.h"
#include "system/item/item-entity.h"
#include "test/scoped-ego-list.h"
#include "test/scoped-vector-wrapper.h"
#include <doctest/doctest.h>
#include <limits>

/*!
 * @brief 対象モジュールの数値境界と通常値の計算結果を確認する
 */
TEST_CASE("object_value_real composes base and ego prices before save saturation")
{
    test::ScopedEgoList saved_egos;
    auto &ego = egos_info.try_emplace(EgoType::A_MORGUL).first->second;
    ego.cost = 12345;
    test::ScopedVectorWrapper<BaseitemList> saved_items{ BaseitemList::get_instance() };
    test::ScopedVectorWrapper<BaseitemRecords> saved_records{ BaseitemRecords::get_instance() };
    BaseitemRecords::get_instance().initialize(2);
    auto &items = BaseitemList::get_instance();
    items.resize(2);
    auto &base = items.get_baseitem(1);
    base.name = "Test";
    base.bi_key = BaseitemKey(ItemKindType::RING, 1);
    base.cost = 99999999;
    ego.cost = 67108863;
    ItemEntity item;
    item.bi_id = 1;
    item.bi_key = base.bi_key;
    item.ego_idx = EgoType::A_MORGUL;
    CHECK_EQ(object_value_real(&item), 167108862);
    base.cost = 50;
    ego.cost = 100;
    CHECK_EQ(object_value_real(&item), 150);
}

/*!
 * @brief 対象モジュールの数値境界と通常値の計算結果を確認する
 */
TEST_CASE("clamp_price bounds computed money to PRICE storage")
{
    CHECK_EQ(clamp_price(-1), 0);
    CHECK_EQ(clamp_price(150), 150);
    CHECK_EQ(clamp_price(int64_t{ std::numeric_limits<PRICE>::max() } + 1), std::numeric_limits<PRICE>::max());
}
