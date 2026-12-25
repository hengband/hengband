/*!
 * @file terrain-configs.h
 * @brief プレイヤーが変えた地形の表示シンボル一覧
 */

#pragma once

#include "system/terrain/terrain-config.h"
#include "util/abstract-vector-wrapper.h"

class TerrainConfigs : public util::AbstractVectorWrapper<TerrainConfig> {
public:
    TerrainConfigs(const TerrainConfigs &) = delete;
    TerrainConfigs &operator=(const TerrainConfigs &) = delete;
    TerrainConfigs(TerrainConfigs &&) = delete;
    TerrainConfigs &operator=(TerrainConfigs &&) = delete;
    ~TerrainConfigs() override;

    static TerrainConfigs &get_instance();
    void initialize();
    void ensure(short terrain_id);
    const TerrainConfig &get_config(short terrain_id) const;
    TerrainConfig &get_config(short terrain_id);
    const std::flat_map<FeatureLighting, DisplaySymbol> &get_symbols(short terrain_id) const;
    std::flat_map<FeatureLighting, DisplaySymbol> &get_symbols(short terrain_id);
    void reset_from_definitions();

private:
    TerrainConfigs() = default;

    static TerrainConfigs instance;
    std::vector<TerrainConfig> configs;

    void validate(short terrain_id) const;

    std::vector<TerrainConfig> &get_inner_container() override
    {
        return this->configs;
    }
};
