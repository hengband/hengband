/*!
 * @file test-terrain-reader.cpp
 * @brief 地形定義の読み込みをテストする
 */

#include "definitions-reader/definitions-reader-util.h"
#include "definitions-reader/parse-error-types.h"
#include "definitions-reader/terrain-reader.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "test/definitions-reader/parse-result-helpers.h"
#include "test/definitions-reader/scoped-reader-state.h"
#include "test/scoped-vector-wrapper.h"
#include <doctest/doctest.h>
#include <initializer_list>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace {
struct TerrainStateGuard {
    TerrainReader::Session session;
    test::ScopedReaderState reader_state;
    test::ScopedVectorWrapper<TerrainList> terrains{ TerrainList::get_instance() };

    TerrainStateGuard() = default;
    TerrainStateGuard(const TerrainStateGuard &) = delete;
    TerrainStateGuard(TerrainStateGuard &&) = delete;
    TerrainStateGuard &operator=(const TerrainStateGuard &) = delete;
    TerrainStateGuard &operator=(TerrainStateGuard &&) = delete;
};

nlohmann::json make_terrain()
{
    return {
        { "id", 0 },
        { "key", "NONE" },
        { "name", { { "ja", "test terrain" }, { "en", "test terrain" } } },
        { "symbol", { { "character", "." }, { "color", "White" }, { "lit", false } } },
        { "map_priority", 7 },
        { "flags", { "LOS" } },
        { "generation", { { "changes", { { { "terrain", "FLOOR" }, { "probability", 25 } }, { { "terrain", "WALL" }, { "probability", 40 } } } } } },
    };
}

/*!
 * @brief 読込失敗時に既存地形の各解析結果が一切公開されていないことを確かめる
 */
void check_existing_terrain(const TerrainDefinition &after, const TerrainDefinition &before)
{
    CHECK_EQ(after.idx, before.idx);
    CHECK_EQ(after.tag, before.tag);
    CHECK_EQ(after.tag_enum, before.tag_enum);
    CHECK_EQ(after.name, before.name);
    CHECK_EQ(after.text, before.text);
    CHECK_EQ(after.priority, before.priority);
    CHECK_EQ(after.flags, before.flags);
    CHECK_EQ(after.mimic, before.mimic);
    CHECK_EQ(after.mimic_tag, before.mimic_tag);
    CHECK_EQ(after.destroyed, before.destroyed);
    CHECK_EQ(after.destroyed_tag, before.destroyed_tag);
    CHECK_EQ(after.door_power, before.door_power);
    CHECK_EQ(after.trap_power, before.trap_power);
    CHECK_EQ(after.tunnel_power, before.tunnel_power);
    CHECK_EQ(after.trap_type, before.trap_type);
    CHECK_EQ(after.pattern_tile_type, before.pattern_tile_type);
    CHECK_EQ(after.store_sale_type, before.store_sale_type);
    CHECK_EQ(after.building_type, before.building_type);
    CHECK_EQ(after.conversion_type, before.conversion_type);
    CHECK_EQ(after.stream_index, before.stream_index);
    CHECK_EQ(after.gold_drop, before.gold_drop);
    CHECK_EQ(after.symbol_definitions, before.symbol_definitions);
    for (int i = 0; i < MAX_FEAT_STATES; ++i) {
        CHECK_EQ(after.state[i].action, before.state[i].action);
        CHECK_EQ(after.state[i].result_tag, before.state[i].result_tag);
        CHECK_EQ(after.state[i].result, before.state[i].result);
    }
    REQUIRE_EQ(after.generation_changes.size(), before.generation_changes.size());
    for (size_t i = 0; i < before.generation_changes.size(); ++i) {
        CHECK_EQ(after.generation_changes[i].result_tag, before.generation_changes[i].result_tag);
        CHECK_EQ(after.generation_changes[i].result, before.generation_changes[i].result);
        CHECK_EQ(after.generation_changes[i].probability, before.generation_changes[i].probability);
    }
}
}

