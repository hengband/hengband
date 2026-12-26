/*!
 * @file cursed-accessory-enchanter.h
 * @brief 指輪とアミュレットを呪われたエゴにする処理の定義
 */

#pragma once

#include "object-enchant/tr-types.h"
#include <span>
#include <tl/optional.hpp>

enum class EgoType;
class ItemEntity;

/*!
 * @brief 呪われた装飾品に付けるエゴの候補
 */
struct CursedEgoCandidate {
    EgoType ego;
    tl::optional<tr_type> excluded_flag; //!< ベースアイテムがこの特性を持つなら、このエゴは付けない
};

class CursedAccessoryEnchanter {
public:
    static void enchant(ItemEntity &item, std::span<const CursedEgoCandidate> candidates);
};
