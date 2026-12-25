/*!
 * @file cmd-visuals.cpp
 * @brief モンスター、アイテム、地形の表示シンボルを変更する
 */

#include "cmd-visual/cmd-visuals.h"
#include "cmd-visual/cmd-draw.h"
#include "core/asking-player.h"
#include "core/visuals-reseter.h"
#include "flavor/flavor-describer.h"
#include "flavor/object-flavor-types.h"
#include "game-option/special-options.h"
#include "io/files-util.h"
#include "io/input-context.h"
#include "io/read-pref-file.h"
#include "knowledge/knowledge-features.h"
#include "knowledge/knowledge-items.h"
#include "knowledge/knowledge-monsters.h"
#include "knowledge/lighting-level-table.h"
#include "locale/multibyte-char.h"
#include "main/sound-of-music.h"
#include "system/baseitem/baseitem-config.h"
#include "system/baseitem/baseitem-configs.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/baseitem/baseitem-list.h"
#include "system/baseitem/baseitem-record.h"
#include "system/baseitem/baseitem-records.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-configs.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/player-type-definition.h"
#include "system/terrain/terrain-configs.h"
#include "system/terrain/terrain-list.h"
#include "system/terrain/terrain-service.h"
#include "term/screen-processor.h"
#include "term/term-color-types.h"
#include "util/angband-files.h"
#include "util/int-char-converter.h"
#include "view/display-messages.h"
#include <fmt/format.h>
#include <tl/optional.hpp>

/*!
 * @brief キャラクタのビジュアルIDを変更する際の対象指定
 * @param i 指定対象となるキャラクタコード
 * @param initial_visual_id 指定されたビジュアルID
 * @param max ビジュアルIDの最大数
 * @return 新しいビジュアルID
 */
template <typename T>
static tl::optional<T> input_new_visual_id(int i, T initial_visual_id, int max)
{
    if (iscntrl(i)) {
        const auto new_visual_id = input_integer("Input new number", 0, max - 1, initial_visual_id);
        if (!new_visual_id) {
            return tl::nullopt;
        }

        return static_cast<T>(*new_visual_id);
    }

    if (isupper(i)) {
        return static_cast<T>((initial_visual_id + max - 1) % max);
    }

    return static_cast<T>((initial_visual_id + 1) % max);
}

/*!
 * @brief シンボルの文字を変更する際の対象指定
 * @param i 指定対象となるキャラクタコード
 * @param initial_character 現在の文字
 * @return 新しい文字
 * @details 0x80 以上の文字は char では負になるので、0〜255 の値として指定させる
 */
static tl::optional<char> input_new_visual_character(int i, char initial_character)
{
    const auto new_character = input_new_visual_id(i, static_cast<uint8_t>(initial_character), 256);
    if (!new_character) {
        return tl::nullopt;
    }

    return static_cast<char>(*new_character);
}

//! メニューのプロンプト。選んだ項目の説明を続けて表示する
constexpr auto VISUALS_COMMAND_PROMPT = _("コマンド: ", "Command: ");

/*!
 * @brief キャラクタの変更メニュー表示
 * @param choice_msg 選択メッセージ
 */
