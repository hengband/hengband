/*!
 * @file display-map.cpp
 * @brief マップのマスに出すシンボルを決める
 */

#include "view/display-map.h"
#include "autopick/autopick-finder.h"
#include "autopick/autopick-methods-table.h"
#include "autopick/autopick-util.h"
#include "game-option/map-screen-options.h"
#include "game-option/special-options.h"
#include "player/player-status.h"
#include "system/baseitem/baseitem-config.h"
#include "system/baseitem/baseitem-service.h"
#include "system/enums/terrain/terrain-tag.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-configs.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "system/terrain/terrain-configs.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "term/z-rand.h"
#include "timed-effect/timed-effects.h"
#include "util/bit-flags-calculator.h"
#include "view/display-symbol.h"
#include "view/original-monster-catalog.h"
#include "view/original-symbol-tiles.h"
#include "view/original-tiles.h"
#include "window/main-window-util.h"
#include "world/world.h"
#include <algorithm>
#include <span>
#include <tl/optional.hpp>

EnumClassFlagGroup<AutopickMethod> display_autopick{}; /*!< 自動拾い状態の設定フラグ */

namespace {
/* 一般的にオブジェクトシンボルとして扱われる記号を定義する(幻覚処理向け) /  Hack -- Legal object codes */
const std::string image_objects = R"(?/|\"!$()_-=[]{},~)";

/* 一般的にモンスターシンボルとして扱われる記号を定義する(幻覚処理向け) / Hack -- Legal monster codes */
const std::string image_monsters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";

/*!
 * @brief オブジェクトの表示を幻覚状態に差し替える
 * @param rng 乱数生成器
 * @return 差し替えたシンボルと色
 */
DisplaySymbol image_object(xso::rng32 &rng)
{
    if (use_graphics) {
        return original_tiles::item_symbol_fallback(BaseitemService::pick_one_at_random(rng).get_symbol());
    }

    const auto color = randnum1<uint8_t>(rng, 15);
    const auto character = rand_choice(rng, image_objects);
    return { color, character }; //!< @details 乱数引数の評価順を固定する.
}

/*!
 * @brief モンスターの表示を幻覚状態に差し替える
 * @param rng 乱数生成器
 * @return 差し替えたシンボルと色
 */
DisplaySymbol image_monster(xso::rng32 &rng)
{
    if (use_graphics) {
        const auto &monraces = MonraceList::get_instance();
        const auto &monrace = monraces.pick_monrace_at_random(rng);
        return original_tiles::monster_catalog_symbol(static_cast<int>(monrace.idx), MonraceConfigs::get_instance().get_symbol(monrace.idx));
    }

    const auto color = randnum1<uint8_t>(rng, 15);
    const auto character = one_in_(rng, 25) ? rand_choice(rng, image_objects) : rand_choice(rng, image_monsters);
    return { color, character };
}

/*!
 * @brief オブジェクト＆モンスターの表示を幻覚状態に差し替える
 * @param rng 乱数生成器
 * @return 差し替えたシンボルと色
 */
DisplaySymbol image_random(xso::rng32 &rng)
{
    if (evaluate_percent(rng, 75)) {
        return image_monster(rng);
    } else {
        return image_object(rng);
    }
}

/*!
 * @brief マップに表示されるべき地形(壁)かどうかを判定する
 * @param floor 階の情報への参照
 * @param grid 判定するグリッド
 * @param terrain グリッドの地形 (MIMIC)
 * @param pos グリッド座標
 * @return 表示されるべきならtrue、そうでないならfalse
 * @details
 * 周り全てが壁に囲まれている壁についてはオプション状態による。
 * 1か所でも空きがあるか、壁ではない地形、金を含む地形、永久岩は表示。
 */
bool is_revealed_wall(const FloorType &floor, const Grid &grid, const TerrainDefinition &terrain, const Pos2D &pos)
{
    if (view_hidden_walls) {
        if (view_unsafe_walls) {
            return true;
        }
        if (none_bits(grid.info, CAVE_UNSAFE)) {
            return true;
        }
    }

    if (terrain.flags.has_not(TerrainCharacteristics::WALL) || terrain.flags.has(TerrainCharacteristics::HAS_GOLD)) {
        return true;
    }

    if (terrain.flags.has(TerrainCharacteristics::PERMANENT) && floor.contains(pos, FloorBoundary::OUTER_WALL_EXCLUSIVE)) {
        return true;
    }

    // 周りに壁でないマス (外周とフロアの外は壁とみなす) が 1 つでもあれば表示する。
    // 外周から 2 マス以上内側のマスは、周りのマスがすべて外周より内側にあるので、フロアの中にあるかを確かめない
    const auto is_away_from_outer_wall = (pos.y >= 2) && (pos.x >= 2) && (pos.y < floor.height - 2) && (pos.x < floor.width - 2);
    const auto dirs = Direction::directions_8();
    return std::any_of(dirs.begin(), dirs.end(), [&floor, &pos, is_away_from_outer_wall](const auto &d) {
        const auto pos_neighbor = pos + d.vec();
        return (is_away_from_outer_wall || floor.contains(pos_neighbor, FloorBoundary::OUTER_WALL_EXCLUSIVE)) && floor.get_grid(pos_neighbor).get_terrain().flags.has_not(TerrainCharacteristics::WALL);
    });
}

/*!
 * @brief 表示すると判定済みの地形を、どの照明状態の記号で描くかを決める
 * @param context マスによらない判定の材料
 * @param grid 判定するグリッド
 * @param terrain グリッドの地形 (MIMIC)
 * @param pos 階の中の座標
 * @return 地形記号の照明状態 (FeatureLighting::STANDARD / FeatureLighting::LITE / FeatureLighting::DARK)
 */
FeatureLighting decide_visible_terrain_lighting(const MapVisibilityContext &context, const Grid &grid, const TerrainDefinition &terrain, const Pos2D &pos)
{
    const auto is_wild_mode = context.is_wild_mode;
    if (terrain.flags.has_not(TerrainCharacteristics::REMEMBER)) {
        if (is_wild_mode) {
            if (view_special_lite && !context.is_daytime) {
                return FeatureLighting::DARK;
            }
        } else if (view_special_lite) {
            if (grid.info & (CAVE_LITE | CAVE_MNLT)) {
                if (view_yellow_lite) {
                    return FeatureLighting::LITE;
                }
            } else if ((grid.info & (CAVE_GLOW | CAVE_MNDK)) != CAVE_GLOW) {
                return FeatureLighting::DARK;
            } else if (!(grid.info & CAVE_VIEW)) {
                if (view_bright_lite) {
                    return FeatureLighting::DARK;
                }
            }
        }

        return FeatureLighting::STANDARD;
    }

    const auto is_blind = context.is_blind;
    const auto has_nocto = context.has_nocto;
    const auto is_darkened = !has_nocto && grid.is_darkened();
    if (is_wild_mode) {
        if (view_granite_lite && (is_blind || !context.is_daytime)) {
            return FeatureLighting::DARK;
        }
    } else if (is_darkened && !is_blind) {
        if (view_granite_lite && view_bright_lite) {
            return FeatureLighting::DARK;
        }
    } else if (view_granite_lite) {
        if (is_blind) {
            return FeatureLighting::DARK;
        } else if (grid.info & (CAVE_LITE | CAVE_MNLT)) {
            if (view_yellow_lite) {
                return FeatureLighting::LITE;
            }
        } else if (view_bright_lite) {
            if (!(grid.info & CAVE_VIEW)) {
                return FeatureLighting::DARK;
            } else if ((grid.info & (CAVE_GLOW | CAVE_MNDK)) != CAVE_GLOW) {
                return FeatureLighting::DARK;
            } else if (terrain.flags.has_not(TerrainCharacteristics::LOS) && !context.floor.is_illuminated_at(context.player.get_position(), pos)) {
                return FeatureLighting::DARK;
            }
        }
    }

    return FeatureLighting::STANDARD;
}
}

