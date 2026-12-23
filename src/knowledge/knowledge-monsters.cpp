/*!
 * @file knowledge-monsters.cpp
 * @brief 既知のモンスターに関する情報を表示する
 * @todo サブルーチン分割を行うと行数が膨れ上がりそう、再分割も検討すべし
 */

#include "knowledge/knowledge-monsters.h"
#include "bot/bot-json-output.h"
#include "core/asking-player.h"
#include "core/window-redrawer.h"
#include "game-option/cheat-options.h"
#include "game-option/special-options.h"
#include "io-dump/dump-util.h"
#include "io/input-context.h"
#include "io/temp-file.h"
#include "knowledge/monster-group-table.h"
#include "locale/multibyte-char.h"
#include "monster/monster-describer.h"
#include "monster/monster-description-types.h"
#include "pet/pet-util.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-configs.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-records.h"
#include "system/monrace/monrace-service.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "tracking/lore-tracker.h"
#include "util/int-char-converter.h"
#include "util/string-processor.h"
#include "view/display-lore.h"
#include "world/world.h"
#include <fmt/format.h>
#include <fmt/ostream.h>
#include <ostream>
#ifdef JP
#else
#include "locale/english.h"
#endif

/*!
 * @brief 特定の与えられた条件に応じてモンスターのIDリストを作成する / Build a list of monster indexes in the given group.
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param grp_cur グループ種別。リスト表記中の左一覧（各シンボル及び/ユニーク(-1)/騎乗可能モンスター(-2)/賞金首(-3)/アンバーの王族(-4)）を参照できる
 * @param mode 思い出の扱いに関するモード
 * @return 作成したモンスターのIDリスト
 */
static std::vector<MonraceId> collect_monsters(short grp_cur, monster_lore_mode mode)
{
    const auto &group_char = MONRACE_CHARACTERS_GROUP[grp_cur];
    const auto grp_unique = (MONRACE_CHARACTERS_GROUP[grp_cur] == "Uniques");
    const auto grp_riding = (MONRACE_CHARACTERS_GROUP[grp_cur] == "Riding");
    const auto grp_wanted = (MONRACE_CHARACTERS_GROUP[grp_cur] == "Wanted");
    const auto grp_amberite = (MONRACE_CHARACTERS_GROUP[grp_cur] == "Amberites");

    const auto &monraces = MonraceList::get_instance();
    const auto &monrace_records = MonraceRecords::get_instance();
    std::vector<MonraceId> monrace_ids;
    for (const auto &[monrace_id, monrace] : monraces) {
        if (((mode != MONSTER_LORE_DEBUG) && (mode != MONSTER_LORE_RESEARCH)) && !cheat_know && !monrace_records.has_been_seen(monrace_id)) {
            continue;
        }

        if (grp_unique) {
            if (monrace->kind_flags.has_not(MonsterKindType::UNIQUE)) {
                continue;
            }
        } else if (grp_riding) {
            if (monrace->misc_flags.has_not(MonsterMiscType::RIDING)) {
                continue;
            }
        } else if (grp_wanted) {
            const auto &world = AngbandWorld::get_instance();
            auto wanted = world.knows_daily_bounty && (world.today_mon == monrace_id);
            wanted |= monrace->is_bounty(false);
            if (!wanted) {
                continue;
            }
        } else if (grp_amberite) {
            if (monrace->kind_flags.has_not(MonsterKindType::AMBERITE)) {
                continue;
            }
        } else {
            if (angband_strchr(group_char.data(), monrace->symbol_definition.character) == nullptr) {
                continue;
            }
        }

        monrace_ids.push_back(monrace_id);
        if (mode == MONSTER_LORE_NORMAL) {
            break;
        }
        if (mode == MONSTER_LORE_DEBUG) {
            break;
        }
    }

    std::stable_sort(monrace_ids.begin(), monrace_ids.end(), [&monraces](auto x, auto y) { return monraces.order_level_unique(x, y); });
    return monrace_ids;
}

