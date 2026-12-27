#include "artifact/fixed-art-types.h"
#include "artifact/random-art-effects.h"
#include "definitions-reader/activation-reader.h"
#include "definitions-reader/artifact-reader.h"
#include "definitions-reader/baseitem-reader.h"
#include "definitions-reader/ego-reader.h"
#include "definitions-reader/json-reader-util.h"
#include "definitions-reader/parse-error-types.h"
#include "object-enchant/activation-info-table.h"
#include "object-enchant/object-ego.h"
#include "object-enchant/tr-types.h"
#include "system/artifact/artifact-definition.h"
#include "system/artifact/artifact-list.h"
#include "system/baseitem/baseitem-definition.h"
#include "system/baseitem/baseitem-list.h"
#include "test/definitions-reader/parse-result-helpers.h"
#include "test/definitions-reader/scoped-reader-state.h"
#include "test/scoped-ego-list.h"
#include "test/scoped-vector-wrapper.h"
#include "test/system/artifact-list-test-access.h"
#include "util/enum-converter.h"
#include "view/display-messages.h"
#include <array>
#include <doctest/doctest.h>
#include <limits>
#include <memory>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <utility>

namespace {
using test::read_record;

constexpr auto unused_activation_ranges = std::to_array({
    std::pair{ 43, 48 },
    std::pair{ 61, 64 },
    std::pair{ 78, 79 },
    std::pair{ 90, 90 },
    std::pair{ 146, 243 },
});

/*!
 * @brief 各readerの発動検証に必要な最小限の正常なアイテム定義を作る
 * @return エゴ用の装備slotを含むテスト用JSON
 */
nlohmann::json make_item()
{
    return {
        { "id", 1 },
        { "name", { { "ja", "Test" }, { "en", "Test" } } },
        { "symbol", { { "character", "!" }, { "color", "White" } } },
        { "itemkind", { { "type_value", 1 }, { "subtype_value", 1 } } },
        { "base_item", { { "type_value", 1 }, { "subtype_value", 1 } } },
        { "level", 1 },
        { "rarity", 1 },
        { "weight", 1 },
        { "cost", 1 },
        { "slot", 31 },
        { "rating", 1 },
    };
}

/*!
 * @brief 発動を指定したテスト用のデータを作る
 * @param activation ベースアイテム・アーティファクト (activate) とエゴ (activation) の発動の指定
 */
nlohmann::json make_item_with_activation(const nlohmann::json &activation)
{
    auto data = make_item();
    data["activate"] = activation;
    data["activation"] = activation;
    return data;
}

struct ActivationStateGuard {
    test::ScopedReaderState reader_state;
    test::ArtifactListTestAccess artifacts;
    test::ScopedVectorWrapper<BaseitemList> baseitems{ BaseitemList::get_instance() };
    test::ScopedEgoList egos;