/*!
 * @brief マスによらない判定の材料を求める
 * @param player プレイヤー情報
 */
MapVisibilityContext::MapVisibilityContext(const PlayerType &player)
    : player(player)
    , floor(*player.current_floor_ptr)
    , is_blind(player.effects()->blindness().is_active())
    , has_nocto(player.see_nocto != 0)
    , is_wild_mode(AngbandWorld::get_instance().is_wild_mode())
    , is_daytime(AngbandWorld::get_instance().is_daytime())
{
}

/*!
 * @brief 通常の地図描画で地形自体を表示するか判定する (色や重ね描きの前)
 * @param context マスによらない判定の材料
 * @param grid 判定するグリッド (pos のグリッド)
 * @param terrain グリッドの地形 (Grid::get_terrain(TerrainKind::MIMIC))
 * @param pos 階の中の座標
 * @return 不明地形や未調査マークに置き換えず地形を表示するならtrue
 */
bool is_map_terrain_visible(const MapVisibilityContext &context, const Grid &grid, const TerrainDefinition &terrain, const Pos2D &pos)
{
    const auto is_blind = context.is_blind;
    const auto has_nocto = context.has_nocto;
    const auto is_darkened = !context.is_wild_mode && !has_nocto && grid.is_darkened();
    if (terrain.flags.has(TerrainCharacteristics::REMEMBER)) {
        return grid.is_mark() && is_revealed_wall(context.floor, grid, terrain, pos) && !(is_darkened && !is_blind && terrain.flags.has_all_of({ TerrainCharacteristics::LOS, TerrainCharacteristics::PROJECTION }));
    }

    const auto is_visible = any_bits(grid.info, CAVE_MARK | CAVE_LITE | CAVE_MNLT);
    const auto is_glowing = match_bits(grid.info, CAVE_GLOW | CAVE_MNDK, CAVE_GLOW);
    return !is_blind && !is_darkened && (is_visible || (grid.is_view() && (is_glowing || has_nocto)));
}

