/*!
 * @file test-quest-reader.cpp
 * @brief 固定クエスト JSONC 読み込みのテスト
 */

#include "artifact/fixed-art-types.h"
#include "definitions-reader/definitions-reader-util.h"
#include "definitions-reader/parse-error-types.h"
#include "definitions-reader/quest-reader.h"
#include "definitions-reader/random-grid-effect-types.h"
#include "definitions-reader/town-preferences-reader.h"
#include "floor/floor-base-definitions.h"
#include "io/files-util.h"
#include "system/dungeon/quest-definition.h"
#include "system/dungeon/quest-fixed-map.h"
#include "system/enums/dungeon/dungeon-id.h"
#include "system/enums/terrain/terrain-tag.h"
#include "system/grid-type-definition.h"
#include "system/terrain/terrain-definition.h"
#include "system/terrain/terrain-list.h"
#include "test/definitions-reader/dungeon-grid-checks.h"
#include "test/definitions-reader/parse-result-helpers.h"
#include "test/definitions-reader/scoped-reader-state.h"
#include "test/scoped-restore.h"
#include "test/scoped-vector-wrapper.h"
#include "test/system/quest-list-test-access.h"
#include "test/system/terrain-list-test-access.h"
#include "test/temporary-json-files.h"
#include "util/enum-converter.h"
#include <cstdint>
#include <doctest/doctest.h>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

void check_same_legend_cell(const QuestLegendCell &actual, const QuestLegendCell &expected)
{
    test::check_same_grid(actual.grid, expected.grid);
    CHECK_EQ(actual.object_is_quest_reward, expected.object_is_quest_reward);
    CHECK_EQ(actual.artifact_is_quest_reward, expected.artifact_is_quest_reward);
}

/*!
 * @brief 説明文を1つだけ持つ最小限のクエスト定義を作る
 * @param line 説明文の行 (日本語・英語の両方に使う)
 */
nlohmann::json make_quest_with_description(const std::string &line)
{
    return {
        { "name", { { "ja", "Test" }, { "en", "Test" } } },
        { "definition", { { "type", "KILL_ALL" }, { "level", 5 } } },
        { "descriptions", { { { "text", { { "ja", { line } }, { "en", { line } } } } } } },
    };
}

nlohmann::json make_legend_integer_cell(const std::string &path, const nlohmann::json &value)
{
    auto cell = nlohmann::json::object();
    cell[nlohmann::json::json_pointer(path)] = value;
    if (path.ends_with("/oodLevel") || path.ends_with("/id")) {
        cell[path.substr(1, path.find('/', 1) - 1)]["random"] = true;
    }
    return cell;
}

const std::vector<std::string> QUEST_INTEGER_PATHS = {
    "/definition/level",
    "/definition/numMon",
    "/definition/maxNum",
    "/definition/dungeon",
    "/definition/monster",
    "/definition/reward/artifact",
    "/definition/reward/artifacts/1",
    "/start/y",
    "/start/x",
    "/startVariants/1/y",
    "/startVariants/1/x",
    "/startVariants/1/leavingQuest",
};

/*!
 * @brief 整数の項目ごとに QuestReader が受け付ける範囲を返す
 */
std::pair<int64_t, int64_t> get_quest_integer_range(const std::string &path)
{
    if (path == "/definition/level") {
        return { 0, MAX_DEPTH - 1 };
    }
    if (path == "/definition/maxNum") {
        return { 0, std::numeric_limits<int16_t>::max() };
    }
    // 対象モンスターと報酬のアーティファクトは、それぞれのIDの型の上限−1までとする (0 は指定なし)。
    if (path == "/definition/monster") {
        return { 0, MAX_MONRACE_ID };
    }
    if (path.starts_with("/definition/reward/")) {
        return { 0, MAX_FIXED_ARTIFACT_ID };
    }
    // ダンジョンIDは DungeonId の範囲、離脱するクエストのIDは QuestId の型の上限−1までとする。
    if (path == "/definition/dungeon") {
        return { 0, enum2i(DungeonId::MAX) - 1 };
    }
    if (path.ends_with("/leavingQuest")) {
        return { 0, MAX_QUEST_ID };
    }
    return { std::numeric_limits<int>::min(), std::numeric_limits<int>::max() };
}

nlohmann::json make_quest_with_integer(const std::string &path, const nlohmann::json &value)
{
    auto data = make_quest_with_description("New description");
    if (path.starts_with("/start")) {
        data["map"] = { ".....", ".....", ".....", ".....", "....." };
    }
    if (path.starts_with("/definition/reward/artifacts/")) {
        data["definition"]["reward"]["artifacts"] = { 1, 2 };
    } else if (path.starts_with("/startVariants/")) {
        data["startVariants"] = { { { "y", 0 }, { "x", 0 } }, { { "y", 1 }, { "x", 2 } } };
    } else if (path.starts_with("/start/")) {
        data["start"] = { { "y", 1 }, { "x", 2 } };
    }
    data[nlohmann::json::json_pointer(path)] = value;
    return data;
}

int get_quest_integer(const QuestFixedMap &fixed_map, const std::string &path)
{
    if (path == "/definition/level") {
        return fixed_map.metadata.level;
    }
    if (path == "/definition/numMon") {
        return fixed_map.metadata.num_mon;
    }
    if (path == "/definition/maxNum") {
        return fixed_map.metadata.max_num;
    }
    if (path == "/definition/dungeon") {
        return fixed_map.metadata.dungeon;
    }
    if (path == "/definition/monster") {
        return fixed_map.metadata.r_idx;
    }
    if (path == "/definition/reward/artifact") {
        return fixed_map.metadata.reward_artifact;
    }
    if (path == "/definition/reward/artifacts/1") {
        return fixed_map.reward_artifact_candidates.at(1);
    }
    const auto &start = fixed_map.starts.at(path.starts_with("/startVariants/") ? 1 : 0);
    if (path.ends_with("/leavingQuest")) {
        return start.leaving_quest.value();
    }
    return path.ends_with("/y") ? start.y : start.x;
}

/*!
 * @brief 読み込み失敗時に保持されるべき既存の出力を用意する
 */
void set_existing_output(QuestType &quest, QuestFixedMap &fixed_map)
{
    quest.name = "Previous quest";
    quest.status = QuestStatusType::TAKEN;
    quest.type = QuestKindType::KILL_NUMBER;
    quest.cur_num = 3;
    quest.level = 99;
    fixed_map.metadata.present = false;
    fixed_map.metadata.type = 3;
    fixed_map.metadata.level = 90;
    fixed_map.metadata.num_mon = 4;
    fixed_map.metadata.max_num = 9;
    fixed_map.metadata.r_idx = 12;
    fixed_map.metadata.dungeon = 7;
    fixed_map.metadata.flags = QUEST_FLAG_ONCE;
    fixed_map.metadata.reward_artifact = 14;
    fixed_map.legend['?'].grid.special = 42;
    fixed_map.maps = { { "previous map" } };
    QuestDescriptionBlock description;
    description.status_equals = QuestStatusType::TAKEN;
    description.lines_ja = { "Previous description ja" };
    description.lines_en = { "Previous description en" };
    fixed_map.descriptions.push_back(std::move(description));
    QuestStartPosition start;
    start.leaving_quest = 77;
    start.y = 5;
    start.x = 4;
    fixed_map.starts.push_back(start);
    fixed_map.reward_artifact_candidates = { 41, 42 };
}

/*!
 * @brief 読み込みエラーが名前・メタデータ・各コレクションを変更していないことを検証する
 */