TEST_CASE("TerrainReader reads a valid terrain and replaces generation changes on reload")
{
    TerrainStateGuard guard;
    auto data = make_terrain();
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    const auto &terrain = TerrainList::get_instance().get_terrain(0);
    CHECK_EQ(terrain.idx, 0);
    CHECK_EQ(terrain.tag, "NONE");
    CHECK_EQ(terrain.name, "test terrain");
    CHECK_EQ(terrain.priority, 7);
    CHECK_UNARY(terrain.has(TerrainCharacteristics::LOS));
    REQUIRE_EQ(terrain.generation_changes.size(), 2);
    CHECK_EQ(terrain.generation_changes[0].result_tag, "FLOOR");
    CHECK_EQ(terrain.generation_changes[0].probability, 25);
    CHECK_EQ(terrain.generation_changes[1].result_tag, "WALL");
    CHECK_EQ(terrain.generation_changes[1].probability, 40);

    // 再読み込みは新しいロードセッションとして実行する。
    guard.session = {};
    data["generation"]["changes"] = { { { "terrain", "FLOOR" }, { "probability", 100 } } };
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    REQUIRE_EQ(terrain.generation_changes.size(), 1);
    CHECK_EQ(terrain.generation_changes[0].result_tag, "FLOOR");
    CHECK_EQ(terrain.generation_changes[0].probability, 100);
}

TEST_CASE("TerrainReader accepts map priority from 0 to 125 and rejects values outside")
{
    TerrainStateGuard guard;
    auto &terrains = TerrainList::get_instance();
    for (const auto priority : { 0, 125 }) {
        CAPTURE(priority);
        terrains.resize(0);
        auto data = make_terrain();
        data["map_priority"] = priority;
        guard.session = {};
        REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
        CHECK_EQ(terrains.get_terrain(0).priority, priority);
    }

    terrains.resize(0);
    auto data = make_terrain();
    data["map_priority"] = nullptr;
    guard.session = {};
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    CHECK_EQ(terrains.get_terrain(0).priority, 0);

    data = make_terrain();
    guard.session = {};
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    const auto before = terrains.get_terrain(0);
    const auto size_before = terrains.size();
    for (const auto priority : { -1, 126 }) {
        CAPTURE(priority);
        for (const auto id : { 0, 3 }) {
            CAPTURE(id);
            data["id"] = id;
            data["name"]["ja"] = "replacement";
            data["name"]["en"] = "replacement";
            data["map_priority"] = priority;
            guard.session = {};
            CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), ParseErrorType::INVALID_VALUE);
            CHECK_EQ(terrains.size(), size_before);
            check_existing_terrain(terrains.get_terrain(0), before);
        }
    }
}

TEST_CASE("TerrainReader leaves an existing terrain unchanged after a late parse error")
{
    TerrainStateGuard guard;
    auto data = make_terrain();
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    const auto before = TerrainList::get_instance().get_terrain(0);
    const auto size_before = TerrainList::get_instance().size();

    guard.session = {};
    data["key"] = "FLOOR";
    data["name"]["ja"] = "replacement";
    data["name"]["en"] = "replacement";
    data["map_priority"] = 19;
    data["generation"]["changes"] = { { { "terrain", "WALL" }, { "probability", 90 } } };
    data["interactions"] = { { "DESTROYED", 42 } };
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), ParseErrorType::TOO_FEW_ARGUMENTS);

    const auto &after = TerrainList::get_instance().get_terrain(0);
    CHECK_EQ(TerrainList::get_instance().size(), size_before);
    CHECK_EQ(after.tag, before.tag);
    CHECK_EQ(after.name, before.name);
    CHECK_EQ(after.priority, before.priority);
    CHECK_EQ(after.flags, before.flags);
    REQUIRE_EQ(after.generation_changes.size(), before.generation_changes.size());
    CHECK_EQ(after.generation_changes[0].result_tag, before.generation_changes[0].result_tag);
    CHECK_EQ(after.generation_changes[0].probability, before.generation_changes[0].probability);
}

TEST_CASE("TerrainReader accepts single-byte symbol characters")
{
    TerrainStateGuard guard;
    auto data = make_terrain();
    std::string character = ".";
    SUBCASE("visible character") {}
    SUBCASE("space")
    {
        character = " ";
    }
    data["symbol"]["character"] = character;
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    const auto &terrain = TerrainList::get_instance().get_terrain(0);
    for (int lighting = F_LIT_STANDARD; lighting < F_LIT_MAX; ++lighting) {
        CHECK_EQ(terrain.symbol_definitions.at(lighting).character, character.front());
    }
}