/*!
 * @brief 現在のペットを表示するコマンドのメインルーチン /
 * Display current pets
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void do_cmd_knowledge_pets(PlayerType *player_ptr)
{
    TempFile fff;

    int t_friends = 0;
    for (int i = player_ptr->current_floor_ptr->m_max - 1; i >= 1; i--) {
        const auto &monster = player_ptr->current_floor_ptr->m_list[i];
        if (!monster.is_valid() || !monster.is_pet()) {
            continue;
        }

        t_friends++;
        const auto pet_name = monster_desc(player_ptr, monster, MD_ASSUME_VISIBLE | MD_INDEF_VISIBLE);
        fmt::println(fff, "{} ({})", pet_name, monster.build_looking_description(false));
    }

    int show_upkeep = calculate_upkeep(player_ptr);

    fmt::println(fff, "----------------------------------------------");
#ifdef JP
    fmt::println(fff, "    合計: {} 体のペット", t_friends);
#else
    fmt::println(fff, "   Total: {} pet{}.", t_friends, (t_friends == 1 ? "" : "s"));
#endif
    fmt::println(fff, _(" 維持コスト: {}% MP", "   Upkeep: {}% mana."), show_upkeep);

    show_temp_file(player_ptr->name, fff, _("現在のペット", "Current Pets"));
}

/*!
 * @brief 現在までに倒したモンスターを表示するコマンドのメインルーチン /
 * @param player_ptr プレイヤーへの参照ポインタ
 * Total kill count
 * @note the player ghosts are ignored.
 */
void do_cmd_knowledge_kill_count(PlayerType *player_ptr)
{
    TempFile fff;

    const auto &monraces = MonraceList::get_instance();
    const auto total = monraces.calc_defeat_count();
    if (total < 1) {
        fmt::println(fff, _("あなたはまだ敵を倒していない。\n", "You have defeated no enemies yet.\n"));
    } else {
#ifdef JP
        fmt::println(fff, "あなたは{}体の敵を倒している。\n", total);
#else
        fmt::println(fff, "You have defeated {} {}.\n", total, (total == 1) ? "enemy" : "enemies");
#endif
    }

    std::vector<MonraceId> monrace_ids = monraces.get_valid_monrace_ids();
    std::stable_sort(monrace_ids.begin(), monrace_ids.end(), [&monraces](auto x, auto y) { return monraces.order(x, y); });
    const auto &records = MonraceRecords::get_instance();
    for (const auto monrace_id : monrace_ids) {
        const auto &monrace = monraces.get_monrace(monrace_id);
        const auto &record = records.get_record(monrace_id);
        if (monrace.kind_flags.has(MonsterKindType::UNIQUE)) {
            if (MonraceService::is_dead_unique(monrace_id)) {
                std::string details;
                if (record.has_defeat()) {
                    const auto defeat_level = record.get_defeat_level();
                    const auto defeat_time = record.get_defeat_time();
                    details = fmt::format(_(" - レベル{:2} - {}:{:02}:{:02}", " - level {:2} - {}:{:02}:{:02}"), defeat_level, defeat_time / (60 * 60), (defeat_time / 60) % 60, defeat_time % 60);
                }

                fmt::println(fff, "     {}{}", monrace.name, details);
            }

            continue;
        }

        const auto this_monster = record.get_witnessed_kills_this_game();
        if (this_monster <= 0) {
            continue;
        }

#ifdef JP
        const auto number_of_kills = monrace.symbol_char_is_any_of("pt") ? "人" : "体";
        fmt::println(fff, "     {:3} {}の {}", this_monster, number_of_kills, monrace.name);
#else
        if (this_monster < 2) {
            if (monrace.name->find("coins") != std::string::npos) {
                fmt::println(fff, "     1 pile of {}", monrace.name);
            } else {
                fmt::println(fff, "     1 {}", monrace.name);
            }
        } else {
            const auto name = pluralize(monrace.name);
            fmt::println(fff, "     {} {}", this_monster, name);
        }
#endif
    }

    fmt::println(fff, "----------------------------------------------");
#ifdef JP
    fmt::println(fff, "    合計: {} 体を倒した。", total);
#else
    fmt::println(fff, "   Total: {} creature{} killed.", total, (total == 1 ? "" : "s"));
#endif

    show_temp_file(player_ptr->name, fff, _("倒した敵の数", "Kill Count"));
}

