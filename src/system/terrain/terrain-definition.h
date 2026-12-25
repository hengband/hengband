/*!
 * @file terrain-definition.h
 * @brief 地形定義 (TerrainDefinition) の宣言
 */

#pragma once

#include "system/angband.h"
#include "system/enums/store-sale-type.h"
#include "system/enums/terrain/building-type.h"
#include "system/enums/terrain/pattern-tile-type.h"
#include "system/enums/terrain/terrain-characteristics.h"
#include "system/enums/terrain/terrain-conversion-type.h"
#include "system/enums/terrain/trap.h"
#include "util/dice.h"
#include "util/enum-converter.h"
#include "util/enum-range.h"
#include "util/flag-group.h"
#include "view/display-symbol.h"
#include <cstdint>
#include <flat_map>
#include <string>
#include <vector>

/* Number of feats we change to (Excluding default). Used in TerrainDefinitions.jsonc. */
constexpr auto MAX_FEAT_STATES = 8;

/*!
 * @brief 地形記号の照明状態
 */
enum class FeatureLighting : uint8_t {
    STANDARD,
    LITE,
    DARK,
    MAX,
};

inline constexpr auto FEATURE_LIGHTINGS = EnumRange(FeatureLighting::STANDARD, FeatureLighting::MAX);
inline constexpr auto NONSTANDARD_FEATURE_LIGHTINGS = EnumRange(FeatureLighting::LITE, FeatureLighting::MAX);

/*!
 * @brief 標準・明・暗の3つを持つ地形シンボルを作る
 * @param symbol 3つの照明状態に入れるシンボル
 * @return 空でない地形シンボル
 * @details 空の flat_map を .at() すると例外になる。定義と設定は、最初から3つのキーを持つ。
 */
inline std::flat_map<FeatureLighting, DisplaySymbol> make_terrain_symbols(DisplaySymbol symbol = {})
{
    return {
        { FeatureLighting::STANDARD, symbol },
        { FeatureLighting::LITE, symbol },
        { FeatureLighting::DARK, symbol },
    };
}

enum class TerrainAction {
    DESTROY = 1,
    NO_DROP = 2,
    CRASH_GLASS = 3,
    MAX,
};

class TerrainGenerationChange {
public:
    TerrainGenerationChange() = default;
    std::string result_tag{}; /*!< 生成時の変化先地形タグ */
    FEAT_IDX result{}; /*!< 生成時の変化先地形ID */
    int probability{}; /*!< 変化確率(%) */
};

/*!
 * @brief 地形状態変化指定構造体
 */
class TerrainState {
public:
    TerrainState() = default;
    TerrainCharacteristics action{}; /*!< 変化条件をFF_*のIDで指定 */
    std::string result_tag{}; /*!< 変化先ID */
    FEAT_IDX result{}; /*!< 変化先ID */
};

/*!
 * @brief 地形定義
 */
enum class TerrainTag;
class TerrainDefinition {
public:
    TerrainDefinition() = default;
    FEAT_IDX idx{};
    std::string name; /*!< 地形名 */
    std::string text; /*!< 地形説明 */
    std::string tag; /*!< 地形特性タグ */

    /*!
     * @brief 地形特性タグ (enum class版)
     * @todo string型のtagが不要になったら削除する
     */
    TerrainTag tag_enum{};
    std::string mimic_tag;
    std::string destroyed_tag;
    FEAT_IDX mimic{}; /*!< 未確定時の外形地形ID / Feature to mimic */
    FEAT_IDX destroyed{}; /*!< *破壊*に巻き込まれた時の地形移行先(未実装？) / Default destroyed state */
    EnumClassFlagGroup<TerrainCharacteristics> flags{}; /*!< 地形の基本特性ビット配列 / Flags */
    int16_t priority{}; /*!< 縮小表示で省略する際の表示優先度 / Map priority */
    TerrainState state[MAX_FEAT_STATES]{}; /*!< TerrainState テーブル */
    TrapType trap_type = TrapType::NOT_TRAP; /*!< トラップ種別 */
    PatternTileType pattern_tile_type = PatternTileType::NOT_PATTERN; /*!< パターン種別 */
    StoreSaleType store_sale_type = StoreSaleType::NONE; /*!< 店舗種別 */
    BuildingType building_type = BuildingType::NONE; /*!< 施設種別 */
    TerrainConversionType conversion_type = TerrainConversionType::NONE; /*!< 変換地形種別 */
    int stream_index = -1; /*!< 川地形種別 (ダンジョンの streams の位置。数を超える位置では元の地形のまま。STREAM 以外では -1) */
    uint8_t door_power{}; /*!< 扉の強度 */
    uint8_t trap_power{}; /*!< 罠の解除難易度 */
    uint8_t tunnel_power{}; /*!< トンネル掘削難易度 */
    Dice gold_drop{}; /*!< 財宝地形から生成する財宝数 */
    std::vector<TerrainGenerationChange> generation_changes; /*!< 生成時の変化候補 */
    std::flat_map<FeatureLighting, DisplaySymbol> symbol_definitions = make_terrain_symbols(); //!< デフォルトの地形シンボル (色/文字).

    static bool has(TerrainCharacteristics tc, TerrainAction ta);

    bool is_permanent_wall() const;
    bool can_damage_player() const;
    bool is_open() const;
    bool is_closed_door() const;
    bool has(TerrainCharacteristics tc) const;
    bool init_trap_type(TrapType type);
    bool init_pattern_tile_type(PatternTileType type);
    bool init_store_sale_type(StoreSaleType type);
    bool init_building_type(BuildingType type);
    bool init_conversion_type(TerrainConversionType type, int index_stream);
};