TEST_CASE("TerrainReader rejects invalid symbol lengths without publishing a terrain")
{
    TerrainStateGuard guard;
    auto data = make_terrain();
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    auto &terrains = TerrainList::get_instance();
    const auto before = terrains.get_terrain(0);
    const auto size_before = terrains.size();

    std::string character = "..";
    auto expected = ParseErrorType::INVALID_VALUE;
    SUBCASE("multiple ASCII characters") {}
    SUBCASE("empty string")
    {
        character.clear();
        expected = ParseErrorType::INVALID_VALUE;
    }
    SUBCASE("two-byte UTF-8 character")
    {
        character = "\xc3\xa9";
    }
    SUBCASE("four-byte UTF-8 character")
    {
        character = "\xf0\x9f\x8c\xb2";
    }
    guard.session = {};
    data["symbol"]["character"] = character;
    data["name"]["ja"] = "replacement";
    data["name"]["en"] = "replacement";
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), expected);
    CHECK_EQ(terrains.size(), size_before);
    const auto &after = terrains.get_terrain(0);
    CHECK_EQ(after.name, before.name);
    CHECK_EQ(after.tag, before.tag);
    for (int lighting = F_LIT_STANDARD; lighting < F_LIT_MAX; ++lighting) {
        CHECK_EQ(after.symbol_definitions.at(lighting), before.symbol_definitions.at(lighting));
    }

    data["id"] = size_before + 1;
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), expected);
    CHECK_EQ(terrains.size(), size_before);
    CHECK_EQ(terrains.get_terrain(0).name, before.name);
}

TEST_CASE("TerrainReader does not grow the terrain list after a failed new entry")
{
    TerrainStateGuard guard;
    auto data = make_terrain();
    const auto size_before = TerrainList::get_instance().size();
    data["id"] = size_before + 1;
    data["interactions"] = { { "DESTROYED", 42 } };
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), ParseErrorType::TOO_FEW_ARGUMENTS);
    CHECK_EQ(TerrainList::get_instance().size(), size_before);
}

/*!
 * @brief 状態遷移の枠 (MAX_FEAT_STATES) を超える相互作用は不正な値として拒否する
 */
TEST_CASE("TerrainReader reports interactions beyond the state slots as invalid values")
{
    TerrainStateGuard guard;
    auto data = make_terrain();
    const auto new_id = static_cast<int>(TerrainList::get_instance().size());
    data["id"] = new_id;
    constexpr auto slots = static_cast<size_t>(MAX_FEAT_STATES);
    const std::vector<std::string> actions = { "OPEN", "CLOSE", "BASH", "SPIKE", "DISARM", "TUNNEL", "LOS", "MOVE", "PLACE" };
    REQUIRE_EQ(actions.size(), slots + 1);
    data["interactions"] = nlohmann::json::object();
    for (size_t i = 0; i < slots; ++i) {
        data["interactions"][actions[i]] = "FLOOR";
    }
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());

    // 新しいIDにして、前の読み込みで埋まった状態を引き継がない地形で枠を超えさせる
    guard.session = {};
    data["id"] = new_id + 1;
    data["interactions"][actions.back()] = "FLOOR";
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), ParseErrorType::INVALID_VALUE);
}

/*!
 * @brief 全ヘルパーの解析エラーを伝播し、既存地形と新規IDの件数を保持する
 */
