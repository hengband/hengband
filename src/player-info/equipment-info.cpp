/*!
 * @file equipment-info.cpp
 * @date 2026/12/11
 * @author Habu
 * @brief 装備の状態 (武器の有無・両手持ち・防具の重さなど) の判定
 */

#include "player-info/equipment-info.h"
#include "inventory/inventory-slot-types.h"
#include "object-hook/hook-weapon.h"
#include "object/tval-types.h"
#include "pet/pet-util.h"
#include "player-base/player-class.h"
#include "player-status/player-hand-types.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "util/bit-flags-calculator.h"

/*!
 * @brief プレイヤーが現在右手/左手に武器を持っているか判定する /
 * @param i 判定する手のID(右手:INVEN_MAIN_HAND 左手:INVEN_SUB_HAND)
 * @return 持っているならばTRUE
 */
bool has_melee_weapon(PlayerType *player_ptr, int slot)
{
    const auto o_ptr = player_ptr->inventory[slot].get();
    return o_ptr->is_valid() && o_ptr->is_melee_weapon();
}

/*!
 * @brief プレイヤーの現在開いている手の状態を返す
 * @param riding_control 乗馬中により片手を必要としている状態ならばTRUEを返す。
 * @return 開いている手のビットフラグ
 */
BIT_FLAGS16 empty_hands(PlayerType *player_ptr, bool riding_control)
{
    BIT_FLAGS16 status = EMPTY_HAND_NONE;
    if (!player_ptr->inventory[INVEN_MAIN_HAND]->is_valid()) {
        status |= EMPTY_HAND_MAIN;
    }
    if (!player_ptr->inventory[INVEN_SUB_HAND]->is_valid()) {
        status |= EMPTY_HAND_SUB;
    }

    if (riding_control && (status != EMPTY_HAND_NONE) && player_ptr->riding && none_bits(player_ptr->pet_extra_flags, PF_TWO_HANDS)) {
        if (any_bits(status, EMPTY_HAND_SUB)) {
            reset_bits(status, EMPTY_HAND_SUB);
        } else if (any_bits(status, EMPTY_HAND_MAIN)) {
            reset_bits(status, EMPTY_HAND_MAIN);
        }
    }

    return status;
}

bool can_two_hands_wielding(PlayerType *player_ptr)
{
    return !player_ptr->riding || any_bits(player_ptr->pet_extra_flags, PF_TWO_HANDS);
}

/*!
 * @brief 体・頭・外套・腕・足の防具の重さの合計を返す
 * @return 重さの合計
 */
int calc_armor_weight(PlayerType *player_ptr)
{
    int weight = 0;
    for (const auto slot : { INVEN_BODY, INVEN_HEAD, INVEN_OUTER, INVEN_ARMS, INVEN_FEET }) {
        weight += player_ptr->inventory[slot]->weight;
    }

    return weight;
}

/*!
 * @brief プレイヤーが防具重量制限のある職業時にペナルティを受ける状態にあるかどうかを返す。
 * @return ペナルティが適用されるならばTRUE。
 */
bool heavy_armor(PlayerType *player_ptr)
{
    PlayerClass pc(player_ptr);
    if (!pc.is_martial_arts_pro() && !pc.equals(PlayerClassType::NINJA)) {
        return false;
    }

    WEIGHT monk_arm_wgt = 0;
    if (player_ptr->inventory[INVEN_MAIN_HAND]->bi_key.tval() > ItemKindType::SWORD) {
        monk_arm_wgt += player_ptr->inventory[INVEN_MAIN_HAND]->weight;
    }

    if (player_ptr->inventory[INVEN_SUB_HAND]->bi_key.tval() > ItemKindType::SWORD) {
        monk_arm_wgt += player_ptr->inventory[INVEN_SUB_HAND]->weight;
    }

    monk_arm_wgt += calc_armor_weight(player_ptr);

    return monk_arm_wgt > (100 + (player_ptr->lev * 4));
}
