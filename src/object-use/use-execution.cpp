/*!
 * @file use-execution.cpp
 * @date 2026/12/11
 * @author Habu
 * @brief 杖を振る処理
 */

#include "object-use/use-execution.h"
#include "action/action-limited.h"
#include "avatar/avatar.h"
#include "cmd-item/cmd-usestaff.h"
#include "core/window-redrawer.h"
#include "floor/floor-object.h"
#include "game-option/disturbance-options.h"
#include "inventory/inventory-object.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "object-use/item-use-checker.h"
#include "object-use/magic-device-chance.h"
#include "object/object-info.h"
#include "perception/object-perception.h"
#include "player-base/player-dancer.h"
#include "player-status/player-energy.h"
#include "status/experience.h"
#include "system/deferred-update-requests.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "util/bit-flags-calculator.h"
#include "view/display-messages.h"
#include "view/object-describer.h"

/*!
 * @brief コンストラクタ
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param i_idx 使うオブジェクトの所持品ID
 */
ObjectUseEntity::ObjectUseEntity(PlayerType *player_ptr, INVENTORY_IDX i_idx)
    : player_ptr(player_ptr)
    , i_idx(i_idx)
{
}

/*!
 * @brief 杖を使う
 */
void ObjectUseEntity::execute()
{
    auto use_charge = true;
    auto item = ref_item(this->player_ptr, this->i_idx);
    if ((this->i_idx < 0) && (item->number > 1)) {
        msg_print(_("まずは杖を拾わなければ。", "You must first pick up the staffs."));
        return;
    }

    PlayerEnergy(this->player_ptr).set_player_turn_energy(100);
    // 手番を使うことが決まったので拍を 0 にする (杖を使えなくても手番は使う)
    PlayerDancer(this->player_ptr).reset_beat();
    if (!this->check_can_use()) {
        return;
    }

    const auto item_level = calc_wand_staff_level(item->get_baseitem_level());
    if (!try_use_wand_or_staff(this->player_ptr, item_level)) {
        if (flush_failure) {
            flush();
        }

        msg_print(_("杖をうまく使えなかった。", "You failed to use the staff properly."));
        sound(SoundKind::FAIL);
        return;
    }

    if (item->pval <= 0) {
        if (flush_failure) {
            flush();
        }

        msg_print(_("この杖にはもう魔力が残っていない。", "The staff has no charges left."));
        item->set_identification_flag(IdentificationFlag::EMPTY);
        auto &dur = DeferredUpdateRequests::get_instance();
        dur.request_inventory_arrangement();
        dur.request_item_lists_redrawing();
        return;
    }

    sound(SoundKind::ZAP);
    auto ident = staff_effect(this->player_ptr, *item->bi_key.sval(), &use_charge, false, false, item->is_aware());
    if (!item->is_aware()) {
        chg_virtue(this->player_ptr, Virtue::PATIENCE, -1);
        chg_virtue(this->player_ptr, Virtue::CHANCE, 1);
        chg_virtue(this->player_ptr, Virtue::KNOWLEDGE, -1);
    }

    auto &dur = DeferredUpdateRequests::get_instance();
    item->mark_as_tried();
    if (ident && !item->is_aware()) {
        object_aware(this->player_ptr, *item);
        gain_exp(this->player_ptr, (item_level + (this->player_ptr->lev >> 1)) / this->player_ptr->lev);
    }

    dur.request_inventory_arrangement();
    dur.request_item_lists_redrawing();
    if (!use_charge) {
        return;
    }

    item->pval--;
    if ((this->i_idx >= 0) && (item->number > 1)) {
        auto used_item = item->clone();
        used_item.number = 1;
        item->pval++;
        item->number--;
        this->i_idx = store_item_to_inventory(this->player_ptr, &used_item);
        msg_print(_("杖をまとめなおした。", "You unstack your staff."));
        inven_item_charges(*this->player_ptr->inventory[this->i_idx]);
        return;
    }

    describe_item_charges(this->player_ptr, this->i_idx >= 0, item);
}

bool ObjectUseEntity::check_can_use()
{
    if (cmd_limit_time_walk(this->player_ptr)) {
        return false;
    }

    return ItemUseChecker(this->player_ptr).check_stun(_("朦朧としていて杖を振れなかった！", "You are too stunned to use it!"));
}
