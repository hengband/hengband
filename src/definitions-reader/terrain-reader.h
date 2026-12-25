/*!
 * @file terrain-reader.h
 * @brief 地形定義を読む TerrainReader の宣言
 */

#pragma once

#include "definitions-reader/definition-id-checker.h"
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <string_view>
#include <tl/expected.hpp>
#include <unordered_set>

class TerrainDefinition;

class TerrainReader {
public:
    //! 1回の地形定義の読み込み (init_json の呼び出し) ごとに所有し、登録済みのID・タグを保持する
    class Session {
        friend class TerrainReader;

    public:
        Session();
        void commit();

    private:
        DefinitionIdChecker ids;
        std::unordered_set<std::string> keys;
        tl::optional<std::string> pending_key;
    };

    static Session create_session();

    TerrainReader(const nlohmann::json &terrain_data, Session &session);
    TerrainReader(nlohmann::json &&, Session &) = delete;
    TerrainReader(const TerrainReader &) = delete;
    TerrainReader(TerrainReader &&) = delete;
    TerrainReader &operator=(const TerrainReader &) = delete;
    TerrainReader &operator=(TerrainReader &&) = delete;

    tl::expected<void, ParseErrorType> read() const;

private:
    bool grab_one_terrain_flag(TerrainDefinition &terrain, std::string_view what) const;
    tl::expected<bool, ParseErrorType> set_terrain_symbol(TerrainDefinition &terrain) const;
    tl::expected<void, ParseErrorType> set_terrain_conversion(TerrainDefinition &terrain) const;
    tl::expected<void, ParseErrorType> set_terrain_generation(TerrainDefinition &terrain) const;
    tl::expected<void, ParseErrorType> set_terrain_trap(TerrainDefinition &terrain) const;
    tl::expected<void, ParseErrorType> set_terrain_door(TerrainDefinition &terrain) const;
    tl::expected<void, ParseErrorType> set_terrain_tunnel(TerrainDefinition &terrain) const;
    tl::expected<void, ParseErrorType> set_terrain_pattern(TerrainDefinition &terrain) const;
    tl::expected<void, ParseErrorType> set_terrain_store(TerrainDefinition &terrain) const;
    tl::expected<void, ParseErrorType> set_terrain_building(TerrainDefinition &terrain) const;
    tl::expected<void, ParseErrorType> set_terrain_interactions(TerrainDefinition &terrain) const;

    const nlohmann::json &terrain_data;
    Session &session;
};