/*
 * Display the monsters in a group.
 */
static void display_monster_list(int col, int row, int per_page, const std::vector<MonraceId> &mon_idx, int mon_cur, int mon_top, bool visual_only)
{
    const auto is_wizard = AngbandWorld::get_instance().wizard;
    const auto &monraces = MonraceList::get_instance();
    const auto &records = MonraceRecords::get_instance();
    auto &monrace_configs = MonraceConfigs::get_instance();
    int i;
    for (i = 0; i < per_page && mon_top + i < static_cast<int>(mon_idx.size()); i++) {
        const auto monrace_id = mon_idx[mon_top + i];
        const auto &monrace = monraces.get_monrace(monrace_id);
        const auto color = ((i + mon_top == mon_cur) ? TERM_L_BLUE : TERM_WHITE);
        c_prt(color, (monrace.name.data()), row + i, col);
        const auto symbol_config = monrace_configs.get_symbol(monrace.idx);
        if (per_page == 1) {
            c_prt(color, fmt::format("{:02x}/{:02x}", symbol_config.color, static_cast<uint8_t>(symbol_config.character)), row + i, (is_wizard || visual_only) ? 56 : 61);
        }

        if (is_wizard || visual_only) {
            c_prt(color, fmt::format("{}", enum2i(monrace_id)), row + i, 62);
        }

        term_erase(69, row + i);
        term_queue_bigchar(use_bigtile ? 69 : 70, row + i, { symbol_config, {} });
        if (!visual_only) {
            if (monrace.kind_flags.has_not(MonsterKindType::UNIQUE)) {
                // プレイヤー行は記録を持たない。記録APIは ID 0 を拒否する。
                auto witnessed_kills = 0;
                if (MonraceList::is_valid(monrace_id)) {
                    witnessed_kills = records.get_record(monrace_id).get_witnessed_kills_this_game();
                }

                put_str(fmt::format("{:5}", witnessed_kills), row + i, 73);
            } else {
                const auto is_dead = MonraceService::is_dead_unique(monrace_id);
                c_put_str((is_dead ? TERM_L_DARK : TERM_WHITE), (is_dead ? _("死亡", " dead") : _("生存", "alive")), row + i, 74);
            }
        }
    }

    for (; i < per_page; i++) {
        term_erase(col, row + i);
    }
}

/*!
 * Display known monsters.
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param need_redraw 画面の再描画が必要な時TRUE
 * @param visual_only ？？？
 * @param direct_r_idx モンスターID
 * @todo 引数の詳細について加筆求む
 */