void check_existing_output(const QuestType &quest, const QuestFixedMap &fixed_map)
{
    CHECK_EQ(quest.name, "Previous quest");
    CHECK_EQ(quest.status, QuestStatusType::TAKEN);
    CHECK_EQ(quest.type, QuestKindType::KILL_NUMBER);
    CHECK_EQ(quest.cur_num, 3);
    CHECK_EQ(quest.level, 99);
    CHECK_UNARY_FALSE(fixed_map.metadata.present);
    CHECK_EQ(fixed_map.metadata.type, 3);
    CHECK_EQ(fixed_map.metadata.level, 90);
    CHECK_EQ(fixed_map.metadata.num_mon, 4);
    CHECK_EQ(fixed_map.metadata.max_num, 9);
    CHECK_EQ(fixed_map.metadata.r_idx, 12);
    CHECK_EQ(fixed_map.metadata.dungeon, 7);
    CHECK_EQ(fixed_map.metadata.flags, QUEST_FLAG_ONCE);
    CHECK_EQ(fixed_map.metadata.reward_artifact, 14);
    REQUIRE_EQ(fixed_map.legend.size(), 1);
    CHECK_EQ(fixed_map.legend.at('?').grid.special, 42);
    CHECK_EQ(fixed_map.maps, std::vector<std::vector<std::string>>{ { "previous map" } });
    REQUIRE_EQ(fixed_map.descriptions.size(), 1);
    CHECK_EQ(fixed_map.descriptions[0].status_equals, QuestStatusType::TAKEN);
    CHECK_EQ(fixed_map.descriptions[0].lines_ja, std::vector<std::string>{ "Previous description ja" });
    CHECK_EQ(fixed_map.descriptions[0].lines_en, std::vector<std::string>{ "Previous description en" });
    REQUIRE_EQ(fixed_map.starts.size(), 1);
    CHECK_EQ(fixed_map.starts[0].leaving_quest, 77);
    CHECK_EQ(fixed_map.starts[0].y, 5);
    CHECK_EQ(fixed_map.starts[0].x, 4);
    CHECK_EQ(fixed_map.reward_artifact_candidates, (std::vector<int>{ 41, 42 }));
}
}

TEST_CASE("Quest legend deferred parsing keeps unresolved tags with an empty terrain list")
{
    const test::ScopedReaderState reader_state;
    test::ScopedVectorWrapper<TerrainList> terrain_state(TerrainList::get_instance());
    // NONEの初期化もID解決を通らないことを、通常では使えない値への対応で確認する。
    const test::TerrainListTestAccess none_tag(TerrainTag::NONE, 73);
    REQUIRE_UNARY(TerrainList::get_instance().empty());
    const std::vector<nlohmann::json> inputs = {
        nlohmann::json::object(),
        { { "terrain", nullptr }, { "trap", nullptr } },
        { { "terrain", "NONE" }, { "trap", "NONE" } },
        { { "terrain", "UNKNOWN_TERRAIN" }, { "trap", "UNKNOWN_TRAP" } },
        { { "terrain", "*" }, { "trap", { { "random", true } } } },
        { { "terrain", "" }, { "trap", "*" } },
        { { "trap", { { "random", false } } } },
    };
    const std::vector<std::string> terrain_tags = { "NONE", "NONE", "NONE", "UNKNOWN_TERRAIN", "*", "", "NONE" };
    const std::vector<std::string> trap_tags = { "NONE", "NONE", "NONE", "UNKNOWN_TRAP", "*", "*", "NONE" };
    DeferredQuestLegendCell parsed;
    for (size_t i = 0; i < inputs.size(); ++i) {
        CAPTURE(i);
        REQUIRE_UNARY(parse_quest_legend_cell_deferred(inputs[i], parsed).has_value());
        CHECK_EQ(parsed.terrain_tag, terrain_tags[i]);
        CHECK_EQ(parsed.trap_tag, trap_tags[i]);
        check_same_legend_cell(parsed.cell, QuestLegendCell{});
    }
}

TEST_CASE("Quest legend deferred parsing preserves common values and random bits")
{
    const test::ScopedReaderState reader_state;
    const test::TerrainListTestAccess none_tag(TerrainTag::NONE, 73);
    const std::vector<nlohmann::json> inputs = {
        { { "monster", -12 }, { "ego", 255 }, { "artifact", -14 } },
        { { "monster", { { "cloneOf", 12 } } }, { "artifact", { { "questReward", true } } } },
        { { "monster", { { "random", true }, { "oodLevel", -2 }, { "cloneOf", 99 } } },
            { "object", { { "random", true }, { "oodLevel", 3 }, { "questReward", true } } },
            { "ego", { { "random", true } } },
            { "artifact", { { "random", true }, { "id", 5 }, { "questReward", true } } } },
        { { "monster", { { "random", false } } }, { "object", nullptr }, { "ego", { { "random", true } } }, { "artifact", nullptr } },
    };
    for (auto data : inputs) {
        data["terrain"] = "*";
        data["trap"] = { { "random", true } };
        data["caveInfo"] = { "MARK", "GLOW", "NO_TELEPORT_DEST", "ROOM", "LITE", "MARK" };
        data["special"] = -32768;
        CAPTURE(data.dump());
        QuestLegendCell immediate;
        DeferredQuestLegendCell deferred;
        REQUIRE_UNARY(parse_quest_legend_cell(data, immediate).has_value());
        REQUIRE_UNARY(parse_quest_legend_cell_deferred(data, deferred).has_value());
        CHECK_EQ(deferred.terrain_tag, "*");
        CHECK_EQ(deferred.trap_tag, "*");
        CHECK_EQ(immediate.grid.feature, 73);
        CHECK_EQ(immediate.grid.trap, 73);
        CHECK_EQ((immediate.grid.random & (RANDOM_FEATURE | RANDOM_TRAP)), (RANDOM_FEATURE | RANDOM_TRAP));
        immediate.grid.feature = 0;
        immediate.grid.trap = 0;
        immediate.grid.random &= ~(RANDOM_FEATURE | RANDOM_TRAP);
        check_same_legend_cell(deferred.cell, immediate);
        CHECK_EQ(deferred.cell.grid.cave_info, (CAVE_MARK | CAVE_GLOW | CAVE_NO_TELEPORT_DEST | CAVE_ROOM | CAVE_LITE));
        CHECK_EQ(deferred.cell.grid.special, -32768);
        if (data["monster"].is_object() && data["monster"].value("random", false)) {
            CHECK_EQ(deferred.cell.grid.random, (RANDOM_MONSTER | RANDOM_OBJECT | RANDOM_EGO | RANDOM_ARTIFACT));
            CHECK_EQ(deferred.cell.grid.monster, -2);
            CHECK_EQ(deferred.cell.grid.object, 3);
            CHECK_EQ(deferred.cell.grid.ego, EgoType::NONE);
            CHECK_EQ(enum2i(deferred.cell.grid.artifact), 5);
        }
    }
}

TEST_CASE("Quest legend deferred parsing preserves output and shared error codes on failure")
{
    const test::ScopedReaderState reader_state;
    const test::TerrainListTestAccess none_tag(TerrainTag::NONE, 0);
    DeferredQuestLegendCell previous;
    previous.terrain_tag = "PREVIOUS_TERRAIN";
    previous.trap_tag = "PREVIOUS_TRAP";
    previous.cell.grid = { 1, 2, 3, static_cast<EgoType>(4), static_cast<FixedArtifactId>(5), 6, 7, 8, 9 };
    previous.cell.object_is_quest_reward = true;
    previous.cell.artifact_is_quest_reward = true;
    std::vector<nlohmann::json> inputs = {
        nullptr,
        1,
        nlohmann::json::array(),
        { { "caveInfo", 1 } },
        { { "caveInfo", { 1 } } },
        { { "caveInfo", { "UNKNOWN" } } },
        { { "terrain", 1 } },
        { { "trap", 1 } },
        { { "trap", { { "random", "true" } } } },
    };
    for (const auto *path : { "/monster", "/monster/cloneOf", "/monster/oodLevel", "/object", "/object/oodLevel", "/ego", "/artifact", "/artifact/id", "/special" }) {
        for (const auto &value : std::vector<nlohmann::json>{ "bad", 1.5, true, 65536 }) {
            inputs.push_back(make_legend_integer_cell(path, value));
        }
    }
    for (const auto *field : { "monster", "object", "ego", "artifact" }) {
        inputs.push_back({ { field, { { "random", "true" } } } });
    }
    for (const auto *field : { "object", "artifact" }) {
        inputs.push_back({ { field, { { "questReward", "true" } } } });
    }
    for (auto data : inputs) {
        if (data.is_object()) {
            // 後段で失敗する場合も、途中で解析したタグを公開しない。
            if (!data.contains("terrain")) {
                data["terrain"] = "*";
            }
            if (!data.contains("trap")) {
                data["trap"] = { { "random", true } };
            }
        }
        CAPTURE(data.dump());
        auto deferred = previous;
        QuestLegendCell immediate;
        const auto expected = parse_quest_legend_cell(data, immediate);
        REQUIRE_UNARY_FALSE(expected.has_value());
        const auto actual = parse_quest_legend_cell_deferred(data, deferred);
        REQUIRE_UNARY_FALSE(actual.has_value());
        CHECK_EQ(actual.error(), expected.error());
        CHECK_EQ(deferred.terrain_tag, previous.terrain_tag);
        CHECK_EQ(deferred.trap_tag, previous.trap_tag);
        check_same_legend_cell(deferred.cell, previous.cell);
    }
}

