/*!
 * @file grid-type-definition.h
 * @brief ダンジョンの1マス (Grid) の定義
 */

#pragma once

#include "object/object-index-list.h"
#include "system/angband.h"
#include "system/enums/grid-flow.h"
#include "system/enums/terrain/terrain-kind.h"
#include "util/enum-converter.h"
#include "util/point-2d.h"
#include <array>

/*
 * 特殊なマス状態フラグ / Special grid flags
 */
constexpr auto CAVE_MARK = 0x0001; /*!< 現在プレイヤーの記憶に収まっている / memorized feature */
constexpr auto CAVE_GLOW = 0x0002; /*!< マス自体が光源を持っている / self-illuminating */
constexpr auto CAVE_NO_TELEPORT_DEST = 0x0004; /*!< Vaultの一部でありテレポート等の移動先にできない / part of a vault; forbidden as a teleport destination */
constexpr auto CAVE_ROOM = 0x0008; /*!< 生成された部屋の一部である / part of a room */
constexpr auto CAVE_LITE = 0x0010; /*!< 現在光に照らされている / lite flag  */
constexpr auto CAVE_VIEW = 0x0020; /*!< 現在プレイヤーの視界に収まっている / view flag */
constexpr auto CAVE_TEMP = 0x0040; /*!< 光源に関する処理のアルゴリズム用記録フラグ / temp flag */
constexpr auto CAVE_XTRA = 0x0080; /*!< 視界に関する処理のアルゴリズム用記録フラグ(update_view()等参照) / misc flag */
constexpr auto CAVE_MNLT = 0x0100; /*!< モンスターの光源によって照らされている / Illuminated by monster */
constexpr auto CAVE_MNDK = 0x8000; /*!< モンスターの暗源によって暗闇になっている / Darken by monster */

/* Used only while floor generation */
constexpr auto CAVE_FLOOR = 0x0200; /*!< フロア属性のあるマス */
constexpr auto CAVE_EXTRA = 0x0400;
constexpr auto CAVE_INNER = 0x0800;
constexpr auto CAVE_OUTER = 0x1000;
constexpr auto CAVE_SOLID = 0x2000;
constexpr auto CAVE_VAULT = 0x4000;
constexpr auto CAVE_MASK = CAVE_FLOOR | CAVE_EXTRA | CAVE_INNER | CAVE_OUTER | CAVE_SOLID | CAVE_VAULT;

/* Used only after floor generation */
constexpr auto CAVE_KNOWN = 0x0200; /* Directly viewed or map detected flag */
constexpr auto CAVE_NOTE = 0x0400; /* Flag for delayed visual update (needs note_spot()) */
constexpr auto CAVE_REDRAW = 0x0800; /* Flag for delayed visual update (needs lite_spot()) */
constexpr auto CAVE_OBJECT = 0x1000; /* Mirror, rune, etc. */
constexpr auto CAVE_UNSAFE = 0x2000; /* Might have trap */
constexpr auto CAVE_IN_DETECT = 0x4000; /* trap detected area (inner circle only) */

enum class TerrainCharacteristics;
enum class TerrainTag;
class TerrainDefinition;
class Grid {
public:
    BIT_FLAGS info{}; /* Hack -- grid flags */

    FEAT_IDX feat{}; /* Hack -- feature type */
    ObjectIndexList o_idx_list; /* Object list in this grid */
    MONSTER_IDX m_idx{}; /* Monster in this grid */

    /*
     * 地形の特別な情報を保存する / Special grid info
     * 具体的な使用一覧はクエスト行き階段の移行先クエストID、
     * 各ダンジョン入口の移行先ダンジョンID、
     */
    int16_t special{};

    FEAT_IDX mimic{}; /* Feature to mimic */

    std::array<uint8_t, enum2i(GridFlow::MAX)> costs{}; //!< Cost of flowing
    std::array<uint8_t, enum2i(GridFlow::MAX)> dists{}; //!< Distance from player
    byte when{}; //!< プレイヤーの匂いが付いた時刻 (モンスターの追跡用)

    static int calc_distance(const Pos2D &pos1, const Pos2D &pos2);

    short get_terrain_id(TerrainKind tk = TerrainKind::NORMAL) const;
    bool is_floor() const;
    bool is_room() const;
    bool is_extra() const;
    bool is_inner() const;
    bool is_outer() const;
    bool is_solid() const;
    bool is_no_teleport_dest() const;
    bool is_lite() const;
    bool is_redraw() const;
    bool is_view() const;
    bool is_object() const;
    bool is_mark() const;
    bool is_hidden() const;
    bool is_mirror() const;
    bool is_rune_protection() const;
    bool is_rune_explosion() const;
    bool is_open() const;
    bool is_closed_door(bool is_mimic) const;
    bool is_hidden_door() const;
    bool is_acceptable_target() const;
    bool has_monster() const;
    uint8_t get_cost(GridFlow gf) const
    {
        return this->costs[enum2i(gf)];
    }

    uint8_t get_distance(GridFlow gf) const
    {
        return this->dists[enum2i(gf)];
    }

    bool has(TerrainCharacteristics tc) const;
    bool is_symbol(const int ch) const;
    bool is_darkened() const;
    bool is_empty() const;
    bool is_clean() const;
    bool can_drop_item() const;
    bool has_special_terrain() const;
    bool can_block_disintegration() const;
    bool can_generate_monster() const;
    void reset_costs()
    {
        this->costs.fill(0);
    }

    void reset_dists()
    {
        this->dists.fill(0);
    }

    bool has_los() const;
    bool has_los_terrain(TerrainKind tk = TerrainKind::NORMAL) const;
    TerrainDefinition &get_terrain(TerrainKind tk = TerrainKind::NORMAL);
    const TerrainDefinition &get_terrain(TerrainKind tk = TerrainKind::NORMAL) const;
    void place_closed_curtain();
    void add_info(int grid_info);
    void set_terrain_id(short terrain_id, TerrainKind tk = TerrainKind::NORMAL);
    void set_terrain_id(TerrainTag tag, TerrainKind tk = TerrainKind::NORMAL);
    void set_door_id(short terrain_id_random);
};
