/*!
 * @file player-diet.cpp
 * @date 2026/12/20
 * @brief プレイヤーが食べ物を食べたときの、食事の種類ごとの処理の実装
 */

#include "player-base/player-diet.h"
#include "flavor/flavor-describer.h"
#include "flavor/object-flavor-types.h"
#include "floor/floor-object.h"
#include "inventory/inventory-object.h"
#include "mind/snatcher.h"
#include "monster-race/monster-kind-mask.h"
#include "player-base/player-race.h"
#include "player-info/race-info.h"
#include "player-info/race-types.h"
#include "player/digestion-processor.h"
#include "player/player-status-table.h"
#include "status/shape-changer.h"
#include "sv-definition/sv-food-types.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/player-type-definition.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include <algorithm>

PlayerDiet::PlayerDiet(PlayerType *player_ptr)
    : player_ptr(player_ptr)
{
}

/*!
 * @brief 食事の種類を返す
 * @details 憑依術師は、憑依先が骸骨なら骸骨として、不死の存在なら生者の食物を栄養にできない者として食事をする
 */
PlayerDietType PlayerDiet::get_type() const
{
    const PlayerRace race(this->player_ptr);
    const Snatcher snatcher(this->player_ptr);
    if (race.equals(PlayerRaceType::SKELETON) || snatcher.is_skeleton()) {
        return PlayerDietType::SKELETON;
    }

    const auto food_type = race.food();
    if (food_type == PlayerRaceFoodType::BLOOD) {
        return PlayerDietType::BLOOD;
    }

    if (food_type == PlayerRaceFoodType::WATER) {
        return PlayerDietType::ANIMAL;
    }

    if ((food_type != PlayerRaceFoodType::RATION) || snatcher.is_undead()) {
        return PlayerDietType::MORTAL_POOR;
    }

    return PlayerDietType::NORMAL;
}

/*!
 * @brief 食べ物を食べて、食事の種類に応じた栄養を得る
 * @param item 食べる食べ物
 * @param i_idx 食べ物のアイテム番号
 */
void PlayerDiet::digest(const ItemEntity &item, INVENTORY_IDX i_idx) const
{
    if (this->burn_corpse(item, i_idx)) {
        return;
    }

    switch (this->get_type()) {
    case PlayerDietType::SKELETON:
        this->digest_as_skeleton(item);
        break;
    case PlayerDietType::BLOOD:
        this->digest_as_vampire(item);
        break;
    case PlayerDietType::ANIMAL:
        this->digest_as_animal_poor(item);
        break;
    case PlayerDietType::MORTAL_POOR:
        this->digest_as_mortal_poor(item);
        break;
    case PlayerDietType::NORMAL:
        this->digest_normally(item);
        break;
    }

    vary_item(this->player_ptr, i_idx, -1);
}

/*!
 * @brief バルログは、人型の死体を燃やして精力を吸収する
 * @return 死体を燃やしたら true
 */
bool PlayerDiet::burn_corpse(const ItemEntity &item, INVENTORY_IDX i_idx) const
{
    if ((PlayerRace(this->player_ptr).food() != PlayerRaceFoodType::CORPSE) || !item.is_corpse() || !item.get_monrace().is_human()) {
        return false;
    }

    const auto item_name = describe_flavor(this->player_ptr, item, (OD_OMIT_PREFIX | OD_NAME_ONLY));
    msg_print(_("{}は燃え上り灰になった。精力を吸収した気がする。", "{} is burnt to ashes.  You absorb its vitality!"), str_upcase_first(item_name));
    (void)set_food(this->player_ptr, PY_FOOD_MAX - 1);
    vary_item(this->player_ptr, i_idx, -1);
    return true;
}

/*!
 * @brief 骸骨が食べ物を食べたときの処理
 * @details 食べ物は、アゴを素通りして床に落ちる
 */
void PlayerDiet::digest_as_skeleton(const ItemEntity &item) const
{
    const auto sval = item.bi_key.sval();
    if ((sval == SV_FOOD_WAYBREAD) || (sval < SV_FOOD_BISCUIT)) {
        msg_print(_("食べ物がアゴを素通りして落ち、消えた！", "The food falls through your jaws and vanishes!"));
        return;
    }

    ItemEntity item_skeleton(item.bi_key);
    msg_print(_("食べ物がアゴを素通りして落ちた！", "The food falls through your jaws!"));

    // Drop the object from heaven
    (void)drop_near(this->player_ptr, item_skeleton, this->player_ptr->get_position());
}

/*!
 * @brief 吸血鬼は、新鮮な血だけで満たされる
 */
void PlayerDiet::digest_as_vampire(const ItemEntity &item) const
{
    (void)set_food(this->player_ptr, this->player_ptr->food + item.pval / 10);
    msg_print(_("あなたのような者にとって食糧など僅かな栄養にしかならない。", "Mere victuals hold scant sustenance for a being such as yourself."));
    if (this->player_ptr->food < PY_FOOD_ALERT) {
        msg_print(_("あなたの飢えは新鮮な血によってのみ満たされる！", "Your hunger can only be satisfied with fresh blood!"));
    }
}

/*!
 * @brief 動物の食物が、ほとんど栄養にならない相手が食べたときの処理
 */
void PlayerDiet::digest_as_animal_poor(const ItemEntity &item) const
{
    msg_print(_("動物の食物はあなたにとってほとんど栄養にならない。", "The food of animals is poor sustenance for you."));
    set_food(this->player_ptr, this->player_ptr->food + item.pval / 20);
}

/*!
 * @brief 生者の食物が、ほとんど栄養にならない相手が食べたときの処理
 */
void PlayerDiet::digest_as_mortal_poor(const ItemEntity &item) const
{
    msg_print(_("生者の食物はあなたにとってほとんど栄養にならない。", "The food of mortals is poor sustenance for you."));
    set_food(this->player_ptr, this->player_ptr->food + item.pval / 20);
}

/*!
 * @brief 食べ物を通常どおり消化して、満腹度を上げる
 * @details 携帯食料 (Waybread) は、必ず満腹になる
 */
void PlayerDiet::digest_normally(const ItemEntity &item) const
{
    if (item.bi_key == BaseitemKey(ItemKindType::FOOD, SV_FOOD_WAYBREAD)) {
        // Waybread is always fully satisfying.
        set_food(this->player_ptr, std::max<short>(this->player_ptr->food, PY_FOOD_MAX - 1));
        return;
    }

    // Food can feed the player
    (void)set_food(this->player_ptr, this->player_ptr->food + item.pval);
}