/*!
 * @brief caveInfo の誤りの種類ごとに解析エラーの種類を確かめる
 * @details 配列でない値と文字列でない要素（null を含む）は INVALID_TYPE、未知の名前は INVALID_FLAG になる。
 */
TEST_CASE("Quest legend caveInfo reports type errors and unknown flags")
{
    const test::ScopedReaderState reader_state;
    struct InvalidCaveInfo {
        const char *json;
        ParseErrorType error;
    };
    const InvalidCaveInfo cases[] = {
        { R"(1)", ParseErrorType::INVALID_TYPE },
        { R"("MARK")", ParseErrorType::INVALID_TYPE },
        { R"({})", ParseErrorType::INVALID_TYPE },
        { R"([null])", ParseErrorType::INVALID_TYPE },
        { R"([1])", ParseErrorType::INVALID_TYPE },
        { R"([true])", ParseErrorType::INVALID_TYPE },
        { R"(["MARK",[]])", ParseErrorType::INVALID_TYPE },
        { R"(["UNKNOWN"])", ParseErrorType::INVALID_FLAG },
        { R"(["MARK","mark"])", ParseErrorType::INVALID_FLAG },
        { R"([""])", ParseErrorType::INVALID_FLAG },
    };
    for (const auto &invalid : cases) {
        CAPTURE(invalid.json);
        nlohmann::json data = nlohmann::json::object();
        data["caveInfo"] = nlohmann::json::parse(invalid.json);
        QuestLegendCell cell;
        const auto result = parse_quest_legend_cell(data, cell);
        REQUIRE_UNARY_FALSE(result.has_value());
        CHECK_EQ(result.error(), invalid.error);
    }
}

TEST_CASE("Quest legend immediate callers retain terrain resolution and undefined tag errors")
{
    const test::ScopedReaderState reader_state;
    test::ScopedVectorWrapper<TerrainList> terrain_state(TerrainList::get_instance());
    auto &terrains = TerrainList::get_instance();
    terrains.resize(4);
    terrains.get_terrain(1).tag = "NONE";
    terrains.get_terrain(2).tag = "FLOOR";
    terrains.get_terrain(3).tag = "TRAP";
    test::QuestListTestAccess quests;
    const test::TerrainListTestAccess none_tag(TerrainTag::NONE, 1);
    test::TemporaryJsonFiles files;
    const auto restore_path = test::scoped_restore(ANGBAND_DIR_EDIT);
    ANGBAND_DIR_EDIT = files.directory;
    const std::vector<nlohmann::json> inputs = {
        { { "terrain", "FLOOR" }, { "trap", "TRAP" } },
        { { "terrain", "*" }, { "trap", { { "random", true } } } },
        { { "terrain", "NONE" } },
        { { "terrain", "UNDEFINED" } },
        { { "terrain", "FLOOR" }, { "trap", "UNDEFINED" } },
    };
    for (auto cell : inputs) {
        cell["caveInfo"] = { "MARK", "GLOW" };
        cell["special"] = 17;
        CAPTURE(cell.dump());
        const nlohmann::json legend = { { ".", cell } };
        auto data = make_quest_with_description("Test");
        data["legend"] = legend;
        QuestType quest;
        QuestFixedMap fixed_map;
        const auto quest_result = QuestReader(data, quest, fixed_map).read();
        files.write("QuestPreferences.jsonc", { { "legend", legend } });
        TownPreferencesLegend town_legend;
        const nlohmann::json town_data = { { "version", 1 }, { "legend", legend } };
        const auto town_result = TownPreferencesReader(town_data).read(town_legend, parse_quest_legend_cell);
        if (cell["terrain"] == "UNDEFINED" || cell.value("trap", nlohmann::json()) == "UNDEFINED") {
            CHECK_EQ(test::to_error_code(quest_result), ParseErrorType::UNDEFINED_TERRAIN_TAG);
            CHECK_EQ(test::to_error_code(town_result), ParseErrorType::UNDEFINED_TERRAIN_TAG);
            CHECK_THROWS_AS(quests.load_base_legend(), std::runtime_error);
            continue;
        }
        REQUIRE_UNARY(quest_result.has_value());
        REQUIRE_UNARY(town_result.has_value());
        REQUIRE_NOTHROW(quests.load_base_legend());
        const auto &parsed = fixed_map.legend.at('.');
        check_same_legend_cell(QuestFixedMapList::get_instance().get_base_legend().at('.'), parsed);
        REQUIRE_EQ(town_legend.size(), 1);
        QuestLegendCell town_cell;
        town_cell.grid = town_legend.front().second;
        check_same_legend_cell(town_cell, parsed);
        CHECK_EQ(parsed.grid.feature, (cell["terrain"] == "FLOOR" ? 2 : 1));
        CHECK_EQ(parsed.grid.trap, (cell.value("trap", nlohmann::json()) == "TRAP" ? 3 : 1));
        CHECK_EQ(parsed.grid.random, (cell["terrain"] == "*" ? (RANDOM_FEATURE | RANDOM_TRAP) : RANDOM_NONE));
        CHECK_EQ(parsed.grid.cave_info, (CAVE_MARK | CAVE_GLOW));
        CHECK_EQ(parsed.grid.special, 17);
    }
}

TEST_CASE("QuestReader reads description lines")
{
    const auto data = make_quest_with_description("Kill them all.");
    QuestType quest;
    QuestFixedMap fixed_map;
    REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
    REQUIRE_EQ(fixed_map.descriptions.size(), 1);
    CHECK_EQ(fixed_map.descriptions[0].lines_ja, std::vector<std::string>{ "Kill them all." });
    CHECK_EQ(fixed_map.descriptions[0].lines_en, std::vector<std::string>{ "Kill them all." });
}

TEST_CASE("QuestReader metadata reward and start integers retain representable boundaries")
{
    for (const auto &path : QUEST_INTEGER_PATHS) {
        const auto [minimum, maximum] = get_quest_integer_range(path);
        const std::vector<nlohmann::json> values = path.starts_with("/start") && !path.ends_with("/leavingQuest")
                                                       ? std::vector<nlohmann::json>{ 0, 4 }
                                                       : std::vector<nlohmann::json>{ minimum, 0, maximum, static_cast<uint64_t>(maximum) };
        for (const auto &value : values) {
            CAPTURE(path);
            CAPTURE(value);
            const auto data = make_quest_with_integer(path, value);
            QuestType quest;
            QuestFixedMap fixed_map;
            REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
            CHECK_EQ(get_quest_integer(fixed_map, path), value.get<int>());
        }
    }
}

TEST_CASE("QuestReader rejects metadata reward and start integer overflow without publishing output")
{
    for (const auto &path : QUEST_INTEGER_PATHS) {
        const auto [minimum, maximum] = get_quest_integer_range(path);
        const std::vector<nlohmann::json> values = {
            minimum - 1,
            maximum + 1,
            static_cast<uint64_t>(maximum + 1),
            std::numeric_limits<int64_t>::min(),
            std::numeric_limits<int64_t>::max(),
            nlohmann::json::parse("18446744073709551615"),
            nlohmann::json::parse("4294967297"),
        };
        for (const auto &value : values) {
            CAPTURE(path);
            CAPTURE(value);
            const auto data = make_quest_with_integer(path, value);
            QuestType quest;
            QuestFixedMap fixed_map;
            set_existing_output(quest, fixed_map);
            CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_VALUE);
            check_existing_output(quest, fixed_map);
        }
    }
}

/*!
 * @brief 整数の項目は null を省略として扱い、整数でない値（5.0 などの整数でない数を含む）を解析エラーにする
 * @details 報酬や開始位置の分岐の項目も、整数でない値を黙って無視しない。
 */