/*!
 * @brief 通常の地図描画で地形自体を表示するか判定する (色や重ね描きの前)
 * @param player プレイヤー情報
 * @param pos 階の中の座標
 * @return 不明地形や未調査マークに置き換えず地形を表示するならtrue
 * @details 多くのマスを判定するときは、MapVisibilityContext を 1 回だけ作って渡す版を使う。
 */
bool is_map_terrain_visible(const PlayerType &player, const Pos2D &pos)
{
    const auto &grid = player.current_floor_ptr->get_grid(pos);
    return is_map_terrain_visible(MapVisibilityContext(player), grid, grid.get_terrain(TerrainKind::MIMIC), pos);
}

/*!
 * @brief 地形を表示すると判定済みのマスについて、通常の地図描画でどの照明状態の記号で描くかを返す
 * @param context マスによらない判定の材料
 * @param grid 判定するグリッド (pos のグリッド)
 * @param terrain グリッドの地形 (Grid::get_terrain(TerrainKind::MIMIC))
 * @param pos 階の中の座標
 * @param monochrome 通常マップの最終描画で色を上書きする場合の色
 * @return 地形記号の照明状態 (FeatureLighting::STANDARD / FeatureLighting::LITE / FeatureLighting::DARK)
 * @details is_map_terrain_visible() が真のマスに使う。表示するかを判定し直さないので、表示しないマスに使うと
 * decide_map_terrain_lighting() と結果が食い違う。
 * 同じ色と文字を描く照明状態は最小の添字に統合し、表示で区別できない内部状態を公開しない。
 */
FeatureLighting decide_visible_map_terrain_lighting(const MapVisibilityContext &context, const Grid &grid, const TerrainDefinition &terrain, const Pos2D &pos, tl::optional<uint8_t> monochrome)
{
    if (monochrome == TERM_DARK) {
        return FeatureLighting::STANDARD;
    }

    const auto lighting = decide_visible_terrain_lighting(context, grid, terrain, pos);
    if (original_tiles::is_enabled()) {
        return lighting;
    }
    const auto &symbols = TerrainConfigs::get_instance().get_symbols(terrain.idx);
    const auto &displayed = symbols.at(lighting);
    for (const auto candidate : EnumRange(FeatureLighting::STANDARD, lighting)) {
        const auto &other = symbols.at(candidate);
        if (other.character == displayed.character && (monochrome || other.color == displayed.color)) {
            return candidate;
        }
    }

    return lighting;
}

