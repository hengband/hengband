/*!
 * @brief 店舗処理関係のユーティリティ
 * @date 2020/03/20
 * @author Hourier
 */

#include "store/store-util.h"
#include "object-enchant/item-feeling.h"
#include "object/object-value.h"
#include "object/tval-types.h"
#include "store/store-owners.h"
#include "system/item/item-entity.h"
#include <algorithm>

/*!
 * @brief 店舗を生成する
 * @param sale_type 店舗の種類
 */
Store::Store(StoreSaleType sale_type)
    : sale_type(sale_type)
{
}

/*!
 * @brief 店舗のオブジェクト数を増やす
 * @param i_idx 増やしたいアイテムのインベントリID
 * @param num 増やしたい数
 */
void Store::increase_item(short i_idx, int item_num)
{
    auto &item = *this->stock[i_idx];
    auto cnt = item.number + item_num;
    if (cnt > 255) {
        cnt = 255;
    } else if (cnt < 0) {
        cnt = 0;
    }

    item_num = cnt - item.number;
    item.number += item_num;
}

/*!
 * @brief 個数が 0 になったアイテムを取り除く
 * @param i_idx 調べるアイテムのインデックス
 */
void Store::optimize_item(short i_idx)
{
    const auto &item = *this->stock[i_idx];
    if (!item.is_valid() || (item.number != 0)) {
        return;
    }

    this->remove_item(i_idx);
}

/*!
 * @brief 店舗のアイテムを取り除き、後ろのアイテムを詰める
 * @param i_idx 取り除くアイテムのインデックス (0 以上 stock_num 未満)
 */
void Store::remove_item(short i_idx)
{
    const auto begin = this->stock.begin();
    std::rotate(begin + i_idx, begin + i_idx + 1, begin + this->stock_num);
    this->stock_num--;
    this->stock[this->stock_num]->wipe();
}

/*!
 * @brief 店舗の品揃え変化のためにアイテムを削除する
 */
void Store::delete_item()
{
    const auto what = randnum0<short>(this->stock_num);
    auto num = this->stock[what]->number;
    if (one_in_(2)) {
        num = (num + 1) / 2;
    }

    if (one_in_(2)) {
        num = 1;
    }

    if (this->stock[what]->is_wand_rod()) {
        this->stock[what]->pval -= num * this->stock[what]->pval / this->stock[what]->number;
    }

    this->increase_item(what, -num);
    this->optimize_item(what);
}

/*!
 * @brief 店舗販売中の杖と魔法棒のpvalのリストを返す
 * @param j_ptr これから売ろうとしているオブジェクト
 * @return plavリスト(充填数)
 * @details 回数の違う杖と魔法棒がスロットを圧迫するのでスロット数制限をかける
 */
std::vector<short> Store::collect_same_magic_device_pvals(ItemEntity &item)
{
    std::vector<short> list;
    for (short i = 0; i < this->stock_num; i++) {
        auto &item_store = *this->stock[i];
        if ((&item_store == &item) || (item_store.bi_id != item.bi_id) || !item_store.is_wand_staff()) {
            continue;
        }

        list.push_back(item_store.pval);
    }

    return list;
}

/*!
 * @brief 店舗に並べた品を重ね合わせる
 * @param item1 重ね合わせられて残る方のアイテムへの参照
 * @param item2 重ね合わせるて消える方のアイテムへの参照
 */
static void store_object_absorb(ItemEntity &item1, const ItemEntity &item2)
{
    const auto max_num = (item1.bi_key.tval() == ItemKindType::ROD) ? std::min(99, MAX_SHORT / item1.get_baseitem_pval()) : 99;
    const auto total = item1.number + item2.number;
    const auto diff = (total > max_num) ? total - max_num : 0;
    item1.number = (total > max_num) ? max_num : total;
    if (item1.is_wand_rod()) {
        item1.pval += item2.pval * (item2.number - diff) / item2.number;
    }
}

/*!
 * @brief 店舗のアイテムをソートするための比較関数
 *
 * @param item1 比較対象アイテムへの参照
 * @param item2 比較対象アイテムへの参照
 * @return item1の方が上位ならばTRUEを返す。
 */
static bool store_item_sort_comp(const ItemEntity &item1, const ItemEntity &item2)
{
    const auto item1_tval = item1.bi_key.tval();
    const auto item2_tval = item2.bi_key.tval();
    if (item1_tval > item2_tval) {
        return true;
    }
    if (item1_tval < item2_tval) {
        return false;
    }

    const auto item1_sval = item1.bi_key.sval();
    const auto item2_sval = item2.bi_key.sval();
    if (item1_sval < item2_sval) {
        return true;
    }
    if (item1_sval > item2_sval) {
        return false;
    }

    if (item1_tval == ItemKindType::ROD) {
        if (item1.pval < item2.pval) {
            return true;
        }
        if (item1.pval > item2.pval) {
            return false;
        }
    }

    return item1.calc_price() > item2.calc_price();
}

/*!
 * @brief 店舗にオブジェクトを加える
 * @param item 加えたいオブジェクトの構造体参照ポインタ
 * @return 収めた先の商品インデックス. 但し無価値アイテムはnullopt (店頭に並べない)
 */
tl::optional<int> Store::carry(ItemEntity &item)
{
    const auto value = item.calc_price();
    if (value <= 0) {
        return tl::nullopt;
    }

    item.set_identification_flag(IdentificationFlag::FULL_KNOWN);
    item.inscription.reset();
    item.feeling = FEEL_NONE;
    for (auto slot = 0; slot < this->stock_num; slot++) {
        auto &item_store = *this->stock[slot];
        if (item_store.is_similar_for_store(item)) {
            store_object_absorb(item_store, item);
            return slot;
        }
    }

    if (this->stock_num >= this->stock_size) {
        return tl::nullopt;
    }

    const auto first = this->stock.begin();
    const auto last = first + this->stock_num;
    const auto slot_it = std::find_if(first, last,
        [&](const auto &item_store) { return store_item_sort_comp(item, *item_store); });
    const auto slot = std::distance(first, slot_it);

    std::rotate(first + slot, last, last + 1);

    this->stock_num++;
    *this->stock[slot] = item.clone();
    return slot;
}

/*!
 * @brief 店舗の種類を返す
 * @return 店舗の種類
 */
StoreSaleType Store::get_sale_type() const
{
    return this->sale_type;
}

/*!
 * @brief 店舗の現在の店主を返す
 * @return 店主の情報
 */
const owner_type &Store::get_owner() const
{
    return owners.at(this->sale_type).at(this->owner);
}

/*!
 * @brief 我が家・博物館で品を重ねるときに、銘と割引を無視して重ねるオプションに従うかを返す
 * @return 我が家なら従う (博物館では銘と割引が同じ品だけを重ねる)
 */
bool Store::allows_stack_force() const
{
    return this->sale_type == StoreSaleType::HOME;
}