TEST_CASE("QuestReader metadata reward and start integers reject non-integer values")
{
    for (const auto &path : QUEST_INTEGER_PATHS) {
        // 報酬の候補の配列の要素は省略できないため、null も不足として拒否する。
        const auto required = path == "/definition/level" || path == "/definition/reward/artifacts/1" ||
                              (path.starts_with("/start") && !path.ends_with("/leavingQuest"));
        const std::vector<nlohmann::json> values = { nullptr, "ignored", 1.5, 5.0, true, nlohmann::json::array(), nlohmann::json::object() };
        for (const auto &value : values) {
            CAPTURE(path);
            CAPTURE(value);
            const auto data = make_quest_with_integer(path, value);
            QuestType quest;
            QuestFixedMap fixed_map;
            set_existing_output(quest, fixed_map);
            const auto expected_error = !value.is_null() ? ParseErrorType::INVALID_TYPE
                                        : required       ? ParseErrorType::TOO_FEW_ARGUMENTS
                                                         : ParseErrorType::NONE;
            REQUIRE_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), expected_error);
            if (expected_error != ParseErrorType::NONE) {
                check_existing_output(quest, fixed_map);
            } else if (path.ends_with("/leavingQuest")) {
                CHECK_UNARY_FALSE(fixed_map.starts.at(1).leaving_quest);
            } else {
                CHECK_EQ(get_quest_integer(fixed_map, path), 0);
            }
        }
    }
}

/*!
 * @brief 報酬がオブジェクトでない値なら、報酬無しとして黙って成功せず解析エラーにする
 * @details null（省略）と空のオブジェクトは、これまでどおり報酬無しとして受け付ける。
 */
TEST_CASE("QuestReader rejects non-object rewards")
{
    const std::vector<nlohmann::json> invalid_rewards = { 5, "x", 5.0, true, nlohmann::json::array() };
    for (const auto &reward : invalid_rewards) {
        CAPTURE(reward);
        auto data = make_quest_with_description("New description");
        data["definition"]["reward"] = reward;
        QuestType quest;
        QuestFixedMap fixed_map;
        set_existing_output(quest, fixed_map);
        REQUIRE_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
        check_existing_output(quest, fixed_map);
    }

    const std::vector<nlohmann::json> empty_rewards = { nullptr, nlohmann::json::object() };
    for (const auto &reward : empty_rewards) {
        CAPTURE(reward);
        auto data = make_quest_with_description("New description");
        data["definition"]["reward"] = reward;
        QuestType quest;
        QuestFixedMap fixed_map;
        REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
        CHECK_EQ(fixed_map.metadata.reward_artifact, 0);
        CHECK_UNARY(fixed_map.reward_artifact_candidates.empty());
    }
}

TEST_CASE("QuestReader separates a missing definition from a definition of a wrong type")
{
    const auto read_with = [](const nlohmann::json &definition) {
        auto data = make_quest_with_description("New description");
        data["definition"] = definition;
        QuestType quest;
        QuestFixedMap fixed_map;
        set_existing_output(quest, fixed_map);
        const auto error = test::to_error_code(QuestReader(data, quest, fixed_map).read());
        check_existing_output(quest, fixed_map);
        return error;
    };
    CHECK_EQ(read_with(nullptr), ParseErrorType::TOO_FEW_ARGUMENTS);
    for (const auto &value : { nlohmann::json(1), nlohmann::json("text"), nlohmann::json(true), nlohmann::json::array() }) {
        CAPTURE(value);
        CHECK_EQ(read_with(value), ParseErrorType::INVALID_TYPE);
    }
}

TEST_CASE("QuestReader separates a missing record from a record of a wrong type")
{
    const auto read_with = [](const nlohmann::json &data) {
        QuestType quest;
        QuestFixedMap fixed_map;
        set_existing_output(quest, fixed_map);
        const auto error = test::to_error_code(QuestReader(data, quest, fixed_map).read());
        check_existing_output(quest, fixed_map);
        return error;
    };
    CHECK_EQ(read_with(nlohmann::json(nullptr)), ParseErrorType::TOO_FEW_ARGUMENTS);
    for (const auto &value : { nlohmann::json(1), nlohmann::json("text"), nlohmann::json::array() }) {
        CAPTURE(value);
        CHECK_EQ(read_with(value), ParseErrorType::INVALID_TYPE);
    }
}

TEST_CASE("QuestReader start retains precedence over unused start variants")
{
    auto data = make_quest_with_integer("/startVariants/1/leavingQuest", nlohmann::json::parse("18446744073709551615"));
    data["startVariants"][1]["x"] = nlohmann::json::parse("4294967297");
    data["start"] = { { "y", 3 }, { "x", 4 } };
    QuestType quest;
    QuestFixedMap fixed_map;
    REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
    REQUIRE_EQ(fixed_map.starts.size(), 1);
    CHECK_EQ(fixed_map.starts[0].y, 3);
    CHECK_EQ(fixed_map.starts[0].x, 4);
    CHECK_UNARY_FALSE(fixed_map.starts[0].leaving_quest);
}

TEST_CASE("QuestReader preserves previous output on parse errors at every stage")
{
    auto data = make_quest_with_description("New description");
    data["definition"]["flags"] = { "SILENT" };
    data["definition"]["reward"]["artifacts"] = { 1, 2 };
    data["map"] = { "..." };
    data["start"] = { { "y", 0 }, { "x", 0 } };
    auto expected_error = ParseErrorType::INVALID_TYPE;
    SUBCASE("Invalid root")
    {
        data = nlohmann::json::array();
    }
    SUBCASE("Invalid name")
    {
        data["name"] = 1;
    }
    SUBCASE("Invalid metadata after name")
    {
        data["definition"]["level"] = "wrong type";
    }
    SUBCASE("Invalid descriptions after metadata")
    {
        data["descriptions"] = nlohmann::json::object();
    }
    SUBCASE("Invalid legend after descriptions")
    {
        data["legend"] = { { "too long", nlohmann::json::object() } };
        expected_error = ParseErrorType::INVALID_VALUE;
    }
    SUBCASE("Invalid map after legend")
    {
        data["map"] = nlohmann::json::object();
    }
    SUBCASE("Invalid start after map")
    {
        data["start"].erase("x");
        expected_error = ParseErrorType::TOO_FEW_ARGUMENTS;
    }
    SUBCASE("Invalid later map variant")
    {
        data.erase("map");
        data["mapVariants"] = { { "..." }, nlohmann::json::object() };
    }
    SUBCASE("Invalid later start variant")
    {
        data.erase("start");
        data["startVariants"] = { { { "y", 0 }, { "x", 0 } }, { { "y", 1 } } };
        expected_error = ParseErrorType::TOO_FEW_ARGUMENTS;
    }
    QuestType quest;
    QuestFixedMap fixed_map;
    set_existing_output(quest, fixed_map);
    CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), expected_error);
    check_existing_output(quest, fixed_map);
}

/*!
 * @brief 複数の段階に誤りがあるとき、名前・定義・説明・凡例・マップ・開始位置の順で最初の段階のエラーを返す
 * @details 隣り合う段階で異なるエラーコードになる誤りを選び、1段ずつ直して順序の入れ替わりを検出する。
 */
TEST_CASE("QuestReader reports the first failing stage in declaration order")
{
    auto data = make_quest_with_description("New description");
    const auto name = data["name"];
    data.erase("name");
    data["definition"]["type"] = "UNKNOWN";
    const auto descriptions = data["descriptions"];
    data["descriptions"] = 5;
    data["legend"] = { { "##", nlohmann::json::object() } };
    data["map"] = 5;
    data["start"] = { { "y", 99 }, { "x", 0 } };
    const auto read = [&data] {
        QuestType quest;
        QuestFixedMap fixed_map;
        return QuestReader(data, quest, fixed_map).read();
    };

    CHECK_EQ(test::to_error_code(read()), ParseErrorType::TOO_FEW_ARGUMENTS);
    data["name"] = name;
    CHECK_EQ(test::to_error_code(read()), ParseErrorType::INVALID_FLAG);
    data["definition"]["type"] = "KILL_ALL";
    CHECK_EQ(test::to_error_code(read()), ParseErrorType::INVALID_TYPE);
    data["descriptions"] = descriptions;
    CHECK_EQ(test::to_error_code(read()), ParseErrorType::INVALID_VALUE);
    data["legend"] = nlohmann::json::object();
    CHECK_EQ(test::to_error_code(read()), ParseErrorType::INVALID_TYPE);
    data["map"] = { "..." };
    CHECK_EQ(test::to_error_code(read()), ParseErrorType::OUT_OF_BOUNDS);
    data["start"]["y"] = 0;
    QuestType quest;
    QuestFixedMap fixed_map;
    REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
    CHECK_EQ(fixed_map.starts.size(), 1);
}