/*!
 * @brief 通常の地図描画で地形をどの照明状態の記号で描くかを返す
 * @param context マスによらない判定の材料
 * @param pos 階の中の座標
 * @param monochrome 通常マップの最終描画で色を上書きする場合の色
 * @return 地形記号の照明状態 (FeatureLighting::STANDARD / FeatureLighting::LITE / FeatureLighting::DARK)。地形を表示しない座標は FeatureLighting::STANDARD
 * @details 同じ色と文字を描く照明状態は最小の添字に統合し、表示で区別できない内部状態を公開しない。
 */
FeatureLighting decide_map_terrain_lighting(const MapVisibilityContext &context, const Pos2D &pos, tl::optional<uint8_t> monochrome)
{
    const auto &grid = context.floor.get_grid(pos);
    const auto &terrain = grid.get_terrain(TerrainKind::MIMIC);
    if (!is_map_terrain_visible(context, grid, terrain, pos)) {
        return FeatureLighting::STANDARD;
    }

    return decide_visible_map_terrain_lighting(context, grid, terrain, pos, monochrome);
}

/*!
 * @brief 通常の地図描画で地形をどの照明状態の記号で描くかを返す
 * @param player プレイヤー情報
 * @param pos 階の中の座標
 * @param monochrome 通常マップの最終描画で色を上書きする場合の色
 * @return 地形記号の照明状態 (FeatureLighting::STANDARD / FeatureLighting::LITE / FeatureLighting::DARK)。地形を表示しない座標は FeatureLighting::STANDARD
 * @details 多くのマスを判定するときは、MapVisibilityContext を 1 回だけ作って渡す版を使う。
 */
FeatureLighting decide_map_terrain_lighting(const PlayerType &player, const Pos2D &pos, tl::optional<uint8_t> monochrome)
{
    return decide_map_terrain_lighting(MapVisibilityContext(player), pos, monochrome);
}

/*!
 * @brief 指定した座標の地形・物体・モンスターの表示属性を取得する
 * @param player_ptr プレイヤー情報への参照ポインタ
 * @param context マスによらない判定の材料
 * @param pos 階の中の座標
 * @return 前景・背景のシンボルと色
 */
