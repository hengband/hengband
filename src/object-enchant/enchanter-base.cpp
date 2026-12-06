/*!
 * @brief エゴ・ランダムアーティファクト・呪われたアイテムをベースアイテムから生成する処理の基底クラスの実装
 */

#include "object-enchant/enchanter-base.h"
#include "artifact/random-art-generator.h"
#include "object-enchant/object-ego.h"
#include "system/item/item-entity.h"
#include "term/z-rand.h"

/*!
 * @brief エゴの要求が無ければ、確率に応じてランダムアーティファクトにする
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param item 強化するアイテム
 * @param power 生成ランク (2 を超えるとき (デバッグ専用) は必ずランダムアーティファクトにする)
 * @param chance 1/chance の確率でランダムアーティファクトにする。0 なら生成ランクが 2 を超えるときだけにする
 * @return ランダムアーティファクトにしたら true
 * @details エゴの要求があるとき、生成ランクが 2 を超えるとき、chance が 0 のときは、乱数を引かない
 */
bool EnchanterBase::try_become_random_artifact(PlayerType *player_ptr, ItemEntity &item, int power, int chance) const
{
    if (this->has_ego_request()) {
        return false;
    }

    if ((power <= 2) && ((chance == 0) || !one_in_(chance))) {
        return false;
    }

    become_random_artifact(player_ptr, &item, false);
    return true;
}

/*!
 * @brief 指定のエゴの要求があればそれを、無ければ装備部位に合うよいエゴを抽選して付ける
 * @param item 強化するアイテム
 * @param slot エゴを抽選する装備部位 (INVEN_*)
 */
void EnchanterBase::give_requested_or_random_good_ego(ItemEntity &item, uint8_t slot) const
{
    if (const auto &ego = this->get_specific_ego_request()) {
        item.ego_idx = *ego;
        return;
    }

    item.ego_idx = get_random_ego(slot, true);
}