TEST_CASE("TerrainReader propagates helper errors without publishing staged terrain")
{
    TerrainStateGuard guard;
    auto &terrains = TerrainList::get_instance();
    terrains.resize(0);
    const auto original = make_terrain();
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(original, guard.session), guard.session).has_value());
    const auto before = terrains.get_terrain(0);
    const auto size_before = terrains.size();
    struct InvalidField {
        const char *path;
        nlohmann::json value;
        ParseErrorType error;
    };
    const std::vector<InvalidField> invalid_fields = {
        { "/symbol", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/symbol", false, ParseErrorType::INVALID_TYPE },
        { "/symbol/character", "", ParseErrorType::INVALID_VALUE },
        { "/symbol/character", "..", ParseErrorType::INVALID_VALUE },
        { "/symbol/color", "UNKNOWN", ParseErrorType::INVALID_FLAG },
        { "/symbol/lit", 1, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/door", false, ParseErrorType::INVALID_TYPE },
        { "/door", nlohmann::json::object(), ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/door/power", false, ParseErrorType::INVALID_TYPE },
        { "/door/power", 256, ParseErrorType::INVALID_VALUE },
        { "/tunnel", false, ParseErrorType::INVALID_TYPE },
        { "/tunnel/power", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/tunnel/power", -1, ParseErrorType::INVALID_VALUE },
        { "/trap", false, ParseErrorType::INVALID_TYPE },
        { "/trap", { { "power", 1 } }, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/trap", { { "type", "PIT" } }, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/trap", { { "type", "UNKNOWN" }, { "power", 1 } }, ParseErrorType::INVALID_FLAG },
        { "/pattern", false, ParseErrorType::INVALID_TYPE },
        { "/pattern/type", 1, ParseErrorType::INVALID_TYPE },
        { "/pattern/type", "UNKNOWN", ParseErrorType::INVALID_FLAG },
        { "/store", false, ParseErrorType::INVALID_TYPE },
        { "/store/type", 1, ParseErrorType::INVALID_TYPE },
        { "/store/type", "UNKNOWN", ParseErrorType::INVALID_FLAG },
        { "/building", false, ParseErrorType::INVALID_TYPE },
        { "/building/type", 1, ParseErrorType::INVALID_TYPE },
        { "/building/type", "UNKNOWN", ParseErrorType::INVALID_FLAG },
        { "/convert", false, ParseErrorType::INVALID_TYPE },
        { "/convert/type", 1, ParseErrorType::INVALID_TYPE },
        { "/convert/type", "UNKNOWN", ParseErrorType::INVALID_FLAG },
        { "/convert", { { "type", "STREAM" } }, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/convert", { { "type", "STREAM" }, { "stream_index", 255 } }, ParseErrorType::INVALID_VALUE },
        { "/generation", false, ParseErrorType::INVALID_TYPE },
        { "/generation/changes", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/generation/changes", false, ParseErrorType::INVALID_TYPE },
        { "/generation/changes/0", nullptr, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/generation/changes/0", false, ParseErrorType::INVALID_TYPE },
        { "/generation/changes/0/terrain", "", ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/generation/changes/0/probability", false, ParseErrorType::INVALID_TYPE },
        { "/generation/changes/0/probability", 0, ParseErrorType::INVALID_VALUE },
        { "/generation/changes/1/probability", 100, ParseErrorType::INVALID_VALUE },
        { "/interactions", false, ParseErrorType::INVALID_TYPE },
        { "/interactions/DESTROYED", 1, ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/interactions/OPEN", "", ParseErrorType::TOO_FEW_ARGUMENTS },
        { "/interactions/DROP_GOLD", "bad", ParseErrorType::INVALID_VALUE },
        { "/interactions/UNKNOWN", "FLOOR", ParseErrorType::INVALID_FLAG },
    };
    for (const auto id : { 0, 3 }) {
        CAPTURE(id);
        for (const auto &invalid : invalid_fields) {
            CAPTURE(invalid.path);
            guard.session = {};
            auto data = original;
            data["id"] = id;
            data["name"]["ja"] = "replacement";
            data["name"]["en"] = "replacement";
            data[nlohmann::json::json_pointer(invalid.path)] = invalid.value;
            CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), invalid.error);
            CHECK_EQ(terrains.size(), size_before);
            check_existing_terrain(terrains.get_terrain(0), before);
        }
    }
}

TEST_CASE("TerrainReader accepts IDs up to one below the FEAT_IDX storage maximum")
{
    TerrainStateGuard guard;
    auto &terrains = TerrainList::get_instance();
    terrains.resize(0);
    // 地形IDの上限は、IDを格納する型(FEAT_IDX)の上限−1とする。
    constexpr short max_id = 32766;
    static_assert(max_id == MAX_TERRAIN_ID);
    auto data = make_terrain();
    data["id"] = max_id;
    // 上限のIDを読むため、地形の一覧を 32,767 件に広げるのは意図どおり。
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    CHECK_EQ(terrains.size(), static_cast<size_t>(max_id) + 1);
    CHECK_EQ(terrains.get_terrain(max_id).idx, max_id);

    data["id"] = max_id + 1;
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), ParseErrorType::INVALID_VALUE);
    CHECK_EQ(terrains.size(), static_cast<size_t>(max_id) + 1);
}

/*!
 * @brief 公開境界でのヘルパーの検証順を維持する
 */
TEST_CASE("TerrainReader keeps helper validation order and error index timing")
{
    TerrainStateGuard guard;
    auto &terrains = TerrainList::get_instance();
    terrains.resize(0);
    auto data = make_terrain();
    data["id"] = 32767;
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), ParseErrorType::INVALID_VALUE);
    data["id"] = 0;
    data["key"] = "";
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), ParseErrorType::INVALID_VALUE);
    data = make_terrain();
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    const auto before = terrains.get_terrain(0);
    const auto check_invalid = [&](ParseErrorType expected) {
        guard.session = {};
        CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), expected);
        CHECK_EQ(terrains.size(), 1);
        CHECK_EQ(terrains.get_terrain(0).flags, before.flags);
        CHECK_EQ(terrains.get_terrain(0).generation_changes.size(), 2);
    };
    data["symbol"]["character"] = "";
    data["door"] = { { "power", false } };
    data["tunnel"] = nlohmann::json::object();
    check_invalid(ParseErrorType::INVALID_VALUE);
    data["symbol"]["character"] = ".";
    check_invalid(ParseErrorType::INVALID_TYPE);
    data["door"]["power"] = 0;
    check_invalid(ParseErrorType::TOO_FEW_ARGUMENTS);
    data["tunnel"]["power"] = 0;
    data["trap"] = { { "type", "UNKNOWN" }, { "power", 1 } };
    data["pattern"] = nlohmann::json::object();
    check_invalid(ParseErrorType::INVALID_FLAG);
    data["trap"]["type"] = "PIT";
    check_invalid(ParseErrorType::TOO_FEW_ARGUMENTS);
    data["pattern"]["type"] = "START";
    data["store"] = { { "type", "UNKNOWN" } };
    data["building"] = nlohmann::json::object();
    check_invalid(ParseErrorType::INVALID_FLAG);
    data["store"]["type"] = "GENERAL";
    check_invalid(ParseErrorType::TOO_FEW_ARGUMENTS);
    data["building"]["type"] = "BUILDING_00";
    data["convert"] = { { "type", "STREAM" } };
    data["generation"]["changes"][0]["probability"] = 101;
    data["interactions"] = { { "DESTROYED", 1 } };
    check_invalid(ParseErrorType::TOO_FEW_ARGUMENTS);
    data["convert"]["stream_index"] = 0;
    check_invalid(ParseErrorType::INVALID_VALUE);
    data["generation"]["changes"][0]["probability"] = 25;
    check_invalid(ParseErrorType::TOO_FEW_ARGUMENTS);
}