static DisplaySymbolPair map_info_impl(PlayerType *player_ptr, const MapVisibilityContext &context, const Pos2D &pos)
{
    const auto &floor = context.floor;
    const auto &grid = floor.get_grid(pos);
    const auto &terrains = TerrainList::get_instance();
    const auto tag_unsafe = (view_unsafe_grids && (grid.info & CAVE_UNSAFE)) ? TerrainTag::UNDETECTED : TerrainTag::NONE;
    const auto &terrain_mimic = grid.get_terrain(TerrainKind::MIMIC);
    const auto is_visible = is_map_terrain_visible(context, grid, terrain_mimic, pos);
    const auto &terrain_shown = is_visible ? terrain_mimic : terrains.get_terrain(tag_unsafe);
    const auto lighting = is_visible ? decide_visible_terrain_lighting(context, grid, terrain_mimic, pos) : FeatureLighting::STANDARD;
    auto symbol_config = TerrainConfigs::get_instance().get_symbols(terrain_shown.idx).at(lighting);
    symbol_config = original_tiles::terrain_symbol(context, pos, terrain_shown, enum2i(lighting), symbol_config);
    if (feat_priority == -1) {
        feat_priority = terrain_shown.priority;
    }

    DisplaySymbolPair symbol_pair(symbol_config, symbol_config);

    // 描画の回数は環境によって変わるため、ゲームのターンと座標から作った乱数生成器を使い、表示をゲームの状態だけで決める。
    // 作るのは乱数が要る場合 (幻覚・万色など) だけにする
    tl::optional<xso::rng32> display_rng;
    const auto get_display_rng = [&display_rng, &pos]() -> xso::rng32 & {
        if (!display_rng) {
            display_rng = make_keyed_rng(KeyedRngPurpose::MAP_SYMBOL, { AngbandWorld::get_instance().game_turn, pos.y, pos.x });
        }

        return *display_rng;
    };

    const auto is_hallucinated = player_ptr->effects()->hallucination().is_active();
    if (is_hallucinated && one_in_(get_display_rng(), 256)) {
        symbol_pair.symbol_foreground = image_random(get_display_rng());
    }

    for (const auto this_o_idx : grid.o_idx_list) {
        const auto &item = *floor.o_list[this_o_idx];
        if (item.marked.has_not(OmType::FOUND)) {
            continue;
        }

        if (display_autopick.any()) {
            match_autopick = find_autopick_list(player_ptr, &item);
            if (match_autopick == -1) {
                continue;
            }

            const auto &act = autopick_list[match_autopick].action;
            if (act.has(AutopickMethod::DISPLAY) && (act.has_any_of(display_autopick))) {
                autopick_obj = &item;
            } else {
                match_autopick = -1;
                continue;
            }
        }

        symbol_pair.symbol_foreground = item.get_symbol();
        feat_priority = 20;
        if (is_hallucinated) {
            symbol_pair.symbol_foreground = image_object(get_display_rng());
        } else {
            symbol_pair.symbol_foreground = original_tiles::item_symbol(item, symbol_pair.symbol_foreground);
        }

        break;
    }

    if (grid.has_monster() && display_autopick.any()) {
        symbol_pair.symbol_foreground = set_term_color(player_ptr, pos, symbol_pair.symbol_foreground);
        return symbol_pair;
    }

    const auto &monster = floor.m_list[grid.m_idx];
    if (!monster.ml) {
        symbol_pair.symbol_foreground = set_term_color(player_ptr, pos, symbol_pair.symbol_foreground);
        return symbol_pair;
    }

    const auto &monrace_ap = monster.get_apparent_monrace();
    const auto appearance = MonraceConfigs::get_instance().get_symbol(monrace_ap.idx);
    const auto monster_symbol = [&](DisplaySymbol symbol) {
        const auto appearance_color = monrace_ap.visual_flags.has(MonsterVisualType::SHAPECHANGER) ? symbol.color : appearance.color;
        if (original_tiles::monster_catalog_available && !monrace_ap.visual_flags.has(MonsterVisualType::SHAPECHANGER)) {
            return original_tiles::monster_catalog_symbol(static_cast<int>(monrace_ap.idx), symbol);
        }
        return original_tiles::monster_symbol(symbol, appearance_color);
    };
    feat_priority = 30;
    if (is_hallucinated) {
        if (!monrace_ap.visual_flags.has_all_of({ MonsterVisualType::CLEAR, MonsterVisualType::CLEAR_COLOR })) {
            symbol_pair.symbol_foreground = image_monster(get_display_rng());
        }

        symbol_pair.symbol_foreground = set_term_color(player_ptr, pos, symbol_pair.symbol_foreground);
        return symbol_pair;
    }

    symbol_config = appearance;
    const auto use_ascii_monster_colors = !use_graphics || (original_tiles::is_enabled() && symbol_config.is_ascii_graphics());
    if (monrace_ap.visual_flags.has_none_of({ MonsterVisualType::CLEAR, MonsterVisualType::SHAPECHANGER, MonsterVisualType::CLEAR_COLOR, MonsterVisualType::MULTI_COLOR, MonsterVisualType::RANDOM_COLOR })) {
        symbol_pair.symbol_foreground = set_term_color(player_ptr, pos, monster_symbol(symbol_config));
        return symbol_pair;
    }

    if (monrace_ap.visual_flags.has_all_of({ MonsterVisualType::CLEAR, MonsterVisualType::CLEAR_COLOR })) {
        symbol_pair.symbol_foreground = set_term_color(player_ptr, pos, symbol_pair.symbol_foreground);
        return symbol_pair;
    }

    if (monrace_ap.visual_flags.has(MonsterVisualType::CLEAR_COLOR) && (symbol_pair.symbol_foreground.color != TERM_DARK) && !use_graphics) {
        /* Do nothing */
    } else if (monrace_ap.visual_flags.has(MonsterVisualType::MULTI_COLOR) && use_ascii_monster_colors) {
        if (monrace_ap.visual_flags.has(MonsterVisualType::ANY_COLOR)) {
            symbol_pair.symbol_foreground.color = randnum1<uint8_t>(get_display_rng(), 15);
        } else {
            constexpr static auto colors = {
                TERM_RED,
                TERM_L_RED,
                TERM_WHITE,
                TERM_L_GREEN,
                TERM_BLUE,
                TERM_L_DARK,
                TERM_GREEN,
            };

            symbol_pair.symbol_foreground.color = rand_choice(get_display_rng(), colors);
        }
    } else if (monrace_ap.visual_flags.has(MonsterVisualType::RANDOM_COLOR) && use_ascii_monster_colors) {
        symbol_pair.symbol_foreground.color = grid.m_idx % 15 + 1;
    } else {
        symbol_pair.symbol_foreground.color = symbol_config.color;
    }

    if (monrace_ap.visual_flags.has(MonsterVisualType::CLEAR) && (symbol_pair.symbol_foreground.character != ' ') && !use_graphics) {
        symbol_pair.symbol_foreground = set_term_color(player_ptr, pos, symbol_pair.symbol_foreground);
        return symbol_pair;
    }

    if (monrace_ap.visual_flags.has(MonsterVisualType::SHAPECHANGER)) {
        auto &rng = get_display_rng();
        if (use_graphics) {
            const auto &monraces = MonraceList::get_instance();
            const auto &monrace = monraces.pick_monrace_at_random(rng);
            symbol_pair.symbol_foreground = MonraceConfigs::get_instance().get_symbol(monrace.idx);
        } else {
            symbol_pair.symbol_foreground.character = one_in_(rng, 25) ? rand_choice(rng, image_objects) : rand_choice(rng, image_monsters);
        }

        symbol_pair.symbol_foreground = set_term_color(player_ptr, pos, monster_symbol(symbol_pair.symbol_foreground));
        return symbol_pair;
    }

    symbol_pair.symbol_foreground = set_term_color(player_ptr, pos, monster_symbol({ symbol_pair.symbol_foreground.color, symbol_config.character }));
    return symbol_pair;
}