TEST_CASE("QuestReader rejects non-string flags without changing previous output")
{
    auto data = make_quest_with_description("New description");
    SUBCASE("Definition flag")
    {
        data["definition"]["flags"] = { "SILENT", 1 };
    }
    SUBCASE("Legend caveInfo flag")
    {
        data["definition"]["flags"] = { "SILENT" };
        data["legend"] = { { ".", { { "caveInfo", { "GLOW", 1 } } } } };
    }
    QuestType quest;
    QuestFixedMap fixed_map;
    set_existing_output(quest, fixed_map);
    CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
    check_existing_output(quest, fixed_map);
}

TEST_CASE("QuestReader copies valid caveInfo flags into legend grids")
{
    // 凡例の解析は地形IDを格納するだけで、地形要素を参照しない。
    test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
    auto data = make_quest_with_description("A lit room");
    data["legend"] = {
        { ".", { { "caveInfo", { "GLOW", "ROOM" } } } },
        { "#", { { "caveInfo", { "MARK" } } } },
    };
    data["map"] = { ".#" };

    QuestType quest;
    QuestFixedMap fixed_map;
    set_existing_output(quest, fixed_map);
    REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
    REQUIRE_EQ(fixed_map.legend.size(), 2);
    CHECK_EQ(fixed_map.legend.at('.').grid.cave_info, (CAVE_GLOW | CAVE_ROOM));
    CHECK_EQ(fixed_map.legend.at('#').grid.cave_info, CAVE_MARK);
    CHECK_EQ(fixed_map.legend.count('?'), 0);
    CHECK_EQ(fixed_map.maps, std::vector<std::vector<std::string>>{ { ".#" } });
}

TEST_CASE("TerrainList test tag access restores tags after scope and exception")
{
    auto &terrains = TerrainList::get_instance();
    const auto original_tags = test::TerrainListTestAccess::current_tags();
    {
        test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
        CHECK_EQ(terrains.get_terrain_id(TerrainTag::NONE), 0);
    }
    CHECK_EQ(test::TerrainListTestAccess::current_tags(), original_tags);

    const auto throw_with_tag = [] {
        test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
        throw std::runtime_error("test exception");
    };
    CHECK_THROWS_AS(throw_with_tag(), std::runtime_error);
    CHECK_EQ(test::TerrainListTestAccess::current_tags(), original_tags);
}

TEST_CASE("Quest legend integers retain representable signed and unsigned boundaries")
{
    const test::ScopedReaderState reader_state;
    test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
    const std::vector<std::string> paths = {
        "/monster",
        "/monster/cloneOf",
        "/monster/oodLevel",
        "/object",
        "/object/oodLevel",
        "/ego",
        "/artifact",
        "/artifact/id",
        "/special",
    };
    for (const auto &path : paths) {
        const auto is_ego = path.starts_with("/ego");
        const auto is_monster_id = path == "/monster" || path == "/monster/cloneOf";
        // エゴのIDはエゴ定義でもセーブでも1バイトに収まる範囲に限られる。
        const auto maximum = is_ego ? int{ MAX_EGO_ID } : int{ std::numeric_limits<int16_t>::max() };
        const auto minimum = is_ego ? 1 : is_monster_id ? -maximum
                                                        : std::numeric_limits<int16_t>::min();
        const std::vector<nlohmann::json> values = { minimum, is_ego ? 1 : 0, static_cast<uint64_t>(maximum) };
        for (const auto &value : values) {
            CAPTURE(path);
            CAPTURE(value);
            const auto cell_data = make_legend_integer_cell(path, value);
            QuestLegendCell cell;
            REQUIRE_UNARY(parse_quest_legend_cell(cell_data, cell).has_value());
            const auto expected_random = path.ends_with("/oodLevel") ? (path.starts_with("/monster") ? RANDOM_MONSTER : RANDOM_OBJECT)
                                         : path.ends_with("/id")     ? (is_ego ? RANDOM_EGO : RANDOM_ARTIFACT)
                                                                     : RANDOM_NONE;
            CHECK_EQ(cell.grid.random, expected_random);
            const auto expected = value.get<int>();
            if (path.starts_with("/monster")) {
                CHECK_EQ(cell.grid.monster, (path == "/monster/cloneOf" ? -expected : expected));
            } else if (path.starts_with("/object")) {
                CHECK_EQ(cell.grid.object, expected);
            } else if (is_ego) {
                CHECK_EQ(static_cast<int>(cell.grid.ego), expected);
            } else if (path.starts_with("/artifact")) {
                CHECK_EQ(static_cast<int>(cell.grid.artifact), expected);
            } else {
                CHECK_EQ(cell.grid.special, expected);
            }
        }
    }
}

TEST_CASE("QuestReader rejects legend integer overflow without publishing output")
{
    const test::ScopedReaderState reader_state;
    test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
    const std::vector<std::string> paths = {
        "/monster",
        "/monster/cloneOf",
        "/monster/oodLevel",
        "/object",
        "/object/oodLevel",
        "/ego",
        "/artifact",
        "/artifact/id",
        "/special",
    };
    for (const auto &path : paths) {
        const auto is_ego = path.starts_with("/ego");
        const auto is_monster_id = path == "/monster" || path == "/monster/cloneOf";
        const int64_t maximum = is_ego ? MAX_EGO_ID : std::numeric_limits<int16_t>::max();
        const int64_t minimum = is_ego ? 1 : is_monster_id ? -maximum
                                                           : std::numeric_limits<int16_t>::min();
        std::vector<nlohmann::json> values = {
            minimum - 1,
            maximum + 1,
            static_cast<uint64_t>(maximum + 1),
            std::numeric_limits<int64_t>::min(),
            std::numeric_limits<int64_t>::max(),
            std::numeric_limits<uint64_t>::max(),
            uint64_t{ 4294967297 },
        };
        if (is_ego) {
            values.emplace_back(-1);
        }
        if (!is_ego) {
            values.emplace_back(std::numeric_limits<int>::min());
        }
        for (const auto &value : values) {
            CAPTURE(path);
            CAPTURE(value);
            auto data = make_quest_with_description("New description");
            data["legend"] = { { ".", make_legend_integer_cell(path, value) } };
            QuestType quest;
            QuestFixedMap fixed_map;
            set_existing_output(quest, fixed_map);
            CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_VALUE);
            check_existing_output(quest, fixed_map);
        }
    }
}

/*!
 * @brief 凡例の整数の項目は null を省略として扱い、整数でない値（5.0 などの整数でない数を含む）を解析エラーにする
 */
TEST_CASE("Quest legend treats null as omitted and rejects non-integer values")
{
    test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
    const std::vector<std::string> paths = {
        "/monster",
        "/monster/cloneOf",
        "/monster/oodLevel",
        "/object",
        "/object/oodLevel",
        "/ego",
        "/artifact",
        "/artifact/id",
    };
    for (const auto &path : paths) {
        const std::vector<nlohmann::json> values = { nullptr, "ignored", 1.5, 5.0, true };
        for (const auto &value : values) {
            CAPTURE(path);
            CAPTURE(value);
            const auto data = make_legend_integer_cell(path, value);
            QuestLegendCell cell;
            if (!value.is_null()) {
                CHECK_EQ(test::to_error_code(parse_quest_legend_cell(data, cell)), ParseErrorType::INVALID_TYPE);
                continue;
            }
            REQUIRE_UNARY(parse_quest_legend_cell(data, cell).has_value());
            CHECK_EQ(cell.grid.monster, 0);
            CHECK_EQ(cell.grid.object, 0);
            CHECK_EQ(cell.grid.ego, EgoType::NONE);
            CHECK_EQ(cell.grid.artifact, FixedArtifactId::NONE);
        }
    }
    const nlohmann::json rewards = {
        { "object", { { "questReward", true } } },
        { "artifact", { { "questReward", true } } },
    };
    QuestLegendCell cell;
    REQUIRE_UNARY(parse_quest_legend_cell(rewards, cell).has_value());
    CHECK_UNARY(cell.object_is_quest_reward);
    CHECK_UNARY(cell.artifact_is_quest_reward);
}

