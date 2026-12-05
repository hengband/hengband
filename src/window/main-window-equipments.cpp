#include "window/main-window-equipments.h"
#include "flavor/flavor-describer.h"
#include "game-option/special-options.h"
#include "game-option/text-display-options.h"
#include "inventory/inventory-describer.h"
#include "inventory/inventory-slot-types.h"
#include "inventory/inventory-util.h"
#include "io/input-key-requester.h"
#include "locale/multibyte-char.h"
#include "mind/mind-snatcher.h"
#include "object/item-tester-hooker.h"
#include "object/item-use-flags.h"
#include "object/object-info.h"
#include "player/player-status-flags.h"
#include "system/baseitem/baseitem-service.h"
#include "system/item/item-entity.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "term/term-color-types.h"
#include "util/bit-flags-calculator.h"
#include "util/string-processor.h"
#include "view/display-symbol.h"
#include "view/display-util.h"
#include <array>
#include <fmt/format.h>
#include <vector>

/*!
 * @brief メインウィンドウの右上に装備アイテムの表示させる
 * Display the equipment.
 * @param target_item アイテムの選択処理を行うか否か。
 * @return 選択したアイテムのタグ
 */
COMMAND_CODE show_equipment(PlayerType *player_ptr, int target_item, BIT_FLAGS mode, const ItemTester &item_tester)
{
    int j, k, l;
    COMMAND_CODE out_index[23]{};
    TERM_COLOR out_color[23]{};
    std::array<std::string, 23> out_desc{};
    COMMAND_CODE target_item_label = 0;
    auto col = command_gap;
    const auto &[wid, hgt] = term_get_size();
    auto len = wid - col - 1;
    k = 0;
    for (const auto i_idx : INVEN_WIELDING_SLOTS) {
        const auto &item = *player_ptr->inventory[i_idx];
        auto only_slot = !(player_ptr->select_ring_slot ? is_ring_slot(i_idx) : (item_tester.okay(&item) || any_bits(mode, USE_FULL)));
        auto is_any_hand = (i_idx == INVEN_MAIN_HAND) && can_attack_with_sub_hand(player_ptr);
        is_any_hand |= (i_idx == INVEN_SUB_HAND) && can_attack_with_main_hand(player_ptr);
        auto is_two_handed = is_any_hand && has_two_handed_weapons(player_ptr);
        only_slot &= !is_two_handed || any_bits(mode, IGNORE_BOTHHAND_SLOT);
        if (only_slot) {
            continue;
        }

        const auto item_name = describe_flavor(player_ptr, item, 0);
        if (is_two_handed) {
            out_desc[k] = _("(武器を両手持ち)", "(wielding with two-hands)");
            out_color[k] = TERM_WHITE;
        } else if (!item.is_valid() && is_snatcher(player_ptr) && !can_snatcher_wield(player_ptr, i_idx)) {
            // 憑依術師の身体が装備できない部位
            out_desc[k] = _("(装備不可)", "(Disable)");
            out_color[k] = TERM_L_DARK;
        } else {
            out_desc[k] = item_name;
            out_color[k] = tval_to_attr[enum2i(item.bi_key.tval()) % 128];
        }

        out_index[k] = i_idx;
        if (item.timeout) {
            out_color[k] = TERM_L_DARK;
        }
        l = str_display_width(out_desc[k]) + (2 + _(1, 3));

        if (show_labels) {
            l += (_(7, 14) + 2);
        }

        if (show_weights) {
            l += 9;
        }

        if (show_item_graph) {
            l += 2;
        }

        if (l > len) {
            len = l;
        }

        k++;
    }

    col = (len > wid - _(6, 4)) ? 0 : (wid - len - 1);
    const auto equip_label = prepare_label_string(player_ptr, USE_EQUIP, item_tester);
    const auto &empty_symbol = BaseitemService::get_dummy_symbol();
    for (j = 0; j < k; j++) {
        const auto i = out_index[j];
        const auto &item = *player_ptr->inventory[i];
        prt("", j + 1, col ? col - 2 : col);
        std::string head;
        if (use_menu && target_item) {
            if (j == (target_item - 1)) {
                head = _("》", "> ");
                target_item_label = i;
            } else {
                head = "  ";
            }
        } else if (i >= INVEN_MAIN_HAND) {
            head = fmt::format("{:c})", equip_label[i - INVEN_MAIN_HAND]);
        } else {
            head = fmt::format("{:c})", index_to_label(i));
        }

        put_str(head, j + 1, col);
        int cur_col = col + 3;
        if (show_item_graph) {
            const auto ds = item.is_valid() ? item.get_symbol() : empty_symbol;
            term_queue_bigchar(cur_col, j + 1, { ds, {} });
            if (use_bigtile) {
                cur_col++;
            }

            cur_col += 2;
        }

        if (show_labels) {
            const auto label = fmt::format(_("{:<7}: ", "{:<14}: "), mention_use(player_ptr, i));
            put_str(label, j + 1, cur_col);
            c_put_str(out_color[j], out_desc[j], j + 1, _(cur_col + 9, cur_col + 16));
        } else {
            c_put_str(out_color[j], out_desc[j], j + 1, cur_col);
        }

        if (!show_weights) {
            continue;
        }

        prt(format_item_weight(item.weight * item.number), j + 1, wid - 9);
    }

    if (j && (j < 23)) {
        prt("", j + 1, col ? col - 2 : col);
    }

    command_gap = col;
    return target_item_label;
}
