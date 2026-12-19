/*!
 * @file test-cfg-reader.cpp
 * @brief BGM・効果音の設定ファイル (.cfg) の読み込みのテスト
 */

#include "main/cfg-reader.h"
#include "test/temporary-json-files.h"

#include <doctest/doctest.h>

#include <map>
#include <string>
#include <utility>

namespace {

constexpr auto TEST_TYPE = 7;

//! 2 つまでのキーを持つセクションを作る
cfg_section make_section(bool *has_data = nullptr)
{
    return { "Sound", TEST_TYPE, [](int index) -> tl::optional<std::string> {
                if (index >= 2) {
                    return tl::nullopt;
                }
                return index == 0 ? "first" : "second";
            },
        has_data };
}

//! 決まった値を返す CfgValueGetter を作る
CfgValueGetter make_getter(std::map<std::pair<std::string, std::string>, std::string> values)
{
    return [values = std::move(values)](const std::string &section, const std::string &key) {
        const auto it = values.find({ section, key });
        return it == values.end() ? std::string() : it->second;
    };
}

}

TEST_CASE("CfgReader keeps only files that exist in the directory")
{
    test::TemporaryJsonFiles files;
    files.write_raw("a.wav", "");
    files.write_raw("b.wav", "");
    const CfgReader reader(files.directory, { "sound.cfg" });

    auto has_data = false;
    const auto data = reader.read_sections({ make_section(&has_data) },
        make_getter({ { { "Sound", "first" }, " missing.wav\ta.wav  " }, { { "Sound", "second" }, "missing.wav" } }));

    CHECK_UNARY(has_data);
    REQUIRE_UNARY(data.has_key(TEST_TYPE, 0));
    CHECK_EQ(data.get_rand(TEST_TYPE, 0), "a.wav");
    CHECK_UNARY_FALSE(data.has_key(TEST_TYPE, 1));
    CHECK_UNARY_FALSE(data.get_rand(TEST_TYPE, 1).has_value());
}

TEST_CASE("CfgReader chooses among the listed files")
{
    test::TemporaryJsonFiles files;
    files.write_raw("a.wav", "");
    files.write_raw("b.wav", "");
    const CfgReader reader(files.directory, { "sound.cfg" });

    const auto data = reader.read_sections({ make_section() }, make_getter({ { { "Sound", "second" }, "a.wav b.wav" } }));

    CHECK_UNARY_FALSE(data.has_key(TEST_TYPE, 0));
    REQUIRE_UNARY(data.has_key(TEST_TYPE, 1));

    // 選択に使う乱数は、ゲームの乱数生成器とは別の static な生成器で、実行ごとに種が変わる。
    // 両方のファイル名が現れることは、正しい実装でも保証できない。候補以外を返さないことだけを見る。
    for (auto i = 0; i < 64; ++i) {
        const auto filename = data.get_rand(TEST_TYPE, 1);
        REQUIRE_UNARY(filename.has_value());
        CAPTURE(*filename);
        CHECK_UNARY(*filename == "a.wav" || *filename == "b.wav");
    }
}

TEST_CASE("CfgReader does not set has_data without any file")
{
    test::TemporaryJsonFiles files;
    const CfgReader reader(files.directory, { "sound.cfg" });

    auto has_data = false;
    const auto data = reader.read_sections({ make_section(&has_data) }, make_getter({ { { "Sound", "first" }, "missing.wav" } }));

    CHECK_UNARY_FALSE(has_data);
    CHECK_UNARY_FALSE(data.has_key(TEST_TYPE, 0));
}

TEST_CASE("CfgReader uses the first cfg file that exists")
{
    test::TemporaryJsonFiles files;
    files.write_raw("sound.cfg", "");

    const CfgReader reader(files.directory, { "sound_debug.cfg", "sound.cfg" });
    CHECK_EQ(reader.get_cfg_path(), files.directory / "sound.cfg");

    files.write_raw("sound_debug.cfg", "");
    const CfgReader debug_reader(files.directory, { "sound_debug.cfg", "sound.cfg" });
    CHECK_EQ(debug_reader.get_cfg_path(), files.directory / "sound_debug.cfg");
}