TEST_CASE("Quest legend random forms preserve precedence over clone and reward markers")
{
    test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
    const nlohmann::json data = {
        { "monster", { { "random", true }, { "oodLevel", 7 }, { "cloneOf", std::numeric_limits<uint64_t>::max() } } },
        { "object", { { "random", true }, { "oodLevel", 8 }, { "questReward", true } } },
        { "ego", { { "random", true } } },
        { "artifact", { { "random", true }, { "id", 10 }, { "questReward", true } } },
    };
    QuestLegendCell cell;
    REQUIRE_UNARY(parse_quest_legend_cell(data, cell).has_value());
    CHECK_EQ(cell.grid.random, (RANDOM_MONSTER | RANDOM_OBJECT | RANDOM_EGO | RANDOM_ARTIFACT));
    CHECK_EQ(cell.grid.monster, 7);
    CHECK_EQ(cell.grid.object, 8);
    CHECK_EQ(cell.grid.ego, EgoType::NONE);
    CHECK_EQ(static_cast<int>(cell.grid.artifact), 10);
    CHECK_UNARY_FALSE(cell.object_is_quest_reward);
    CHECK_UNARY_FALSE(cell.artifact_is_quest_reward);
}

TEST_CASE("Quest legend special retains optional and invalid-type behavior")
{
    test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
    const nlohmann::json null_special = { { "special", nullptr } };
    QuestLegendCell cell;
    REQUIRE_UNARY(parse_quest_legend_cell(null_special, cell).has_value());
    CHECK_EQ(cell.grid.special, 0);
    const nlohmann::json invalid_special = { { "special", "invalid" } };
    CHECK_EQ(test::to_error_code(parse_quest_legend_cell(invalid_special, cell)), ParseErrorType::INVALID_TYPE);
}

TEST_CASE("QuestReader replaces output on success without duplicating collections or resetting quest progress")
{
    auto data = make_quest_with_description("New description");
    data["definition"]["flags"] = { "SILENT" };
    data["definition"]["reward"]["artifacts"] = { 1, 2 };
    data["map"] = { "..." };
    data["start"] = { { "y", 0 }, { "x", 0 } };
    QuestType quest;
    QuestFixedMap fixed_map;
    set_existing_output(quest, fixed_map);
    const QuestReader reader(data, quest, fixed_map);
    for (int attempt = 0; attempt < 2; ++attempt) {
        CAPTURE(attempt);
        REQUIRE_UNARY(reader.read().has_value());
        CHECK_EQ(quest.name, "Test");
        CHECK_EQ(quest.status, QuestStatusType::TAKEN);
        CHECK_EQ(quest.type, QuestKindType::KILL_NUMBER);
        CHECK_EQ(quest.cur_num, 3);
        CHECK_EQ(quest.level, 99);
        CHECK_UNARY(fixed_map.metadata.present);
        CHECK_EQ(fixed_map.metadata.type, static_cast<int>(QuestKindType::KILL_ALL));
        CHECK_EQ(fixed_map.metadata.level, 5);
        CHECK_EQ(fixed_map.metadata.flags, QUEST_FLAG_SILENT);
        CHECK_EQ(fixed_map.metadata.reward_artifact, 0);
        CHECK_UNARY(fixed_map.legend.empty());
        CHECK_EQ(fixed_map.maps, std::vector<std::vector<std::string>>{ { "..." } });
        REQUIRE_EQ(fixed_map.descriptions.size(), 1);
        CHECK_EQ(fixed_map.descriptions[0].lines_ja, std::vector<std::string>{ "New description" });
        CHECK_EQ(fixed_map.descriptions[0].lines_en, std::vector<std::string>{ "New description" });
        REQUIRE_EQ(fixed_map.starts.size(), 1);
        CHECK_EQ(fixed_map.starts[0].y, 0);
        CHECK_EQ(fixed_map.starts[0].x, 0);
        CHECK_UNARY_FALSE(fixed_map.starts[0].leaving_quest.has_value());
        CHECK_EQ(fixed_map.reward_artifact_candidates, (std::vector<int>{ 1, 2 }));
    }

    data = make_quest_with_description("Another quest");
    data["name"] = { { "ja", "Another quest" }, { "en", "Another quest" } };
    data["definition"]["level"] = 17;
    data["definition"]["reward"]["artifact"] = 7;
    data.erase("descriptions");
    REQUIRE_UNARY(reader.read().has_value());
    CHECK_EQ(quest.name, "Another quest");
    CHECK_EQ(quest.status, QuestStatusType::TAKEN);
    CHECK_EQ(quest.type, QuestKindType::KILL_NUMBER);
    CHECK_EQ(quest.cur_num, 3);
    CHECK_EQ(quest.level, 99);
    CHECK_UNARY(fixed_map.metadata.present);
    CHECK_EQ(fixed_map.metadata.type, static_cast<int>(QuestKindType::KILL_ALL));
    CHECK_EQ(fixed_map.metadata.level, 17);
    CHECK_EQ(fixed_map.metadata.reward_artifact, 7);
    CHECK_EQ(fixed_map.metadata.num_mon, 0);
    CHECK_EQ(fixed_map.metadata.max_num, 0);
    CHECK_EQ(fixed_map.metadata.r_idx, 0);
    CHECK_EQ(fixed_map.metadata.dungeon, 0);
    CHECK_EQ(fixed_map.metadata.flags, 0);
    CHECK_UNARY(fixed_map.legend.empty());
    CHECK_UNARY(fixed_map.maps.empty());
    CHECK_UNARY(fixed_map.descriptions.empty());
    CHECK_UNARY(fixed_map.starts.empty());
    CHECK_UNARY(fixed_map.reward_artifact_candidates.empty());
}

TEST_CASE("QuestReader rejects map extent overflow without publishing output")
{
    auto data = make_quest_with_description("New description");
    std::vector<std::string> rows;
    SUBCASE("Too many rows")
    {
        rows.assign(MAX_HGT + 1, ".");
    }
    SUBCASE("Too wide row")
    {
        rows = { ".", std::string(MAX_WID + 1, '.') };
    }
    SUBCASE("UTF-8 width is counted in bytes rather than code points")
    {
        std::string row;
        for (int i = 0; i <= MAX_WID / 2; ++i) {
            row += "\xc3\xa9";
        }
        REQUIRE_EQ(row.size(), MAX_WID + 2);
        rows = { std::move(row) };
    }
    for (const auto use_variants : { false, true }) {
        CAPTURE(use_variants);
        if (use_variants) {
            data.erase("map");
            data["mapVariants"] = { std::vector<std::string>{ "." }, rows };
        } else {
            data["map"] = rows;
        }
        QuestType quest;
        QuestFixedMap fixed_map;
        set_existing_output(quest, fixed_map);
        CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::OUT_OF_BOUNDS);
        check_existing_output(quest, fixed_map);
    }
}

TEST_CASE("QuestReader rejects non ASCII legend symbols without publishing output")
{
    for (const auto byte : { 0x00, 0x1f, 0x7f, 0x80, 0xfe, 0xff }) {
        CAPTURE(byte);
        auto data = make_quest_with_description("Description");
        data["legend"] = { { std::string(1, static_cast<char>(byte)), nlohmann::json::object() } };
        QuestType quest;
        QuestFixedMap fixed_map;
        set_existing_output(quest, fixed_map);
        CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_VALUE);
        check_existing_output(quest, fixed_map);
    }
}

TEST_CASE("QuestReader rejects non ASCII map bytes including embedded null without publishing output")
{
    for (const auto byte : { 0x00, 0x1f, 0x7f, 0x80, 0xfe, 0xff }) {
        for (const auto use_variants : { false, true }) {
            CAPTURE(byte);
            CAPTURE(use_variants);
            auto data = make_quest_with_description("Description");
            const auto row = "." + std::string(1, static_cast<char>(byte)) + ".";
            if (use_variants) {
                data["mapVariants"] = { { "." }, { ".", row } };
            } else {
                data["map"] = { ".", row };
            }
            QuestType quest;
            QuestFixedMap fixed_map;
            set_existing_output(quest, fixed_map);
            CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_VALUE);
            check_existing_output(quest, fixed_map);
        }
    }
}