/*!
 * @brief 省略・null・各用途のゼロ値と上限値を正常なヘルパー結果として公開する
 */
TEST_CASE("TerrainReader sets only the flag of the given optional definition")
{
    struct Definition {
        const char *key;
        nlohmann::json value;
        TerrainCharacteristics flag;
    };
    const std::vector<Definition> definitions = {
        { "door", { { "power", 1 } }, TerrainCharacteristics::DOOR },
        { "tunnel", { { "power", 1 } }, TerrainCharacteristics::TUNNEL },
        { "pattern", { { "type", "START" } }, TerrainCharacteristics::PATTERN },
        { "store", { { "type", "GENERAL" } }, TerrainCharacteristics::STORE },
        { "building", { { "type", "BUILDING_00" } }, TerrainCharacteristics::BLDG },
    };
    TerrainStateGuard guard;
    auto &terrains = TerrainList::get_instance();
    for (const auto &definition : definitions) {
        CAPTURE(definition.key);
        guard.session = {};
        terrains.resize(0);
        auto data = make_terrain();
        data[definition.key] = definition.value;
        REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
        const auto &terrain = terrains.get_terrain(0);
        for (const auto &other : definitions) {
            CAPTURE(other.key);
            CHECK_EQ(terrain.flags.has(other.flag), (other.flag == definition.flag));
        }
    }
}

