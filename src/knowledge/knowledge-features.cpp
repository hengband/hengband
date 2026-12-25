/*!
 * @file knowledge-features.cpp
 * @brief 地形に関する情報を表示する
 */

#include "knowledge/knowledge-features.h"
#include "core/asking-player.h"
#include "game-option/special-options.h"
#include "io-dump/dump-util.h"
#include "io/input-context.h"
#include "io/temp-file.h"
#include "knowledge/lighting-level-table.h"
#include "locale/multibyte-char.h"
#include "system/monrace/monrace-definition.h"
#include "system/player-type-definition.h"
#include "system/services/dungeon-service.h"
#include "system/terrain/terrain-configs.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "system/terrain/terrain-service.h"
#include "term/gameterm.h"
#include "term/screen-processor.h"
#include "term/term-color-types.h"
#include "util/int-char-converter.h"
#include "world/world.h"
#include <fmt/format.h>
#include <fmt/ostream.h>
#include <ostream>

/*!
 * @brief 一覧に載せる地形のIDを集める
 * @return 集めた地形のIDの一覧 (地形の一覧の順)
 */
std::vector<FEAT_IDX> collect_features()
{
    std::vector<FEAT_IDX> feat_idx;
    for (const auto &terrain : TerrainList::get_instance()) {
        if (terrain.name.empty()) {
            continue;
        }
        if (terrain.mimic != terrain.idx) {
            continue;
        }

        feat_idx.push_back(terrain.idx);
    }

    return feat_idx;
}

/*
 * Display the features in a group.
 */
static void display_feature_list(int col, int row, int per_page, const std::vector<FEAT_IDX> &feat_idx, FEAT_IDX feat_cur, FEAT_IDX feat_top, bool visual_only, FeatureLighting lighting_level)
{
    std::array<int, enum2i(FeatureLighting::MAX)> lit_col{};
    int f_idx_col = use_bigtile ? 62 : 64;

    lit_col[enum2i(FeatureLighting::STANDARD)] = use_bigtile ? (71 - enum2i(FeatureLighting::MAX)) : 71;
    for (const auto i : NONSTANDARD_FEATURE_LIGHTINGS) {
        lit_col[enum2i(i)] = lit_col[enum2i(FeatureLighting::STANDARD)] + 2 + (i - FeatureLighting::LITE) * 2 + (use_bigtile ? enum2i(i) : 0);
    }

    const auto is_wizard = AngbandWorld::get_instance().wizard;
    const auto &terrains = TerrainList::get_instance();
    auto &terrain_configs = TerrainConfigs::get_instance();
    int i;
    for (i = 0; i < per_page && (feat_top + i < std::ssize(feat_idx)); i++) {
        TERM_COLOR attr;
        auto terrain_id = feat_idx[feat_top + i];
        const auto &terrain = terrains.get_terrain(terrain_id);
        const auto &configured = terrain_configs.get_symbols(terrain.idx);
        int row_i = row + i;
        attr = ((i + feat_top == feat_cur) ? TERM_L_BLUE : TERM_WHITE);
        c_prt(attr, terrain.name.data(), row_i, col);
        if (per_page == 1) {
            c_prt(attr, fmt::format("({})", lighting_level_str.at(lighting_level)), row_i, col + 1 + str_display_width(terrain.name));
            const auto &symbol_config = configured.at(lighting_level);
            c_prt(attr, fmt::format("{:02x}/{:02x}", symbol_config.color, static_cast<uint8_t>(symbol_config.character)), row_i,
                f_idx_col - ((is_wizard || visual_only) ? 6 : 2));
        }
        if (is_wizard || visual_only) {
            c_prt(attr, fmt::format("{}", terrain_id), row_i, f_idx_col);
        }

        const auto &symbol_standard = configured.at(FeatureLighting::STANDARD);
        term_queue_bigchar(lit_col[enum2i(FeatureLighting::STANDARD)], row_i, { symbol_standard, {} });
        term_putch(lit_col[enum2i(FeatureLighting::LITE)], row_i, { TERM_SLATE, '(' });
        for (const auto j : EnumRange(FeatureLighting::DARK, FeatureLighting::MAX)) {
            term_putch(lit_col[enum2i(j)], row_i, { TERM_SLATE, '/' });
        }

        term_putch(lit_col[enum2i(FeatureLighting::DARK)] + (use_bigtile ? 3 : 2), row_i, { TERM_SLATE, ')' });
        for (const auto j : NONSTANDARD_FEATURE_LIGHTINGS) {
            const auto &symbol_config = configured.at(j);
            term_queue_bigchar(lit_col[enum2i(j)] + 1, row_i, { symbol_config, {} });
        }
    }

    for (; i < per_page; i++) {
        term_erase(col, row + i);
    }
}