TEST_CASE("QuestReader accepts every printable ASCII legend and map symbol")
{
    const test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
    auto data = make_quest_with_description("Description");
    std::string row;
    for (auto byte = 0x20; byte <= 0x7e; ++byte) {
        const std::string symbol(1, static_cast<char>(byte));
        data["legend"][symbol] = nlohmann::json::object();
        row += symbol;
    }
    data["map"] = { row };
    QuestType quest;
    QuestFixedMap fixed_map;
    REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
    CHECK_EQ(fixed_map.legend.size(), 95);
    CHECK_EQ(fixed_map.maps, std::vector<std::vector<std::string>>{ { row } });
}

TEST_CASE("QuestReader accepts map extents at the floor boundary")
{
    const std::vector<std::string> rows(MAX_HGT, std::string(MAX_WID, '.'));
    for (const auto use_variants : { false, true }) {
        CAPTURE(use_variants);
        auto data = make_quest_with_description("Description");
        if (use_variants) {
            data["mapVariants"] = { std::vector<std::string>{ "." }, rows };
        } else {
            data["map"] = rows;
        }
        QuestType quest;
        QuestFixedMap fixed_map;
        REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
        REQUIRE_EQ(fixed_map.maps.size(), (use_variants ? 2 : 1));
        CHECK_EQ(fixed_map.maps.back(), rows);
    }
}

TEST_CASE("QuestReader rejects ragged and non-string map rows and preserves empty maps")
{
    auto data = make_quest_with_description("Description");
    data["mapVariants"] = { nlohmann::json::array(), { "...", "." } };
    QuestType quest;
    QuestFixedMap fixed_map;
    CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_VALUE);
    CHECK_UNARY(fixed_map.maps.empty());

    data["mapVariants"] = { nlohmann::json::array(), { "...", nullptr, "...", 7 } };
    CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
    CHECK_UNARY(fixed_map.maps.empty());

    // map が存在すれば mapVariants は読まない。空の map も従来どおり保持する。
    data["map"] = nlohmann::json::array();
    data["mapVariants"] = { { std::string(MAX_WID + 1, '.') } };
    REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
    CHECK_EQ(fixed_map.maps, std::vector<std::vector<std::string>>{ {} });

    // 行数の上限に達した後でも、非文字列行は型不一致として拒否する。
    data["map"] = std::vector<std::string>(MAX_HGT, ".");
    data["map"].push_back(nullptr);
    CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
    CHECK_EQ(fixed_map.maps, std::vector<std::vector<std::string>>{ {} });
}

TEST_CASE("QuestReader checks every declared start against every map before publishing")
{
    const std::vector<nlohmann::json> invalid = {
        { { "start", { { "y", 0 }, { "x", 0 } } } },
        { { "map", { "..." } }, { "start", { { "y", 1 }, { "x", 0 } } } },
        { { "map", { "..." } }, { "start", { { "y", 0 }, { "x", 3 } } } },
        { { "mapVariants", { { "..." }, { "." } } }, { "start", { { "y", 0 }, { "x", 1 } } } },
        { { "map", { "..." } }, { "startVariants", { { { "y", 0 }, { "x", 0 } }, { { "leavingQuest", 49 }, { "y", 0 }, { "x", 3 } } } } },
    };
    for (const auto &fields : invalid) {
        CAPTURE(fields);
        auto data = make_quest_with_description("Description");
        data.update(fields);
        QuestType quest;
        QuestFixedMap fixed_map;
        set_existing_output(quest, fixed_map);
        CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::OUT_OF_BOUNDS);
        check_existing_output(quest, fixed_map);
    }
}

TEST_CASE("QuestReader rejects a long first row with a short final row")
{
    auto data = make_quest_with_description("Description");
    data["map"] = { std::string(70, '.'), "." };
    data["start"] = { { "y", 0 }, { "x", 68 } };
    QuestType quest;
    QuestFixedMap fixed_map;
    set_existing_output(quest, fixed_map);
    CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_VALUE);
    check_existing_output(quest, fixed_map);
}

#ifdef JP
TEST_CASE("QuestReader rejects a description line which cannot be converted to the system encoding")
{
    // 日本語版では説明文をシステムの文字コードに変換するので、変換できない行 (途中に '\0' を含むなど) は不正とする
    const auto data = make_quest_with_description(std::string("Kill\0them", 9));
    QuestType quest;
    QuestFixedMap fixed_map;
    set_existing_output(quest, fixed_map);
    CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_VALUE);
    check_existing_output(quest, fixed_map);
}
#endif

TEST_CASE("QuestReader rejects malformed map text and predicates without publishing")
{
    const test::ScopedReaderState reader_state;
    const std::vector<std::string> paths = {
        "/map/1",
        "/mapVariants/1/1",
        "/descriptions/0/text/ja",
        "/descriptions/0/text/en",
        "/descriptions/0/text/ja/1",
        "/descriptions/0/text/en/1",
        "/descriptions/0/when/statusAtMost",
        "/descriptions/0/when/status",
        "/descriptions/0/when/questType",
    };
    for (const auto &path : paths) {
        std::vector<nlohmann::json> invalid_values = { 7, true, nlohmann::json::object() };
        if (!path.ends_with("/ja") && !path.ends_with("/en")) {
            invalid_values.push_back(nlohmann::json::array());
        }
        if (path.ends_with("/1")) {
            invalid_values.push_back(nullptr);
        }
        for (const auto &value : invalid_values) {
            CAPTURE(path);
            CAPTURE(value);
            auto data = make_quest_with_description("New");
            if (path.starts_with("/mapVariants")) {
                data["mapVariants"] = { { "..." }, { "...", "..." } };
            } else if (path.starts_with("/map/")) {
                data["map"] = { "...", "..." };
            }
            data[nlohmann::json::json_pointer(path)] = value;
            QuestType quest;
            QuestFixedMap fixed_map;
            set_existing_output(quest, fixed_map);
            CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
            check_existing_output(quest, fixed_map);
        }
    }
    for (const auto *language : { "ja", "en" }) {
        auto data = make_quest_with_description("New");
        data["descriptions"][0]["text"][language] = "not an array";
        QuestType quest;
        QuestFixedMap fixed_map;
        set_existing_output(quest, fixed_map);
        CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
        check_existing_output(quest, fixed_map);
    }
}

TEST_CASE("QuestReader rejects malformed legend booleans and trap shapes without publishing")
{
    const test::ScopedReaderState reader_state;
    const test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
    for (const auto *path : { "/monster/random", "/object/random", "/ego/random", "/artifact/random", "/trap/random", "/object/questReward", "/artifact/questReward", "/trap" }) {
        for (const auto &value : { nlohmann::json("true"), nlohmann::json(1), nlohmann::json(1.5), nlohmann::json(false), nlohmann::json(true), nlohmann::json::array(), nlohmann::json::object() }) {
            if (std::string(path) != "/trap" && value.is_boolean()) {
                continue;
            }
            if (std::string(path) == "/trap" && (value.is_string() || value.is_object())) {
                continue;
            }
            CAPTURE(path);
            CAPTURE(value);
            auto data = make_quest_with_description("New");
            auto cell = nlohmann::json::object();
            cell[nlohmann::json::json_pointer(path)] = value;
            data["legend"] = { { ".", cell } };
            QuestType quest;
            QuestFixedMap fixed_map;
            set_existing_output(quest, fixed_map);
            CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
            check_existing_output(quest, fixed_map);
        }
    }
    for (const auto *field : { "object", "artifact" }) {
        auto data = make_quest_with_description("New");
        data["legend"] = { { ".", { { field, { { "random", true }, { "questReward", "true" } } } } } };
        QuestType quest;
        QuestFixedMap fixed_map;
        set_existing_output(quest, fixed_map);
        CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
        check_existing_output(quest, fixed_map);
    }
}

TEST_CASE("QuestReader rejects malformed description containers and legend terrain without publishing")
{
    const test::ScopedReaderState reader_state;
    const test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
    const std::vector<nlohmann::json> invalid_values = { "TAKEN", 1, true, nlohmann::json::array() };
    for (const auto &value : invalid_values) {
        CAPTURE(value);
        for (const auto *field : { "when", "text" }) {
            CAPTURE(field);
            auto data = make_quest_with_description("New");
            data["descriptions"][0][field] = value;
            QuestType quest;
            QuestFixedMap fixed_map;
            set_existing_output(quest, fixed_map);
            CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
            check_existing_output(quest, fixed_map);
        }

        {
            auto data = make_quest_with_description("New");
            data["descriptions"][0] = value;
            QuestType quest;
            QuestFixedMap fixed_map;
            set_existing_output(quest, fixed_map);
            CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
            check_existing_output(quest, fixed_map);
        }

        if (!value.is_string()) {
            auto data = make_quest_with_description("New");
            data["legend"] = { { ".", { { "terrain", value } } } };
            QuestType quest;
            QuestFixedMap fixed_map;
            set_existing_output(quest, fixed_map);
            CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
            check_existing_output(quest, fixed_map);
        }
    }
}