TEST_CASE("TerrainReader preserves optional helpers and successful endpoint values")
{
    TerrainStateGuard guard;
    auto &terrains = TerrainList::get_instance();
    for (const auto use_null : { false, true }) {
        CAPTURE(use_null);
        guard.session = {};
        terrains.resize(0);
        auto data = make_terrain();
        data.erase("generation");
        for (const auto *key : { "door", "tunnel", "trap", "pattern", "store", "building", "convert", "generation", "interactions" }) {
            if (use_null) {
                data[key] = nullptr;
            }
        }
        REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
        CHECK_UNARY(terrains.get_terrain(0).flags.has(TerrainCharacteristics::LOS));
        CHECK_UNARY(terrains.get_terrain(0).generation_changes.empty());
        CHECK_EQ(terrains.get_terrain(0).door_power, 0);
        CHECK_EQ(terrains.get_terrain(0).trap_type, TrapType::NOT_TRAP);
        for (const auto flag : { TerrainCharacteristics::DOOR, TerrainCharacteristics::TUNNEL, TerrainCharacteristics::PATTERN, TerrainCharacteristics::STORE, TerrainCharacteristics::BLDG }) {
            CHECK_UNARY_FALSE(terrains.get_terrain(0).flags.has(flag));
        }
    }
    for (const auto power : { 0, 255 }) {
        CAPTURE(power);
        guard.session = {};
        terrains.resize(0);
        auto data = make_terrain();
        data["door"] = { { "power", power } };
        data["tunnel"] = { { "power", power } };
        data["trap"] = { { "type", "TRAPDOOR" }, { "power", power } };
        data["pattern"] = { { "type", "START" } };
        data["store"] = { { "type", "GENERAL" } };
        data["building"] = { { "type", "BUILDING_00" } };
        data["symbol"]["lit"] = power != 0;
        const auto stream_index = power == 0 ? 0 : 254;
        data["convert"] = { { "type", "STREAM" }, { "stream_index", stream_index } };
        data["interactions"] = { { "DESTROYED", "WALL" }, { "DROP_GOLD", "1d2" }, { "OPEN", "FLOOR" } };
        REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
        const auto &terrain = terrains.get_terrain(0);
        CHECK_EQ(terrain.symbol_definitions[F_LIT_STANDARD].character, '.');
        for (const auto flag : { TerrainCharacteristics::DOOR, TerrainCharacteristics::TUNNEL, TerrainCharacteristics::PATTERN, TerrainCharacteristics::STORE, TerrainCharacteristics::BLDG }) {
            CHECK_UNARY(terrain.flags.has(flag));
        }
        CHECK_EQ(terrain.door_power, power);
        CHECK_EQ(terrain.tunnel_power, power);
        CHECK_EQ(terrain.trap_power, power);
        CHECK_EQ(terrain.trap_type, TrapType::TRAPDOOR);
        CHECK_EQ(terrain.pattern_tile_type, PatternTileType::START);
        CHECK_EQ(terrain.store_sale_type, StoreSaleType::GENERAL);
        CHECK_EQ(terrain.building_type, BuildingType::BUILDING_00);
        CHECK_EQ(terrain.conversion_type, TerrainConversionType::STREAM);
        CHECK_EQ(terrain.stream_index, stream_index);
        CHECK_EQ(terrain.destroyed_tag, "WALL");
        CHECK_EQ(terrain.gold_drop, Dice(1, 2));
        CHECK_UNARY(terrain.flags.has(TerrainCharacteristics::HAS_GOLD));
        CHECK_EQ(terrain.state[0].action, TerrainCharacteristics::OPEN);
        CHECK_EQ(terrain.state[0].result_tag, "FLOOR");
        REQUIRE_EQ(terrain.generation_changes.size(), 2);
        CHECK_EQ(terrain.generation_changes[1].probability, 40);
    }
}

TEST_CASE("TerrainReader rejects duplicate IDs and keys within one session without publication")
{
    TerrainStateGuard guard;
    auto &terrains = TerrainList::get_instance();
    terrains.resize(0);
    auto data = make_terrain();
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    data["id"] = 2;
    data["key"] = "WALL";
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    const std::vector<TerrainDefinition> before(terrains.begin(), terrains.end());

    auto expected = ParseErrorType::NON_SEQUENTIAL_RECORDS;
    SUBCASE("duplicate ID after another record")
    {
        data["id"] = 0;
        data["key"] = "FLOOR";
    }
    SUBCASE("duplicate key with a new ID")
    {
        data["id"] = 4;
        data["key"] = "NONE";
        expected = ParseErrorType::INVALID_VALUE;
    }
    SUBCASE("duplicate key with an existing unused ID")
    {
        data["id"] = 1;
        data["key"] = "NONE";
        expected = ParseErrorType::INVALID_VALUE;
    }
    data["name"]["ja"] = "replacement";
    data["name"]["en"] = "replacement";
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), expected);
    REQUIRE_EQ(terrains.size(), before.size());
    for (size_t i = 0; i < before.size(); ++i) {
        check_existing_terrain(terrains.get_terrain(static_cast<short>(i)), before[i]);
    }
}