    ActivationStateGuard() = default;
    ActivationStateGuard(const ActivationStateGuard &) = delete;
    ActivationStateGuard(ActivationStateGuard &&) = delete;
    ActivationStateGuard &operator=(const ActivationStateGuard &) = delete;
    ActivationStateGuard &operator=(ActivationStateGuard &&) = delete;
};

/*!
 * @brief ベースアイテム・アーティファクト・エゴの読み込み処理が、いずれも発動の指定を不正なフラグとして拒否することを確かめる
 * @param token 発動の指定
 * @details grab_one_activation_flag() でも発動なしになることを確かめる。
 */
void check_rejected_by_all_readers(const std::string &token)
{
    ActivationStateGuard guard;
    CHECK_EQ(grab_one_activation_flag(token), RandomArtActType::NONE);

    const auto data = make_item_with_activation(token);
    CHECK_EQ(test::to_error_code(read_record<BaseitemReader>(data)), ParseErrorType::INVALID_FLAG);
    CHECK_EQ(test::to_error_code(read_record<ArtifactReader>(data)), ParseErrorType::INVALID_FLAG);
    CHECK_EQ(test::to_error_code(read_record<EgoReader>(data)), ParseErrorType::INVALID_FLAG);
    CHECK_UNARY(egos_info.empty());
}

/*!
 * @brief ベースアイテム・アーティファクト・エゴの読み込み処理が、いずれも発動の指定を受け入れ、発動を設定することを確かめる
 * @param token 発動の指定
 * @param expected 設定されるべき発動
 */
void check_accepted_by_all_readers(const std::string &token, RandomArtActType expected)
{
    ActivationStateGuard guard;
    CHECK_EQ(grab_one_activation_flag(token), expected);
    const auto data = make_item_with_activation(token);
    REQUIRE_UNARY(read_record<BaseitemReader>(data).has_value());
    const auto &baseitem = BaseitemList::get_instance().get_baseitem(1);
    CHECK_EQ(baseitem.act_idx, expected);
    CHECK_UNARY(baseitem.flags.has(TR_ACTIVATE));
    REQUIRE_UNARY(read_record<ArtifactReader>(data).has_value());
    const auto &artifact = ArtifactList::get_instance().get_artifact(i2enum<FixedArtifactId>(1));
    CHECK_EQ(artifact.act_idx, expected);
    CHECK_UNARY(artifact.flags.has(TR_ACTIVATE));
    REQUIRE_UNARY(read_record<EgoReader>(data).has_value());
    CHECK_EQ(egos_info.at(i2enum<EgoType>(1)).act_idx, expected);
}
}

TEST_CASE("Activation readers reject unknown and out-of-range strings as invalid flags")
{
    for (const auto *token : { "UNKNOWN_ACTIVATION", "", "999999999999999999999", "-999999999999999999999", "0", "-1" }) {
        CAPTURE(token);
        check_rejected_by_all_readers(token);
    }
}

TEST_CASE("Activation readers reject numeric IDs before narrowing")
{
    const int max = enum2i(RandomArtActType::MAX);
    for (const auto id : { max, max + 1, 9999, 32767, 32768, 65536, 65536 + enum2i(RandomArtActType::BA_FIRE_4), 70000, std::numeric_limits<int>::max() }) {
        CAPTURE(id);
        check_rejected_by_all_readers(std::to_string(id));
    }
}

TEST_CASE("Activation readers reject unused numeric IDs")
{
    for (const auto &[first, last] : unused_activation_ranges) {
        for (auto id = first; id <= last; ++id) {
            const auto numeric = std::to_string(id);
            for (const auto &token : { numeric, " +" + numeric, numeric + "suffix" }) {
                CAPTURE(token);
                check_rejected_by_all_readers(token);
            }
        }
    }
}

TEST_CASE("Activation readers accept every registered activation by name only")
{
    // 番号は効果を足すとずれるため、登録された発動でも番号での指定は受け付けない。
    for (const auto &activation : activation_info) {
        CAPTURE(activation.flag);
        check_accepted_by_all_readers(activation.flag, activation.index);
        const auto numeric = std::to_string(enum2i(activation.index));
        for (const auto &token : { numeric, " +" + numeric, numeric + "suffix" }) {
            CAPTURE(token);
            check_rejected_by_all_readers(token);
        }
    }
}

TEST_CASE("Activation registry covers all non-reserved IDs with unique names")
{
    REQUIRE_UNARY_FALSE(activation_info.empty());
    std::set<int> ids;
    std::set<std::string> names;
    for (const auto &activation : activation_info) {
        CAPTURE(activation.flag);
        CAPTURE(activation.index);
        CHECK_UNARY_FALSE(activation.flag.empty());
        CHECK_GT(activation.index, RandomArtActType::NONE);
        CHECK_LT(activation.index, RandomArtActType::MAX);
        CHECK_UNARY(ids.insert(enum2i(activation.index)).second);
        CHECK_UNARY(names.insert(activation.flag).second);
    }

    for (auto id = 1; id < enum2i(RandomArtActType::MAX); ++id) {
        CAPTURE(id);
        auto is_unused = false;
        for (const auto &[first, last] : unused_activation_ranges) {
            is_unused |= (id >= first) && (id <= last);
        }
        CHECK_EQ(ids.contains(id), !is_unused);
    }
}