TEST_CASE("QuestReader preserves optional null values and boolean legend values")
{
    const test::ScopedReaderState reader_state;
    const test::TerrainListTestAccess terrain_tag(TerrainTag::NONE, 0);
    for (const auto &value : { nlohmann::json(), nlohmann::json(false), nlohmann::json(true) }) {
        auto data = make_quest_with_description("New");
        data["descriptions"][0]["when"] = { { "statusAtMost", nullptr }, { "status", nullptr }, { "questType", nullptr } };
        data["descriptions"][0]["text"] = { { "ja", nullptr }, { "en", nullptr } };
        auto cell = nlohmann::json::object();
        for (const auto *field : { "monster", "object", "ego", "artifact", "trap" }) {
            cell[field] = { { "random", value } };
        }
        data["legend"] = { { ".", cell } };
        QuestType quest;
        QuestFixedMap fixed_map;
        REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
        const auto &parsed = fixed_map.legend.at('.');
        CHECK_EQ(parsed.grid.random, (value == true ? RANDOM_MONSTER | RANDOM_OBJECT | RANDOM_EGO | RANDOM_ARTIFACT | RANDOM_TRAP : RANDOM_NONE));
        data["legend"]["."].erase("trap");
        for (const auto *field : { "object", "artifact" }) {
            data["legend"]["."][field] = { { "questReward", value } };
        }
        REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
        CHECK_EQ(fixed_map.legend.at('.').object_is_quest_reward, (value == true));
        CHECK_EQ(fixed_map.legend.at('.').artifact_is_quest_reward, (value == true));
    }
}

TEST_CASE("Quest legend rejects ego id keys regardless of random value")
{
    const test::ScopedReaderState reader_state;
    const test::TerrainListTestAccess none_tag(TerrainTag::NONE, 0);
    for (const auto &text : { R"({"ego":{"random":true,"id":65}})", R"({"ego":{"random":false,"id":65}})", R"({"ego":{"id":65}})", R"({"ego":{"random":true,"id":null}})" }) {
        const auto data = nlohmann::json::parse(text);
        QuestLegendCell cell;
        cell.grid.object = 42;
        const auto result = parse_quest_legend_cell(data, cell);
        REQUIRE_UNARY_FALSE(result.has_value());
        CHECK_EQ(result.error(), ParseErrorType::INVALID_VALUE);
        // 即時解析は途中まで出力を更新し、遅延解析は失敗時に出力を保持する。
        DeferredQuestLegendCell deferred;
        deferred.cell.grid.object = 42;
        const auto deferred_result = parse_quest_legend_cell_deferred(data, deferred);
        REQUIRE_UNARY_FALSE(deferred_result.has_value());
        CHECK_EQ(deferred_result.error(), ParseErrorType::INVALID_VALUE);
        CHECK_EQ(deferred.cell.grid.object, 42);
    }
}

TEST_CASE("QuestReader metadata flags retain type errors and error precedence")
{
    const auto invalid_values = nlohmann::json::parse(R"([42, "SILENT", {}, true, [1], ["SILENT", 1], [1, "UNKNOWN"]])");
    for (const auto &flags : invalid_values) {
        CAPTURE(flags);
        auto data = make_quest_with_description("New description");
        data["definition"]["flags"] = flags;
        QuestType quest;
        QuestFixedMap fixed_map;
        set_existing_output(quest, fixed_map);
        CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
        check_existing_output(quest, fixed_map);
    }
    const auto unknown_values = nlohmann::json::parse(R"([["UNKNOWN"], [""], ["SILENT", "UNKNOWN"], ["UNKNOWN", 1]])");
    for (const auto &flags : unknown_values) {
        CAPTURE(flags);
        auto data = make_quest_with_description("New description");
        data["definition"]["flags"] = flags;
        QuestType quest;
        QuestFixedMap fixed_map;
        set_existing_output(quest, fixed_map);
        CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_FLAG);
        check_existing_output(quest, fixed_map);
    }
}

TEST_CASE("QuestReader metadata flags accept missing null empty and duplicate tokens")
{
    auto data = make_quest_with_description("New description");
    uint32_t expected_flags = 0;
    SUBCASE("Missing") {}
    SUBCASE("Null")
    {
        data["definition"]["flags"] = nullptr;
    }
    SUBCASE("Empty array")
    {
        data["definition"]["flags"] = nlohmann::json::array();
    }
    SUBCASE("Duplicate tokens")
    {
        data["definition"]["flags"] = { "SILENT", "PRESET", "ONCE", "TOWER", "SILENT" };
        expected_flags = QUEST_FLAG_SILENT | QUEST_FLAG_PRESET | QUEST_FLAG_ONCE | QUEST_FLAG_TOWER;
    }
    QuestType quest;
    QuestFixedMap fixed_map;
    set_existing_output(quest, fixed_map);
    REQUIRE_UNARY(QuestReader(data, quest, fixed_map).read().has_value());
    CHECK_EQ(fixed_map.metadata.flags, expected_flags);
}

TEST_CASE("resolve_legend_terrain resolves tags and preserves random policies")
{
    test::ScopedVectorWrapper<TerrainList> terrain_state(TerrainList::get_instance());
    TerrainList::get_instance().resize(1);
    TerrainList::get_instance().get_terrain(0).tag = "FLOOR";
    short id = 77;
    int random = RANDOM_OBJECT;
    REQUIRE_UNARY(resolve_legend_terrain("FLOOR", id, random, RANDOM_FEATURE).has_value());
    CHECK_EQ(id, 0);
    CHECK_EQ(random, RANDOM_OBJECT);
    for (const int flag : { RANDOM_FEATURE, RANDOM_TRAP }) {
        id = 77;
        random = RANDOM_OBJECT;
        REQUIRE_UNARY(resolve_legend_terrain("*", id, random, flag).has_value());
        CHECK_EQ(id, 77);
        CHECK_EQ(random, (RANDOM_OBJECT | flag));
    }
    for (const auto *tag : { "UNKNOWN", "*" }) {
        id = 77;
        random = RANDOM_OBJECT;
        CHECK_EQ(resolve_legend_terrain(tag, id, random, RANDOM_NONE).error(), ParseErrorType::UNDEFINED_TERRAIN_TAG);
        CHECK_EQ(id, 77);
        CHECK_EQ(random, RANDOM_OBJECT);
    }
}

TEST_CASE("resolve_legend_reward preserves object without reward and clears artifact references")
{
    QuestType quest;
    QuestLegendCell cell;
    dungeon_grid grid{};
    grid.object = 77;
    grid.artifact = FixedArtifactId::GALADRIEL_PHIAL;
    resolve_legend_reward(grid, cell, quest);
    CHECK_EQ(grid.object, 77);
    CHECK_EQ(grid.artifact, FixedArtifactId::GALADRIEL_PHIAL);
    cell.object_is_quest_reward = true;
    cell.artifact_is_quest_reward = true;
    resolve_legend_reward(grid, cell, quest);
    CHECK_EQ(grid.object, 77);
    CHECK_EQ(grid.artifact, FixedArtifactId::NONE);
}

TEST_CASE("QuestReader reports non-string type and status tokens as invalid types")
{
    const test::ScopedReaderState reader_state;
    for (const auto *path : { "/definition/type", "/descriptions/0/when/statusAtMost", "/descriptions/0/when/status", "/descriptions/0/when/questType" }) {
        for (const auto &value : { nlohmann::json(1), nlohmann::json(true), nlohmann::json::array(), nlohmann::json::object() }) {
            CAPTURE(path);
            auto data = make_quest_with_description("test");
            data[nlohmann::json::json_pointer(path)] = value;
            QuestType quest;
            QuestFixedMap fixed_map;
            CHECK_EQ(test::to_error_code(QuestReader(data, quest, fixed_map).read()), ParseErrorType::INVALID_TYPE);
            CHECK_UNARY_FALSE(fixed_map.metadata.present);
        }
    }
}
