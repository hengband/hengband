/*!
 * @file mind-archer.cpp
 * @brief アーチャーの弾の製造
 */

#include "mind/mind-archer.h"
#include "action/action-limited.h"
#include "autopick/autopick.h"
#include "core/asking-player.h"
#include "flavor/flavor-describer.h"
#include "floor/floor-object.h"
#include "floor/geometry.h"
#include "grid/grid.h"
#include "inventory/inventory-object.h"
#include "io/command-repeater.h"
#include "object-enchant/item-apply-magic.h"
#include "object-enchant/item-magic-applier.h"
#include "object-enchant/object-boost.h"
#include "object/item-tester-hooker.h"
#include "object/item-use-flags.h"
#include "perception/object-perception.h"
#include "system/angband.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "system/player/player-level.h"
#include "system/terrain/terrain-definition.h"
#include "target/target-getter.h"
#include "util/bit-flags-calculator.h"
#include "view/display-messages.h"
#include <fmt/format.h>
#include <string>
#include <tl/optional.hpp>

enum ammo_creation_type {
    AMMO_NONE = 0,
    AMMO_SHOT = 1,
    AMMO_ARROW = 2,
    AMMO_BOLT = 3,
};

/*!
 * @brief 作る弾の種類を選ぶ
 * @return 選んだ種類。キャンセルしたら値は無い
 */
static tl::optional<ammo_creation_type> select_ammo_creation_type()
{
    auto &pl = PlayerLevel::get_instance();
    const auto player_level = pl.current();
    auto type = AMMO_NONE;
    const auto code = repeat_pull();
    if (code) {
        type = i2enum<ammo_creation_type>(*code);
        switch (type) {
        case AMMO_SHOT:
        case AMMO_ARROW:
        case AMMO_BOLT:
            return type;
        case AMMO_NONE:
        default:
            break;
        }
    }

    std::string prompt;
    if (player_level >= 20) {
        prompt = _("[S]弾, [A]矢, [B]クロスボウの矢 :", "Create [S]hots, Create [A]rrow or Create [B]olt ?");
    } else if (player_level >= 10) {
        prompt = _("[S]弾, [A]矢:", "Create [S]hots or Create [A]rrow ?");
    } else {
        prompt = _("[S]弾:", "Create [S]hots ?");
    }

    while (type == AMMO_NONE) {
        const auto ch = input_command(prompt);
        if (!ch) {
            return tl::nullopt;
        }

        if (ch == 'S' || ch == 's') {
            type = AMMO_SHOT;
            break;
        }

        if ((ch == 'A' || ch == 'a') && (player_level >= 10)) {
            type = AMMO_ARROW;
            break;
        }

        if ((ch == 'B' || ch == 'b') && (player_level >= 20)) {
            type = AMMO_BOLT;
            break;
        }
    }

    repeat_push(static_cast<COMMAND_CODE>(type));
    return type;
}

/*!
 * @brief「弾/矢の製造」処理 / do_cmd_cast calls this function if the player's class is 'archer'.
 * Hook to determine if an object is contertible in an arrow/bolt
 * @return 製造を実際に行ったらTRUE、キャンセルしたらFALSEを返す
 */
bool create_ammo(PlayerType *player_ptr)
{
    const auto player_level = PlayerLevel::get_instance().current();
    if (cmd_limit_confused(player_ptr) || cmd_limit_blind(player_ptr)) {
        return false;
    }

    const auto kind = select_ammo_creation_type();
    if (!kind) {
        return false;
    }

    switch (*kind) {
    case AMMO_SHOT: {
        const auto dir = get_rep_dir(player_ptr);
        if (!dir) {
            return false;
        }

        const auto pos = player_ptr->get_neighbor(dir);
        const auto &grid = player_ptr->current_floor_ptr->get_grid(pos);
        if (grid.get_terrain(TerrainKind::MIMIC).flags.has_not(TerrainCharacteristics::CAN_DIG)) {
            msg_print(_("そこには岩石がない。", "You need a pile of rubble."));
            return false;
        }

        if (!grid.has(TerrainCharacteristics::CAN_DIG) || !grid.has(TerrainCharacteristics::STONE)) {
            msg_print(_("硬すぎて崩せなかった。", "You failed to make ammo."));
            return true;
        }

        ItemEntity item({ ItemKindType::SHOT, m_bonus(1, player_level) + 1 });
        item.number = rand_range(15, 30);
        object_aware(player_ptr, item);
        item.mark_as_known();
        ItemMagicApplier(player_ptr, &item, player_level, AM_NO_FIXED_ART).execute();
        item.discount = 99;
        int16_t slot = store_item_to_inventory(player_ptr, &item);
        const auto item_name = describe_flavor(player_ptr, item, 0);
        msg_print(_("{}を作った。", "You make some ammo."), item_name);
        if (slot >= 0) {
            autopick_alter_item(player_ptr, slot, false);
        }

        cave_alter_feat(player_ptr, pos.y, pos.x, TerrainCharacteristics::STONE);
        return true;
    }
    case AMMO_ARROW: {
        constexpr auto q = _("どのアイテムから作りますか？ ", "Convert which item? ");
        constexpr auto s = _("材料を持っていない。", "You have no item to convert.");
        const auto &[item, i_idx] = choose_item(player_ptr, q, s, USE_INVEN | USE_FLOOR, FuncItemTester(&ItemEntity::is_convertible));
        if (!item) {
            return false;
        }
        ItemEntity ammo({ ItemKindType::ARROW, m_bonus(1, player_level) + 1 });
        ammo.number = rand_range(5, 10);
        object_aware(player_ptr, ammo);
        ammo.mark_as_known();
        ItemMagicApplier(player_ptr, &ammo, player_level, AM_NO_FIXED_ART).execute();
        ammo.discount = 99;
        const auto item_name = describe_flavor(player_ptr, ammo, 0);
        msg_print(_("{}を作った。", "You make some ammo."), item_name);
        vary_item(player_ptr, i_idx, -1);
        int16_t slot = store_item_to_inventory(player_ptr, &ammo);
        if (slot >= 0) {
            autopick_alter_item(player_ptr, slot, false);
        }

        return true;
    }
    case AMMO_BOLT: {
        constexpr auto q = _("どのアイテムから作りますか？ ", "Convert which item? ");
        constexpr auto s = _("材料を持っていない。", "You have no item to convert.");
        const auto &[item, i_idx] = choose_item(player_ptr, q, s, (USE_INVEN | USE_FLOOR), FuncItemTester(&ItemEntity::is_convertible));
        if (!item) {
            return false;
        }

        ItemEntity ammo({ ItemKindType::BOLT, m_bonus(1, player_level) + 1 });
        ammo.number = rand_range(4, 8);
        object_aware(player_ptr, ammo);
        ammo.mark_as_known();
        ItemMagicApplier(player_ptr, &ammo, player_level, AM_NO_FIXED_ART).execute();
        ammo.discount = 99;
        const auto item_name = describe_flavor(player_ptr, ammo, 0);
        msg_print(_("{}を作った。", "You make some ammo."), item_name);
        vary_item(player_ptr, i_idx, -1);
        int16_t slot = store_item_to_inventory(player_ptr, &ammo);
        if (slot >= 0) {
            autopick_alter_item(player_ptr, slot, false);
        }

        return true;
    }
    default:
        return true;
    }
}