TEST_CASE("Activation readers preserve missing activation and non-string errors")
{
    for (const auto &value : { nlohmann::json(), nlohmann::json(1), nlohmann::json(true) }) {
        CAPTURE(value);
        ActivationStateGuard guard;
        const auto data = make_item_with_activation(value);
        const auto expected = value.is_null() ? ParseErrorType::NONE : ParseErrorType::INVALID_TYPE;
        CHECK_EQ(test::to_error_code(read_record<BaseitemReader>(data)), expected);
        CHECK_EQ(test::to_error_code(read_record<ArtifactReader>(data)), expected);
        CHECK_EQ(test::to_error_code(read_record<EgoReader>(data)), expected);
    }
}

TEST_CASE("Activation reader guard restores existing artifact definitions")
{
    test::ArtifactListTestAccess outer_guard;
    auto &artifacts = ArtifactList::get_instance();
    const auto id = i2enum<FixedArtifactId>(42);
    ArtifactDefinition original;
    original.name = "Existing";
    original.act_idx = RandomArtActType::CRIMSON;
    original.flags.set(TR_ACTIVATE);
    artifacts.emplace(id, std::move(original));
    const auto *previous = std::addressof(artifacts.get_artifact(id));
    {
        ActivationStateGuard guard;
        CHECK_UNARY(artifacts.empty());
        auto data = make_item();
        data["activate"] = "BA_FIRE_4";
        // アーティファクトの元のベースアイテムは、先に読み込まれていなければならない。
        REQUIRE_UNARY(read_record<BaseitemReader>(data).has_value());
        REQUIRE_UNARY(read_record<ArtifactReader>(data).has_value());
        CHECK_EQ(artifacts.size(), 1);
    }
    REQUIRE_EQ(artifacts.size(), 1);
    const auto &restored = artifacts.get_artifact(id);
    CHECK_EQ(std::addressof(restored), previous);
    CHECK_EQ(restored.name, "Existing");
    CHECK_EQ(restored.act_idx, RandomArtActType::CRIMSON);
    CHECK_UNARY(restored.flags.has(TR_ACTIVATE));
}

TEST_CASE("read_activation preserves absent null invalid and unknown values")
{
    ScopedMessageCapture capture;
    const auto missing = nlohmann::json::object();
    REQUIRE_EQ(read_activation(get_json_value(missing, "activate")), RandomArtActType::NONE);
    REQUIRE_EQ(read_activation(nullptr), RandomArtActType::NONE);
    CHECK_UNARY(capture.messages().empty());
    for (const auto &value : { nlohmann::json(1), nlohmann::json(true), nlohmann::json::array(), nlohmann::json::object() }) {
        CHECK_EQ(read_activation(value).error(), ParseErrorType::INVALID_TYPE);
        CHECK_UNARY(capture.messages().empty());
    }
    const auto result = read_activation("UNKNOWN_ACTIVATION");
    REQUIRE_UNARY_FALSE(result);
    CHECK_EQ(result.error(), ParseErrorType::INVALID_FLAG);
    REQUIRE_EQ(capture.messages().size(), 1);
    CHECK_EQ(capture.messages().front(), fmt::format(_("未知の発動・フラグ '{}'。", "Unknown activation flag '{}'."), "UNKNOWN_ACTIVATION"));
}

TEST_CASE("read_activation accepts every registered name without diagnostics")
{
    ScopedMessageCapture capture;
    for (const auto &activation : activation_info) {
        CAPTURE(activation.flag);
        REQUIRE_GT(activation.index, RandomArtActType::NONE);
        CHECK_EQ(read_activation(activation.flag), activation.index);
    }
    CHECK_UNARY(capture.messages().empty());
}