TEST_CASE("TerrainReader accepts distinct IDs and keys in any order within a session")
{
    TerrainStateGuard guard;
    auto &terrains = TerrainList::get_instance();
    terrains.resize(0);
    auto data = make_terrain();
    data["id"] = 2;
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    data["id"] = 0;
    data["key"] = "FLOOR";
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    data["id"] = 1;
    data["key"] = "WALL";
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    CHECK_EQ(terrains.size(), 3);
    CHECK_EQ(terrains.get_terrain(0).tag, "FLOOR");
    CHECK_EQ(terrains.get_terrain(1).tag, "WALL");
    CHECK_EQ(terrains.get_terrain(2).tag, "NONE");
}

TEST_CASE("TerrainReader reloads existing IDs and keys in a new session")
{
    TerrainStateGuard guard;
    auto &terrains = TerrainList::get_instance();
    terrains.resize(0);
    auto data = make_terrain();
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
    data["name"]["ja"] = "replacement";
    data["name"]["en"] = "replacement";
    data["generation"]["changes"] = { { { "terrain", "WALL" }, { "probability", 100 } } };
    TerrainReader::Session reload_session;
    REQUIRE_UNARY(test::read_and_commit(TerrainReader(data, reload_session), reload_session).has_value());
    CHECK_EQ(terrains.size(), 1);
    const auto &terrain = terrains.get_terrain(0);
    CHECK_EQ(terrain.tag, "NONE");
    CHECK_EQ(terrain.name, "replacement");
    REQUIRE_EQ(terrain.generation_changes.size(), 1);
    CHECK_EQ(terrain.generation_changes[0].probability, 100);
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, reload_session), reload_session)), ParseErrorType::NON_SEQUENTIAL_RECORDS);
}

TEST_CASE("TerrainReader pins flag array type errors and missing values")
{
    for (const auto *path : { "/flags" }) {
        for (const auto *input : { "42", "[1]", "null", "missing", "[]" }) {
            CAPTURE(path);
            CAPTURE(input);
            TerrainStateGuard guard;
            auto data = make_terrain();
            const auto pointer = nlohmann::json::json_pointer(path);
            const std::string input_text = input;
            if (input_text == "missing") {
                data[pointer.parent_pointer()].erase(pointer.back());
            } else {
                data[pointer] = nlohmann::json::parse(input);
            }
            auto expected = ParseErrorType::NONE;
            if (input_text == "42" || input_text == "[1]") {
                expected = ParseErrorType::INVALID_TYPE;
            }
            if (input_text == "null" || input_text == "missing") {
                expected = ParseErrorType::TOO_FEW_ARGUMENTS;
            }
            CHECK_EQ(test::to_error_code(test::read_record<TerrainReader>(data)), expected);
        }
    }
}

TEST_CASE("TerrainReader preserves symbol error codes and validation precedence")
{
    TerrainStateGuard guard;
    auto session = TerrainReader::create_session();
    struct InvalidSymbol {
        const char *json;
        ParseErrorType error;
    };
    const InvalidSymbol cases[] = {
        { R"(null)", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"(42)", ParseErrorType::INVALID_TYPE },
        { R"([])", ParseErrorType::INVALID_TYPE },
        { R"(true)", ParseErrorType::INVALID_TYPE },
        { R"("bad")", ParseErrorType::INVALID_TYPE },
        { R"({"lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character": null, "color": "White", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character": 42, "color": "White", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character": true, "color": "White", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character": [], "color": "White", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character": {}, "color": "White", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color": null, "character": "!", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color": 42, "character": "!", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color": true, "character": "!", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color": [], "character": "!", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color": {}, "character": "!", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character": "!", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"color": "White", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character": "", "color": "White", "lit": false})", ParseErrorType::INVALID_VALUE },
        { R"({"character": "!!", "color": "White", "lit": false})", ParseErrorType::INVALID_VALUE },
        { R"({"character": "\u3042", "color": "White", "lit": false})", ParseErrorType::INVALID_VALUE },
        { R"({"character": "!", "color": "UNKNOWN", "lit": false})", ParseErrorType::INVALID_FLAG },
        { R"({"character": "", "color": "UNKNOWN", "lit": false})", ParseErrorType::INVALID_VALUE },
        { R"({"character": "", "color": 42, "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
        { R"({"character": "", "lit": false})", ParseErrorType::TOO_FEW_ARGUMENTS },
    };
    for (const auto &invalid : cases) {
        CAPTURE(invalid.json);
        auto data = make_terrain();
        data["symbol"] = nlohmann::json::parse(invalid.json);
        CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, session), session)), invalid.error);
    }
    auto data = make_terrain();
    data.erase("symbol");
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, session), session)), ParseErrorType::TOO_FEW_ARGUMENTS);
}