static void print_visuals_menu(concptr choice_msg)
{
    prt(_("[ 画面表示の設定 ]", "Interact with Visuals"), 1, 0);
    prt(_("(0) ユーザー設定ファイルのロード", "(0) Load a user pref file"), 3, 5);
    prt(_("(1) モンスターの 色/文字 をファイルに書き出す", "(1) Dump monster attr/chars"), 4, 5);
    prt(_("(2) アイテムの   色/文字 をファイルに書き出す", "(2) Dump object attr/chars"), 5, 5);
    prt(_("(3) 地形の       色/文字 をファイルに書き出す", "(3) Dump feature attr/chars"), 6, 5);
    prt(_("(4) モンスターの 色/文字 を変更する (数値操作)", "(4) Change monster attr/chars (numeric operation)"), 7, 5);
    prt(_("(5) アイテムの   色/文字 を変更する (数値操作)", "(5) Change object attr/chars (numeric operation)"), 8, 5);
    prt(_("(6) 地形の       色/文字 を変更する (数値操作)", "(6) Change feature attr/chars (numeric operation)"), 9, 5);
    prt(_("(7) モンスターの 色/文字 を変更する (シンボルエディタ)", "(7) Change monster attr/chars (visual mode)"), 10, 5);
    prt(_("(8) アイテムの   色/文字 を変更する (シンボルエディタ)", "(8) Change object attr/chars (visual mode)"), 11, 5);
    prt(_("(9) 地形の       色/文字 を変更する (シンボルエディタ)", "(9) Change feature attr/chars (visual mode)"), 12, 5);
    prt(_("(R) 画面表示方法の初期化", "(R) Reset visuals"), 13, 5);
    prt(std::string(VISUALS_COMMAND_PROMPT).append(choice_msg ? choice_msg : ""), 15, 0);
}

/*
 * Interact with "visuals"
 */