/*
 * Interact with feature visuals.
 */
void do_cmd_knowledge_features(bool *need_redraw, bool visual_only, IDX direct_f_idx, FeatureLighting *lighting_level)
{
    TermCenteredOffsetSetter tcos(MAIN_TERM_MIN_COLS, tl::nullopt);
    std::flat_map<FeatureLighting, DisplaySymbol> symbols{};
    const auto &[wid, hgt] = term_get_size();
    auto &terrains = TerrainList::get_instance();
    std::vector<FEAT_IDX> feat_idx;

    const std::string terrain_group(_("地形    ", "Terrains")); //!< @details 他と合わせるためgroupと呼ぶ.
    const auto max_length = str_display_width(terrain_group);
    TERM_COLOR attr_top = 0;
    bool visual_list = false;
    byte char_left = 0;
    TERM_LEN browser_rows = hgt - 8;
    const auto width = wid - static_cast<int>(max_length + 3);
    if (direct_f_idx >= 0) {
        const auto &terrain = terrains.get_terrain(direct_f_idx);
        auto &configured = TerrainConfigs::get_instance().get_symbols(terrain.idx);
        auto &symbol_config = configured.at(*lighting_level);
        feat_idx.push_back(static_cast<FEAT_IDX>(direct_f_idx));
        symbols = configured;
        (void)visual_mode_command('v', &visual_list, browser_rows - 1, width, &attr_top, &char_left, &symbol_config.color,
            &symbol_config.character, need_redraw);
    }

    FEAT_IDX old_grp_cur = -1;
    FEAT_IDX grp_cur = 0;
    FEAT_IDX grp_top = 0;
    FEAT_IDX feat_cur = 0;
    FEAT_IDX feat_top = 0;
    TERM_LEN column = 0;
    bool flag = false;
    bool redraw = true;
    const auto is_wizard = AngbandWorld::get_instance().wizard;
    auto &symbols_cb = DisplaySymbolsClipboard::get_instance();
    auto &terrain_configs = TerrainConfigs::get_instance();
    while (!flag) {
        char ch;
        if (redraw) {
            clear_from(0);

            prt(_("表示 - 地形", "Visuals - features"), 2, 0);
            if (direct_f_idx < 0) {
                prt(_("グループ", "Group"), 4, 0);
            }
            prt(_("名前", "Name"), 4, max_length + 3);
            if (use_bigtile) {
                if (is_wizard || visual_only) {
                    prt("Idx", 4, 62);
                }
                prt(_("文字 ( l/ d)", "Sym ( l/ d)"), 4, 66);
            } else {
                if (is_wizard || visual_only) {
                    prt("Idx", 4, 64);
                }
                prt(_("文字 (l/d)", "Sym (l/d)"), 4, 68);
            }

            for (FEAT_IDX i = 0; i < 78; i++) {
                term_putch(i, 5, { TERM_WHITE, '=' });
            }

            if (direct_f_idx < 0) {
                for (FEAT_IDX i = 0; i < browser_rows; i++) {
                    term_putch(max_length + 1, 6 + i, { TERM_WHITE, '|' });
                }
            }

            redraw = false;
        }

        if (direct_f_idx < 0) {
            if (grp_cur < grp_top) {
                grp_top = grp_cur;
            }
            if (grp_cur >= grp_top + browser_rows) {
                grp_top = grp_cur - browser_rows + 1;
            }

            static const std::vector<short> terrain_group_num = { 0 }; // size - 1 を引数に入れる必要があるので0.
            display_group_list(max_length, browser_rows, terrain_group_num, { terrain_group }, grp_cur, grp_top);
            if (old_grp_cur != grp_cur) {
                old_grp_cur = grp_cur;
                feat_idx = collect_features();
            }

            while (feat_cur < feat_top) {
                feat_top = std::max<short>(0, feat_top - browser_rows / 2);
            }
            while (feat_cur >= feat_top + browser_rows) {
                feat_top = std::min<short>(std::ssize(feat_idx) - browser_rows, feat_top + browser_rows / 2);
            }
        }

        if (!visual_list) {
            display_feature_list(max_length + 3, 6, browser_rows, feat_idx, feat_cur, feat_top, visual_only, FeatureLighting::STANDARD);
        } else {
            feat_top = feat_cur;
            display_feature_list(max_length + 3, 6, 1, feat_idx, feat_cur, feat_top, visual_only, *lighting_level);
            display_visual_list(max_length + 3, 7, browser_rows - 1, width, attr_top, char_left);
        }

        const auto key_guide = fmt::format(_("<方向>{}, 'd'で標準光源効果{}, ESC", "<dir>{}, 'd' for default lighting{}, ESC"), visual_list ? _(", ENTERで決定, 'a'で対象明度変更", ", ENTER to accept, 'a' for lighting level") : _(", 'v'でシンボル変更", ", 'v' for visuals"), (symbols_cb.symbol != DisplaySymbol()) ? _(", 'c', 'p'でペースト", ", 'c', 'p' to paste") : _(", 'c'でコピー", ", 'c' to copy"));
        prt(key_guide, hgt - 1, 0);

        // 一覧に載る地形が無ければ、地形を引かずに ESC だけを受け付ける
        if (feat_idx.empty()) {
            if (input_key_with_context(InputKind::BROWSER, key_guide) == ESCAPE) {
                flag = true;
            }

            continue;
        }

        const auto &terrain = terrains.get_terrain(feat_idx[feat_cur]);
        auto &configured = terrain_configs.get_symbols(terrain.idx);
        auto &symbol_orig = configured.at(*lighting_level);
        if (visual_list) {
            place_visual_list_cursor(max_length + 3, 7, symbol_orig.color, static_cast<uint8_t>(symbol_orig.character), attr_top, char_left);
        } else if (!column) {
            term_gotoxy(0, 6 + (grp_cur - grp_top));
        } else {
            term_gotoxy(max_length + 3, 6 + (feat_cur - feat_top));
        }

        ch = input_key_with_context(InputKind::BROWSER, key_guide);
        if (visual_list && ((ch == 'A') || (ch == 'a'))) {
            const auto prev_lighting_level = *lighting_level;
            if (ch == 'A') {
                *lighting_level = (*lighting_level == FeatureLighting::STANDARD) ? FeatureLighting::DARK : *lighting_level - 1;
            } else {
                *lighting_level = (*lighting_level == FeatureLighting::DARK) ? FeatureLighting::STANDARD : *lighting_level + 1;
            }

            const auto &symbol_previous = configured.at(prev_lighting_level);
            const auto &symbol_lightning = configured.at(*lighting_level);
            if (symbol_previous.color != symbol_lightning.color) {
                attr_top = std::max<int8_t>(0, (symbol_lightning.color & 0x7f) - 5);
            }

            if (symbol_previous.character != symbol_lightning.character) {
                char_left = calc_visual_list_char_left(symbol_lightning.character);
            }

            continue;
        }

        if ((ch == 'D') || (ch == 'd')) {
            const auto symbol_previous = configured.at(*lighting_level);
            TerrainService::apply_configured_lighting(terrain.idx);
            const auto &symbol_current = configured.at(*lighting_level);
            if (visual_list) {
                if (symbol_previous.color != symbol_current.color) {
                    attr_top = std::max<int8_t>(0, (symbol_current.color & 0x7f) - 5);
                }

                if (symbol_previous.character != symbol_current.character) {
                    char_left = calc_visual_list_char_left(symbol_current.character);
                }
            } else {
                *need_redraw = true;
            }

            continue;
        }

        if (visual_mode_command(ch, &visual_list, browser_rows - 1, width, &attr_top, &char_left, &symbol_orig.color, &symbol_orig.character, need_redraw)) {
            switch (ch) {
            case ESCAPE:
                configured = symbols;

                [[fallthrough]];
            case '\n':
            case '\r':
                if (direct_f_idx >= 0) {
                    flag = true;
                } else {
                    *lighting_level = FeatureLighting::STANDARD;
                }
                break;
            case 'V':
            case 'v':
                symbols = configured;
                *lighting_level = FeatureLighting::STANDARD;
                break;

            case 'C':
            case 'c':
                if (visual_list) {
                    break;
                }

                symbols_cb.set_symbol(configured);
                break;
            case 'P':
            case 'p': {
                if (visual_list) {
                    break;
                }

                for (const auto i : NONSTANDARD_FEATURE_LIGHTINGS) {
                    auto &symbol_config = configured.at(i);
                    auto &symbol = symbols_cb.symbols.at(i);
                    const auto has_character = symbol.has_character();
                    if ((symbol.color != 0) || (!(symbol.character & 0x80) && has_character)) {
                        symbol_config.color = symbol.color;
                    }

                    if (has_character) {
                        symbol_config.character = symbol.character;
                    }
                }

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

        default: {
            constexpr auto dummy_count = 0;
            browser_cursor(ch, &column, &grp_cur, dummy_count, &feat_cur, std::ssize(feat_idx));
            break;
        }
        }
    }
}

/*
 * Dungeon
 */
void do_cmd_knowledge_dungeon(PlayerType *player_ptr)
{
    TempFile fff;

    const auto known_dungeons = DungeonService::build_known_dungeons(DungeonMessageFormat::KNOWLEDGE);
    for (const auto &known_dungeon : known_dungeons) {
        fmt::print(fff, "{}", known_dungeon);
    }

    show_temp_file(player_ptr->name, fff, _("今までに入ったダンジョン", "Dungeon"));
}