TEST_CASE("TerrainReader separates a missing record from a record of a wrong type")
{
    TerrainStateGuard guard;
    auto session = TerrainReader::create_session();
    const nlohmann::json missing;
    CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(missing, session), session)), ParseErrorType::TOO_FEW_ARGUMENTS);
    for (const auto &value : { nlohmann::json(1), nlohmann::json("terrain"), nlohmann::json::array() }) {
        CAPTURE(value);
        CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(value, session), session)), ParseErrorType::INVALID_TYPE);
    }
}

TEST_CASE("TerrainReader checks lit type before symbol length and color")
{
    TerrainStateGuard guard;
    for (const auto *invalid_lit : { "null", "1", "[]", "{}", "\"bad\"" }) {
        CAPTURE(invalid_lit);
        auto data = make_terrain();
        data["symbol"]["character"] = "";
        data["symbol"]["color"] = "UNKNOWN";
        data["symbol"]["lit"] = nlohmann::json::parse(invalid_lit);
        CHECK_EQ(test::to_error_code(test::read_record<TerrainReader>(data)), ParseErrorType::TOO_FEW_ARGUMENTS);
    }
    auto data = make_terrain();
    data["symbol"].erase("lit");
    CHECK_EQ(test::to_error_code(test::read_record<TerrainReader>(data)), ParseErrorType::TOO_FEW_ARGUMENTS);
}

TEST_CASE("TerrainReader rejects unusable gold dice and preserves valid dice")
{
    for (const auto *dice : { "0d0", "0d1", "1d0", "-1d2", "1d-2", "1d1", "2d6" }) {
        CAPTURE(dice);
        TerrainStateGuard guard;
        auto &terrains = TerrainList::get_instance();
        terrains.resize(0);
        const auto original = make_terrain();
        REQUIRE_UNARY(test::read_and_commit(TerrainReader(original, guard.session), guard.session).has_value());
        const auto before = terrains.get_terrain(0);
        guard.session = {};
        auto data = original;
        data["interactions"] = { { "DROP_GOLD", dice } };
        const auto parsed = Dice::parse(dice);
        const auto accepted = parsed.is_valid();
        const auto result = test::read_and_commit(TerrainReader(data, guard.session), guard.session);
        CHECK_EQ(test::to_error_code(result), (accepted ? ParseErrorType::NONE : ParseErrorType::INVALID_VALUE));
        REQUIRE_EQ(terrains.size(), 1);
        if (accepted) {
            CHECK_EQ(terrains.get_terrain(0).gold_drop, parsed);
            CHECK_UNARY(terrains.get_terrain(0).flags.has(TerrainCharacteristics::HAS_GOLD));
        } else {
            check_existing_terrain(terrains.get_terrain(0), before);
            CHECK_EQ(terrains.get_terrain(0).gold_drop, before.gold_drop);
            data["id"] = 3;
            CHECK_EQ(test::to_error_code(test::read_and_commit(TerrainReader(data, guard.session), guard.session)), ParseErrorType::INVALID_VALUE);
            CHECK_EQ(terrains.size(), 1);
            data["id"] = 0;
            data["interactions"]["DROP_GOLD"] = "1d1";
            CHECK_UNARY(test::read_and_commit(TerrainReader(data, guard.session), guard.session).has_value());
        }
    }
}

TEST_CASE("TerrainReader reports non-string type tokens as invalid types")
{
    TerrainStateGuard guard;
    TerrainList::get_instance().resize(0);
    for (const auto *field : { "convert", "trap", "pattern", "store", "building" }) {
        for (const auto &value : { nlohmann::json(1), nlohmann::json(true), nlohmann::json::array(), nlohmann::json::object() }) {
            CAPTURE(field);
            auto data = make_terrain();
            data[field] = { { "type", value }, { "power", 1 } };
            guard.session = {};
            CHECK_EQ(test::to_error_code(TerrainReader(data, guard.session).read()), ParseErrorType::INVALID_TYPE);
            CHECK_UNARY(TerrainList::get_instance().empty());
        }
    }
}