void do_cmd_visuals(PlayerType *player_ptr)
{
    bool need_redraw = false;
    concptr empty_symbol = "<< ? >>";
    if (use_bigtile) {
        empty_symbol = "<< ?? >>";
    }

    screen_save();
    const auto initial_filename = fmt::format("{}.prf", player_ptr->base_name);
    auto &monrace_configs = MonraceConfigs::get_instance();
    auto &terrain_configs = TerrainConfigs::get_instance();
    while (true) {
        term_clear();
        print_visuals_menu(nullptr);
        const auto key = input_key_with_context(InputKind::COMMAND_CHAR, VISUALS_COMMAND_PROMPT);
        if (key == ESCAPE) {
            break;
        }

        switch (key) {
        case '0': {
            prt(_("コマンド: ユーザー設定ファイルのロード", "Command: Load a user pref file"), 15, 0);
            const auto ask_result = input_string_on_row(_("ファイル: ", "File: "), 17, 70, initial_filename);
            if (!ask_result) {
                continue;
            }

            (void)process_pref_file(player_ptr, *ask_result, true);
            need_redraw = true;
            break;
        }
        case '1': {
            prt(_("コマンド: モンスターの[色/文字]をファイルに書き出します", "Command: Dump monster attr/chars"), 15, 0);
            const auto ask_result = input_string_on_row(_("ファイル: ", "File: "), 17, 70, initial_filename);
            if (!ask_result) {
                continue;
            }

            const auto path = path_build(ANGBAND_DIR_USER, *ask_result);
            const auto is_written = write_auto_dump(path, "Monster attr/chars", [&](AutoDumpWriter &writer) {
                writer.print(_("\n# モンスターの[色/文字]の設定\n\n", "\n# Monster attr/char definitions\n\n"));
                for (const auto &[monrace_id, monrace] : MonraceList::get_instance()) {
                    writer.print("# {}\n", monrace->name);
                    const auto symbol_config = monrace_configs.get_symbol(monrace->idx);
                    writer.print("R:{}:0x{:02X}/0x{:02X}\n\n", enum2i(monrace_id), symbol_config.color, static_cast<uint8_t>(symbol_config.character));
                }
            });
            if (is_written) {
                msg_print(_("モンスターの[色/文字]をファイルに書き出しました。", "Dumped monster attr/chars."));
            }

            break;
        }
        case '2': {
            prt(_("コマンド: アイテムの[色/文字]をファイルに書き出します", "Command: Dump object attr/chars"), 15, 0);
            const auto ask_result = input_string_on_row(_("ファイル: ", "File: "), 17, 70, initial_filename);
            if (!ask_result) {
                continue;
            }

            const auto path = path_build(ANGBAND_DIR_USER, *ask_result);
            const auto is_written = write_auto_dump(path, "Object attr/chars", [&](AutoDumpWriter &writer) {
                writer.print(_("\n# アイテムの[色/文字]の設定\n\n", "\n# Object attr/char definitions\n\n"));
                const auto &baseitems = BaseitemList::get_instance();
                const auto &baseitem_configs = BaseitemConfigs::get_instance();
                const auto &baseitem_records = BaseitemRecords::get_instance();
                for (short bi_id : baseitems.collect_valid_bi_ids()) {
                    const auto &baseitem_record = baseitem_records.get_record(bi_id);
                    std::string item_name;
                    if (!baseitem_record.is_apparent()) {
                        item_name = baseitems.get_baseitem(bi_id).stripped_name();
                    } else {
                        ItemEntity dummy(bi_id);
                        item_name = describe_flavor(player_ptr, dummy, OD_FORCE_FLAVOR);
                    }

                    const auto &baseitem_config = baseitem_configs.get_config(bi_id);
                    writer.print("# {}\n", item_name);
                    writer.print("K:{}:0x{:02X}/0x{:02X}\n\n", bi_id, baseitem_config.get_color(), static_cast<uint8_t>(baseitem_config.get_character()));
                }
            });
            if (is_written) {
                msg_print(_("アイテムの[色/文字]をファイルに書き出しました。", "Dumped object attr/chars."));
            }

            break;
        }
        case '3': {
            prt(_("コマンド: 地形の[色/文字]をファイルに書き出します", "Command: Dump feature attr/chars"), 15, 0);
            const auto ask_result = input_string_on_row(_("ファイル: ", "File: "), 17, 70, initial_filename);
            if (!ask_result) {
                continue;
            }

            const auto path = path_build(ANGBAND_DIR_USER, *ask_result);
            const auto is_written = write_auto_dump(path, "Feature attr/chars", [&](AutoDumpWriter &writer) {
                writer.print(_("\n# 地形の[色/文字]の設定\n\n", "\n# Feature attr/char definitions\n\n"));
                for (const auto &terrain : TerrainList::get_instance()) {
                    if (terrain.name.empty()) {
                        continue;
                    }
                    if (terrain.mimic != terrain.idx) {
                        continue;
                    }

                    writer.print("# {}\n", terrain.name);
                    const auto &configured = terrain_configs.get_symbols(terrain.idx);
                    const auto &symbol_standard = configured.at(FeatureLighting::STANDARD);
                    const auto &symbol_lite = configured.at(FeatureLighting::LITE);
                    const auto &symbol_dark = configured.at(FeatureLighting::DARK);
                    writer.print("F:{}:0x{:02X}/0x{:02X}:0x{:02X}/0x{:02X}:0x{:02X}/0x{:02X}\n\n", terrain.idx, symbol_standard.color, static_cast<uint8_t>(symbol_standard.character), symbol_lite.color, static_cast<uint8_t>(symbol_lite.character), symbol_dark.color, static_cast<uint8_t>(symbol_dark.character));
                }
            });
            if (is_written) {
                msg_print(_("地形の[色/文字]をファイルに書き出しました。", "Dumped feature attr/chars."));
            }

            break;
        }
        case '4': {
            short num = 0;
            const auto &monraces = MonraceList::get_instance();
            static auto choice_msg = _("モンスターの[色/文字]を変更します", "Change monster attr/chars");
            static auto monrace_id = monraces.begin()->second->idx;
            prt(std::string(VISUALS_COMMAND_PROMPT).append(choice_msg), 15, 0);
            while (true) {
                const auto &monrace = monraces.get_monrace(monrace_id);
                int c;
                const auto &symbol_definition = monrace.symbol_definition;
                const auto symbol_config = monrace_configs.get_symbol(monrace.idx);
                term_putstr(5, 17, -1, TERM_WHITE, fmt::format(_("モンスター = {}, 名前 = {:<40}", "Monster = {}, Name = {:<40}"), enum2i(monrace_id), str_prefix_by_width(monrace.name, 40)));
                term_putstr(10, 19, -1, TERM_WHITE, fmt::format(_("初期値  色 / 文字 = {:3} / {:3}", "Default attr/char = {:3} / {:3}"), symbol_definition.color, static_cast<uint8_t>(symbol_definition.character)));
                term_putstr(40, 19, -1, TERM_WHITE, empty_symbol);
                term_queue_bigchar(43, 19, { symbol_definition, {} });
                term_putstr(10, 20, -1, TERM_WHITE, fmt::format(_("現在値  色 / 文字 = {:3} / {:3}", "Current attr/char = {:3} / {:3}"), symbol_config.color, static_cast<uint8_t>(symbol_config.character)));
                term_putstr(40, 20, -1, TERM_WHITE, empty_symbol);
                term_queue_bigchar(43, 20, { symbol_config, {} });
                constexpr auto prompt = _("コマンド (n/N/^N/a/A/^A/c/C/^C/v/V/^V): ", "Command (n/N/^N/a/A/^A/c/C/^C/v/V/^V): ");
                term_putstr(0, 22, -1, TERM_WHITE, prompt);
                const auto ch = input_key_with_context(InputKind::COMMAND_CHAR, prompt);
                if (ch == ESCAPE) {
                    break;
                }

                if (iscntrl(ch)) {
                    c = 'a' + ch - KTRL('A');
                } else if (isupper(ch)) {
                    c = 'a' + ch - 'A';
                } else {
                    c = ch;
                }

                switch (c) {
                case 'n': {
                    const auto new_monrace_id_opt = input_new_visual_id(ch, num, static_cast<int>(monraces.size()));
                    if (!new_monrace_id_opt) {
                        break;
                    }

                    const auto new_monrace_id = *new_monrace_id_opt;
                    monrace_id = i2enum<MonraceId>(new_monrace_id);
                    num = new_monrace_id;
                    break;
                }
                case 'a': {
                    const auto visual_id = input_new_visual_id(ch, symbol_config.color, 256);
                    if (!visual_id) {
                        break;
                    }

                    monrace_configs.get_config(monrace.idx).update_color(*visual_id);
                    need_redraw = true;
                    break;
                }
                case 'c': {
                    const auto visual_id = input_new_visual_character(ch, symbol_config.character);
                    if (!visual_id) {
                        break;
                    }

                    monrace_configs.get_config(monrace.idx).update_character(*visual_id);
                    need_redraw = true;
                    break;
                }
                case 'v':
                    do_cmd_knowledge_monsters(player_ptr, &need_redraw, true, monrace_id);
                    term_clear();
                    print_visuals_menu(choice_msg);
                    break;
                }
            }

            break;
        }
        case '5': {
            static auto choice_msg = _("アイテムの[色/文字]を変更します", "Change object attr/chars");
            static short bi_id = 0;
            prt(std::string(VISUALS_COMMAND_PROMPT).append(choice_msg), 15, 0);
            const auto &baseitems = BaseitemList::get_instance();
            const auto &baseitem_records = BaseitemRecords::get_instance();
            auto &baseitem_configs = BaseitemConfigs::get_instance();
            while (true) {
                auto &baseitem = baseitems.get_baseitem(bi_id);
                int c;
                const auto &symbol_definition = baseitem.get_symbol();
                auto &baseitem_record = baseitem_records.get_record(bi_id);
                auto &baseitem_config = baseitem_configs.get_config(bi_id);
                constexpr auto fmt_title = _("アイテム = {}, 名前 = {:<40}", "Object = {}, Name = {:<40}");
                const auto &baseitem_name = baseitem_record.is_apparent() ? baseitem.flavor_name : baseitem.name;
                const auto title = fmt::format(fmt_title, bi_id, str_prefix_by_width(baseitem_name, 40));
                term_putstr(5, 17, -1, TERM_WHITE, title);
                term_putstr(10, 19, -1, TERM_WHITE, fmt::format(_("初期値  色 / 文字 = {:3} / {:3}", "Default attr/char = {:3} / {:3}"), symbol_definition.color, static_cast<uint8_t>(symbol_definition.character)));
                term_putstr(40, 19, -1, TERM_WHITE, empty_symbol);
                term_queue_bigchar(43, 19, { symbol_definition, {} });
                term_putstr(10, 20, -1, TERM_WHITE, fmt::format(_("現在値  色 / 文字 = {:3} / {:3}", "Current attr/char = {:3} / {:3}"), baseitem_config.get_color(), static_cast<uint8_t>(baseitem_config.get_character())));
                term_putstr(40, 20, -1, TERM_WHITE, empty_symbol);
                term_queue_bigchar(43, 20, { baseitem_config.get_symbol(), {} });
                constexpr auto prompt = _("コマンド (n/N/^N/a/A/^A/c/C/^C/v/V/^V): ", "Command (n/N/^N/a/A/^A/c/C/^C/v/V/^V): ");
                term_putstr(0, 22, -1, TERM_WHITE, prompt);

                const auto ch = input_key_with_context(InputKind::COMMAND_CHAR, prompt);
                if (ch == ESCAPE) {
                    break;
                }

                if (iscntrl(ch)) {
                    c = 'a' + ch - KTRL('A');
                } else if (isupper(ch)) {
                    c = 'a' + ch - 'A';
                } else {
                    c = ch;
                }

                switch (c) {
                case 'n': {
                    tl::optional<short> new_baseitem_id;
                    const auto previous_bi_id = bi_id;
                    while (true) {
                        new_baseitem_id = input_new_visual_id(ch, bi_id, static_cast<int>(baseitems.size()));
                        if (!new_baseitem_id) {
                            bi_id = previous_bi_id;
                            break;
                        }

                        bi_id = *new_baseitem_id;
                        if (baseitems.get_baseitem(bi_id).is_valid()) {
                            break;
                        }
                    }

                    break;
                }
                case 'a': {
                    const auto visual_id = input_new_visual_id(ch, baseitem_config.get_color(), 256);
                    if (!visual_id) {
                        break;
                    }

                    baseitem_config.update_color(*visual_id);
                    need_redraw = true;
                    break;
                }
                case 'c': {
                    const auto visual_id = input_new_visual_character(ch, baseitem_config.get_character());
                    if (!visual_id) {
                        break;
                    }

                    baseitem_config.update_character(*visual_id);
                    need_redraw = true;
                    break;
                }
                case 'v':
                    do_cmd_knowledge_objects(player_ptr, &need_redraw, true, bi_id);
                    term_clear();
                    print_visuals_menu(choice_msg);
                    break;
                }
            }

            break;
        }
        case '6': {
            static auto choice_msg = _("地形の[色/文字]を変更します", "Change feature attr/chars");
            static short terrain_id = 0;
            static auto lighting_level = FeatureLighting::STANDARD;
            prt(std::string(VISUALS_COMMAND_PROMPT).append(choice_msg), 15, 0);
            auto &terrains = TerrainList::get_instance();
            while (true) {
                const auto &terrain = terrains.get_terrain(terrain_id);
                int c;
                const auto &symbol_definition = terrain.symbol_definitions.at(lighting_level);
                auto &symbol_config = terrain_configs.get_symbols(terrain.idx).at(lighting_level);
                prt("", 17, 5);
                term_putstr(5, 17, -1, TERM_WHITE,
                    fmt::format(_("地形 = {}, 名前 = {}, 明度 = {}", "Terrain = {}, Name = {}, Lighting = {}"), terrain_id, terrain.name, lighting_level_str.at(lighting_level)));
                term_putstr(10, 19, -1, TERM_WHITE, fmt::format(_("初期値  色 / 文字 = {:3} / {:3}", "Default attr/char = {:3} / {:3}"), symbol_definition.color, static_cast<uint8_t>(symbol_definition.character)));
                term_putstr(40, 19, -1, TERM_WHITE, empty_symbol);
                term_queue_bigchar(43, 19, { symbol_definition, {} });
                term_putstr(10, 20, -1, TERM_WHITE, fmt::format(_("現在値  色 / 文字 = {:3} / {:3}", "Current attr/char = {:3} / {:3}"), symbol_config.color, static_cast<uint8_t>(symbol_config.character)));
                term_putstr(40, 20, -1, TERM_WHITE, empty_symbol);
                term_queue_bigchar(43, 20, { symbol_config, {} });
                constexpr auto prompt = _("コマンド (n/N/^N/a/A/^A/c/C/^C/l/L/^L/d/D/^D/v/V/^V): ", "Command (n/N/^N/a/A/^A/c/C/^C/l/L/^L/d/D/^D/v/V/^V): ");
                term_putstr(0, 22, -1, TERM_WHITE, prompt);

                const auto ch = input_key_with_context(InputKind::COMMAND_CHAR, prompt);
                if (ch == ESCAPE) {
                    break;
                }

                if (iscntrl(ch)) {
                    c = 'a' + ch - KTRL('A');
                } else if (isupper(ch)) {
                    c = 'a' + ch - 'A';
                } else {
                    c = ch;
                }

                switch (c) {
                case 'n': {
                    tl::optional<short> new_terrain_id;
                    const auto previous_terrain_id = terrain_id;
                    while (true) {
                        new_terrain_id = input_new_visual_id(ch, terrain_id, static_cast<int>(terrains.size()));
                        if (!new_terrain_id) {
                            terrain_id = previous_terrain_id;
                            break;
                        }

                        terrain_id = *new_terrain_id;
                        const auto &new_terrain = terrains.get_terrain(terrain_id);
                        if (!new_terrain.name.empty() && (new_terrain.mimic == terrain_id)) {
                            break;
                        }
                    }

                    break;
                }
                case 'a': {
                    auto &color_config = symbol_config.color;
                    const auto visual_id = input_new_visual_id(ch, color_config, 256);
                    if (!visual_id) {
                        break;
                    }

                    color_config = *visual_id;
                    need_redraw = true;
                    break;
                }
                case 'c': {
                    auto &character_config = symbol_config.character;
                    const auto visual_id = input_new_visual_character(ch, character_config);
                    if (!visual_id) {
                        break;
                    }

                    character_config = *visual_id;
                    need_redraw = true;
                    break;
                }
                case 'l': {
                    const auto visual_id = input_new_visual_id(ch, enum2i(lighting_level), enum2i(FeatureLighting::MAX));
                    if (!visual_id) {
                        break;
                    }

                    lighting_level = i2enum<FeatureLighting>(*visual_id);
                    break;
                }
                case 'd':
                    TerrainService::apply_configured_lighting(terrain.idx);
                    need_redraw = true;
                    break;
                case 'v':
                    do_cmd_knowledge_features(&need_redraw, true, terrain_id, &lighting_level);
                    term_clear();
                    print_visuals_menu(choice_msg);
                    break;
                }
            }

            break;
        }
        case '7':
            do_cmd_knowledge_monsters(player_ptr, &need_redraw, true);
            break;
        case '8':
            do_cmd_knowledge_objects(player_ptr, &need_redraw, true, -1);
            break;
        case '9': {
            auto lighting_level = FeatureLighting::STANDARD;
            do_cmd_knowledge_features(&need_redraw, true, -1, &lighting_level);
            break;
        }
        case 'r':
        case 'R':
            reset_visuals(player_ptr);
            msg_print(_("画面上の[色/文字]を初期値にリセットしました。", "Visual attr/char tables reset."));
            need_redraw = true;
            break;
        default:
            bell();
            break;
        }

        msg_erase();
    }

    screen_load();
    if (need_redraw) {
        do_cmd_redraw(player_ptr);
    }
}
