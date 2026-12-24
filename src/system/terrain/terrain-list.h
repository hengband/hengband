/*!
 * @file terrain-list.h
 * @brief 地形定義の一覧
 */

#pragma once

#include "util/abstract-vector-wrapper.h"
#include <string_view>
#include <tl/optional.hpp>
#include <vector>

enum class TerrainTag;
class TerrainDefinition;
namespace test {
class TerrainListTestAccess;
}

class TerrainList : public util::AbstractVectorWrapper<TerrainDefinition> {
public:
    TerrainList(const TerrainList &) = delete;
    TerrainList(TerrainList &&) = delete;
    TerrainList operator=(const TerrainList &) = delete;
    TerrainList operator=(TerrainList &&) = delete;
    ~TerrainList() override;

    static TerrainList &get_instance();
    TerrainDefinition &get_terrain(short terrain_id);
    const TerrainDefinition &get_terrain(short terrain_id) const;
    TerrainDefinition &get_terrain(TerrainTag tag);
    const TerrainDefinition &get_terrain(TerrainTag tag) const;
    short get_terrain_id(TerrainTag tag) const;
    short get_terrain_id(std::string_view tag) const;
    TerrainTag select_normal_trap() const;

    void retouch();
    void emplace_tags();

private:
    friend class test::TerrainListTestAccess;

    TerrainList();

    static TerrainList instance;
    std::vector<TerrainDefinition> terrains;
    std::vector<short> tags; //!< 地形タグの値を添字とした地形ID (対応する地形の無いタグは UNASSIGNED_TERRAIN_ID)
    std::vector<TerrainTag> normal_traps;

    std::vector<TerrainDefinition> &get_inner_container() override
    {
        return this->terrains;
    }

    static constexpr short UNASSIGNED_TERRAIN_ID = -1;

    tl::optional<short> search_real_terrain(std::string_view tag) const;
    void set_terrain_id(TerrainTag tag, short terrain_id);
};