void do_cmd_knowledge_monsters(PlayerType *player_ptr, bool *need_redraw, bool visual_only, tl::optional<MonraceId> direct_r_idx)
{
    TermCenteredOffsetSetter tcos(MAIN_TERM_MIN_COLS, tl::nullopt);

    const auto &[wid, hgt] = term_get_size();
    std::vector<MonraceId> monrace_ids;
    std::vector<IDX> grp_idx;

    const auto max_element = std::max_element(MONSTER_KINDS_GROUP.begin(), MONSTER_KINDS_GROUP.end(),
        [](const auto &x, const auto &y) { return str_display_width(x) < str_display_width(y); });
    const int max = str_display_width(*max_element);
    bool visual_list = false;
    TERM_COLOR color_top = 0;
    byte character_left = 0;
    monster_lore_mode mode;
    const int browser_rows = hgt - 8;
    if (!direct_r_idx) {
        mode = visual_only ? MONSTER_LORE_DEBUG : MONSTER_LORE_NORMAL;
        const auto size = static_cast<short>(MONSTER_KINDS_GROUP.size());
        for (short i = 0; i < size; i++) {
            if ((MONRACE_CHARACTERS_GROUP[i] == "Uniques") || !collect_monsters(i, mode).empty()) {
                grp_idx.push_back(i);
            }
        }
    } else {
        monrace_ids.push_back(*direct_r_idx);
        const auto &monraces = MonraceList::get_instance();
        const auto &monrace = monraces.get_monrace(*direct_r_idx);
        auto symbol = MonraceConfigs::get_instance().get_symbol(monrace.idx);
        auto color = symbol.color;
        auto character = symbol.character;
        (void)visual_mode_command('v', &visual_list, browser_rows - 1, wid - (max + 3),
            &color_top, &character_left, &color, &character, need_redraw);
        MonraceConfigs::get_instance().get_config(monrace.idx).set_symbol({ color, character });
    }

    mode = visual_only ? MONSTER_LORE_RESEARCH : MONSTER_LORE_NONE;
    IDX old_grp_cur = -1;
    IDX grp_cur = 0;
    IDX grp_top = 0;
    IDX mon_cur = 0;
    IDX mon_top = 0;
    int column = 0;
    bool flag = false;
    bool redraw = true;
    auto &tracker = LoreTracker::get_instance();
    const auto is_wizard = AngbandWorld::get_instance().wizard;
    const auto &symbols_cb = DisplaySymbolsClipboard::get_instance();
    auto &monrace_configs = MonraceConfigs::get_instance();
    const auto &monraces = MonraceList::get_instance();
    while (!flag) {
        if (redraw) {
            clear_from(0);
            prt(fmt::format(_("{} - モンスター", "{} - monsters"), !visual_only ? _("知識", "Knowledge") : _("表示", "Visuals")), 2, 0);
            if (!direct_r_idx) {
                prt(_("グループ", "Group"), 4, 0);
            }
            prt(_("名前", "Name"), 4, max + 3);
            if (is_wizard || visual_only) {
                prt("Idx", 4, 62);
            }
            prt(_("文字", "Sym"), 4, 67);
            if (!visual_only) {
                prt(_("殺害数", "Kills"), 4, 72);
            }

            for (IDX i = 0; i < 78; i++) {
                term_putch(i, 5, { TERM_WHITE, '=' });
            }

            if (!direct_r_idx) {
                for (IDX i = 0; i < browser_rows; i++) {
                    term_putch(max + 1, 6 + i, { TERM_WHITE, '|' });
                }
            }

            redraw = false;
        }

        if (!direct_r_idx) {
            if (grp_cur < grp_top) {
                grp_top = grp_cur;
            }
            if (grp_cur >= grp_top + browser_rows) {
                grp_top = grp_cur - browser_rows + 1;
            }

            display_group_list(max, browser_rows, grp_idx, MONSTER_KINDS_GROUP, grp_cur, grp_top);
            if (old_grp_cur != grp_cur) {
                old_grp_cur = grp_cur;
                monrace_ids = collect_monsters(grp_idx[grp_cur], mode);
            }

            while (mon_cur < mon_top) {
                mon_top = std::max<short>(0, mon_top - browser_rows / 2);
            }

            while (mon_cur >= mon_top + browser_rows) {
                const int remain = std::ssize(monrace_ids) - browser_rows;
                mon_top = static_cast<short>(std::min(remain, mon_top + browser_rows / 2));
            }
        }

        if (!visual_list) {
            display_monster_list(max + 3, 6, browser_rows, monrace_ids, mon_cur, mon_top, visual_only);
        } else {
            mon_top = mon_cur;
            display_monster_list(max + 3, 6, 1, monrace_ids, mon_cur, mon_top, visual_only);
            display_visual_list(max + 3, 7, browser_rows - 1, wid - (max + 3), color_top, character_left);
        }

        prt(fmt::format(_("{} 種", "{} Races"), monrace_ids.size()), 3, 26);
        const auto key_guide = fmt::format(_("<方向>{}{}{}, ESC", "<dir>{}{}{}, ESC"), (!visual_list && !visual_only) ? _(", 'r'で思い出を見る", ", 'r' to recall") : "", visual_list ? _(", ENTERで決定", ", ENTER to accept") : _(", 'v'でシンボル変更", ", 'v' for visuals"), (symbols_cb.symbol != DisplaySymbol()) ? _(", 'c', 'p'でペースト", ", 'c', 'p' to paste") : _(", 'c'でコピー", ", 'c' to copy"));
        prt(key_guide, hgt - 1, 0);

        tl::optional<MonraceId> edited_monrace_id;
        DisplaySymbol edited_symbol{};
        if (!monrace_ids.empty()) {
            const auto &monrace = monraces.get_monrace(monrace_ids[mon_cur]);
            edited_monrace_id = monrace.idx;
            edited_symbol = monrace_configs.get_symbol(monrace.idx);
            if (!visual_only) {
                tracker.set_trackee(monrace_ids[mon_cur]);
                window_stuff(player_ptr);
            }

            if (visual_list) {
                place_visual_list_cursor(max + 3, 7, edited_symbol.color, edited_symbol.character, color_top, character_left);
            } else if (!column) {
                term_gotoxy(0, 6 + (grp_cur - grp_top));
            } else {
                term_gotoxy(max + 3, 6 + (mon_cur - mon_top));
            }
        }

        auto color = edited_symbol.color;
        auto character = edited_symbol.character;
        char ch = input_key_with_context(InputKind::BROWSER, key_guide);
        if (visual_mode_command(ch, &visual_list, browser_rows - 1, wid - (max + 3), &color_top, &character_left, &color, &character, need_redraw)) {
            if (edited_monrace_id) {
                monrace_configs.get_config(*edited_monrace_id).set_symbol({ color, character });
            }

            if (direct_r_idx) {
                switch (ch) {
                case '\n':
                case '\r':
                case ESCAPE:
                    flag = true;
                    break;
                }
            }

            continue;
        }

        switch (ch) {
        case ESCAPE: {
            flag = true;
            break;
        }

        case 'R':
        case 'r': {
            if (!visual_list && !visual_only && !monrace_ids.empty() && MonraceList::is_valid(monrace_ids[mon_cur])) {
                BotDrawnScreenScope bot_screen;
                screen_roff(player_ptr, monrace_ids[mon_cur], MONSTER_LORE_NORMAL);
                (void)input_key_with_context(InputKind::ANY_KEY, "");
                redraw = true;
            }

            break;
        }

        default: {
            browser_cursor(ch, &column, &grp_cur, std::ssize(grp_idx), &mon_cur, monrace_ids.size());

            break;
        }
        }
    }
}

/*
 * List wanted monsters
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void do_cmd_knowledge_bounty(std::string_view player_name)
{
    TempFile fff;

    const auto &world = AngbandWorld::get_instance();
    fmt::println(fff, _("今日のターゲット : {}", "Today's target : {}"), world.knows_daily_bounty ? world.get_today_bounty().name.data() : _("不明", "unknown"));
    fmt::print(fff, "\n");
    fmt::println(fff, _("賞金首リスト", "List of wanted monsters"));
    fmt::println(fff, "----------------------------------------------");
    const auto &monraces = MonraceList::get_instance();
    auto listed = false;
    for (const auto &[monrace_id, is_achieved] : world.bounties) {
        if (!is_achieved) {
            fmt::println(fff, "{}", monraces.get_monrace(monrace_id).name);
            listed = true;
        }
    }

    if (!listed) {
        fmt::println(fff, "\n{}", _("賞金首はもう残っていません。", "There are no more wanted monsters."));
    }

    show_temp_file(player_name, fff, _("賞金首の一覧", "Wanted monsters"));
}