/*!
 * @brief 指定した座標の地形・物体・モンスターの表示属性を取得する
 * @param player_ptr プレイヤー情報への参照ポインタ
 * @param context マスによらない判定の材料 (player_ptr から作ったもの)
 * @param pos 階の中の座標
 * @return 前景・背景のシンボルと色
 */
DisplaySymbolPair map_info(PlayerType *player_ptr, const MapVisibilityContext &context, const Pos2D &pos)
{
    return original_tiles::encode_foreground(context, pos, map_info_impl(player_ptr, context, pos));
}

/*!
 * @brief 指定した座標の地形・物体・モンスターの表示属性を取得する
 * @param player_ptr プレイヤー情報への参照ポインタ
 * @param pos 階の中の座標
 * @return 前景・背景のシンボルと色
 * @details 多くのマスを求めるときは、MapVisibilityContext を 1 回だけ作って渡す版を使う。
 */
DisplaySymbolPair map_info(PlayerType *player_ptr, const Pos2D &pos)
{
    return map_info(player_ptr, MapVisibilityContext(*player_ptr), pos);
}

/*!
 * @brief 単色表示色を取得する
 *
 * 以下のゲームの状態にしたがってマップを単色表示する場合にその色を返す。
 * なお、タイル表示モードでは適用されない。
 *
 * - モンスターが時間停止スキルを使用中: TERM_DARK(マップが黒一色となりなにも表示されない)
 * - プレイヤーが無敵状態もしくは時間停止スキルを使用中: TERM_WHITE
 * - プレイヤーが幽体化スキルを使用中: TERM_L_DARK
 *
 * @return 単色表示色。単色表示を行わない場合はtl::nullopt
 */
tl::optional<uint8_t> get_monochrome_display_color(PlayerType *player_ptr)
{
    if (use_graphics) {
        return tl::nullopt;
    }

    if (AngbandWorld::get_instance().timewalk_m_idx) {
        return TERM_DARK;
    }
    if (is_invuln(player_ptr) || player_ptr->timewalk) {
        return TERM_WHITE;
    }
    if (player_ptr->wraith_form) {
        return TERM_L_DARK;
    }

    return tl::nullopt;
}
