/*!
 * @file test-store-util.cpp
 * @brief 店舗 (Store) のテスト
 *
 * 店舗が自分の種類を保持し、その種類と店主の番号から店主の情報を引けることと、
 * 在庫からアイテムを取り除いて後ろを詰めることを検証する。
 */

#include "store/store-util.h"

#include "store/store-owners.h"
#include "system/item/item-entity.h"

#include <doctest/doctest.h>
#include <initializer_list>
#include <memory>
#include <vector>

TEST_CASE("Store keeps the sale type it was created with")
{
    for (const auto sale_type : STORE_SALE_TYPE_LIST) {
        CAPTURE(sale_type);
        const Store store(sale_type);
        CHECK_EQ(store.get_sale_type(), sale_type);
    }
}

TEST_CASE("Store::get_owner returns the owner of its sale type and owner index")
{
    for (const auto &[sale_type, owner_list] : owners) {
        CAPTURE(sale_type);
        Store store(sale_type);
        for (auto i = 0U; i < owner_list.size(); ++i) {
            CAPTURE(i);
            store.owner = static_cast<uint8_t>(i);
            CHECK_EQ(&store.get_owner(), &owner_list[i]);
        }
    }
}

namespace {
/*!
 * @brief 店舗の在庫に、ベースアイテムの番号を目印にしたアイテムを並べる
 * @param store 並べる店舗
 * @param bi_ids 並べるアイテムのベースアイテムの番号
 * @param stock_size 在庫の枠の数
 */
void stock_items(Store &store, std::initializer_list<short> bi_ids, short stock_size)
{
    REQUIRE_LE(bi_ids.size(), static_cast<size_t>(stock_size));
    store.stock.clear();
    for (auto i = 0; i < stock_size; ++i) {
        store.stock.push_back(std::make_unique<ItemEntity>());
    }

    store.stock_size = stock_size;
    store.stock_num = 0;
    for (const auto bi_id : bi_ids) {
        auto &item = *store.stock[store.stock_num++];
        item.bi_id = bi_id;
        item.number = 1;
    }
}

/*!
 * @brief 店舗の在庫の枠に並んでいるアイテムのベースアイテムの番号を返す
 * @param store 調べる店舗
 * @return 枠ごとのベースアイテムの番号 (空きの枠は 0)
 */
std::vector<short> stocked_ids(const Store &store)
{
    std::vector<short> ids;
    for (const auto &item : store.stock) {
        ids.push_back(item->bi_id);
    }

    return ids;
}
}

TEST_CASE("Store::remove_item removes the item and moves the following items forward")
{
    Store store(StoreSaleType::GENERAL);
    stock_items(store, { 11, 12, 13, 14 }, 5);
    store.remove_item(1);
    CHECK_EQ(store.stock_num, 3);
    CHECK_EQ(stocked_ids(store), std::vector<short>{ 11, 13, 14, 0, 0 });
    CHECK_EQ(store.stock[3]->number, 0);
}

TEST_CASE("Store::remove_item removes the first and the last item")
{
    Store store(StoreSaleType::GENERAL);
    stock_items(store, { 11, 12, 13 }, 4);
    store.remove_item(0);
    CHECK_EQ(store.stock_num, 2);
    CHECK_EQ(stocked_ids(store), std::vector<short>{ 12, 13, 0, 0 });

    store.remove_item(1);
    CHECK_EQ(store.stock_num, 1);
    CHECK_EQ(stocked_ids(store), std::vector<short>{ 12, 0, 0, 0 });
}

TEST_CASE("Store::optimize_item removes only an item whose number is zero")
{
    Store store(StoreSaleType::GENERAL);
    stock_items(store, { 11, 12, 13 }, 4);
    store.optimize_item(1);
    CHECK_EQ(store.stock_num, 3);
    CHECK_EQ(stocked_ids(store), std::vector<short>{ 11, 12, 13, 0 });

    // 空きの枠は取り除かない
    store.optimize_item(3);
    CHECK_EQ(store.stock_num, 3);
    CHECK_EQ(stocked_ids(store), std::vector<short>{ 11, 12, 13, 0 });

    store.stock[1]->number = 0;
    store.optimize_item(1);
    CHECK_EQ(store.stock_num, 2);
    CHECK_EQ(stocked_ids(store), std::vector<short>{ 11, 13, 0, 0 });
}
