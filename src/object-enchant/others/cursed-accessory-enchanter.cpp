/*!
 * @file cursed-accessory-enchanter.cpp
 * @brief 指輪とアミュレットを呪われたエゴにする処理の実装
 */

#include "object-enchant/others/cursed-accessory-enchanter.h"
#include "object-enchant/trc-types.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/item/item-entity.h"
#include "term/z-rand.h"

/*!
 * @brief 装飾品の修正値を負にし、候補から選んだエゴと重い呪いを付ける
 * @param item 呪う装飾品
 * @param candidates エゴの候補。excluded_flag の無い候補を1つ以上含めること
 * @details 正の修正値と pval は符号を反転し、生成時にランダムに付いた耐性や ESP などの特性は残さない。
 * 選んだエゴを付けられないときは、付けられるエゴが出るまで引き直す。
 */
void CursedAccessoryEnchanter::enchant(ItemEntity &item, std::span<const CursedEgoCandidate> candidates)
{
    const auto negate_positive = [](auto &value) {
        if (value > 0) {
            value = 0 - value;
        }
    };
    negate_positive(item.to_h);
    negate_positive(item.to_d);
    negate_positive(item.to_a);
    negate_positive(item.pval);

    item.art_flags.clear();
    const auto &baseitem = item.get_baseitem();
    while (!item.is_ego()) {
        const auto &[ego, excluded_flag] = rand_choice(candidates);
        if (excluded_flag && baseitem.flags.has(*excluded_flag)) {
            continue;
        }

        item.ego_idx = ego;
    }

    item.set_identification_flag(IdentificationFlag::BROKEN);
    item.curse_flags.set({ CurseTraitType::CURSED, CurseTraitType::HEAVY_CURSE });
}
