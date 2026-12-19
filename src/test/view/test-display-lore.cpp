/*!
 * @file test-display-lore.cpp
 * @brief モンスターの思い出の表示のテスト
 */

#include "lore/lore-output-factory.h"
#include "lore/lore-util.h"
#include "monster-race/race-kind-flags.h"
#include "monster-race/race-sex.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "test/string-helpers.h"
#include "test/system/monrace-list-test-access.h"
#include "test/system/monrace-records-test-access.h"
#include "util/enum-converter.h"
#include "view/display-lore.h"
#include <cstdint>
#include <doctest/doctest.h>
#include <string>
#include <string_view>

namespace {

#ifdef JP
const auto TAG_UNIQUE = test::cat("[", "\xe3\x83\xa6\xe3\x83\x8b\xe3\x83\xbc\xe3\x82\xaf", "]"); //!< [ユニーク]
const auto TAG_MALE = test::cat("[", "\xe7\x94\xb7\xe6\x80\xa7", "]"); //!< [男性]
const auto TAG_FEMALE = test::cat("[", "\xe5\xa5\xb3\xe6\x80\xa7", "]"); //!< [女性]
#else
const std::string TAG_UNIQUE = "[UNIQ]";
const std::string TAG_MALE = "[male]";
const std::string TAG_FEMALE = "[female]";
#endif

// 種族の性別から思い出の性別を決める処理を通して、表示までを確かめる
std::string kind_tags_of(MonsterSex sex, bool is_unique = false)
{
    MonraceList::get_instance().get_monrace(static_cast<MonraceId>(1)).init_sex(static_cast<uint32_t>(enum2i(sex)));
    std::string text;
    const auto output = LoreOutputFactory::create_text(text);
    lore_type lore(static_cast<MonraceId>(1), MONSTER_LORE_NORMAL, *output);
    REQUIRE_EQ(lore.msex, sex);
    if (is_unique) {
        lore.kind_flags.set(MonsterKindType::UNIQUE);
    }

    display_monster_kind_tags(&lore);
    return text;
}

}

TEST_CASE("display_monster_kind_tags shows the sex of the monster")
{
    test::MonraceListTestAccess monraces;
    test::MonraceRecordsTestAccess records;
    MonraceList::get_instance().emplace(static_cast<MonraceId>(1));

    CHECK_EQ(kind_tags_of(MonsterSex::MALE), test::cat(TAG_MALE, "\n"));
    CHECK_EQ(kind_tags_of(MonsterSex::FEMALE), test::cat(TAG_FEMALE, "\n"));
    CHECK_EQ(kind_tags_of(MonsterSex::NONE), "\n");

    // ユニークでは性別をユニークのタグの直後に表示する
    CHECK_EQ(kind_tags_of(MonsterSex::MALE, true), test::cat(TAG_UNIQUE, TAG_MALE, "\n"));
    CHECK_EQ(kind_tags_of(MonsterSex::FEMALE, true), test::cat(TAG_UNIQUE, TAG_FEMALE, "\n"));
    CHECK_EQ(kind_tags_of(MonsterSex::NONE, true), test::cat(TAG_UNIQUE, "\n"));
}
