/*!
 * @file test-item-flag-reader.cpp
 * @brief アイテムの定義に共通するフラグ名の読み込み (grab_one_item_flag・grab_one_item_flag_or_report) のテスト
 *
 * 各読み込み処理が渡す実際の文言は、test-artifact-reader.cpp・test-baseitem-reader.cpp・test-ego-reader.cpp で扱う。
 */

#include "definitions-reader/item-flag-reader.h"
#include "object-enchant/tr-flags.h"
#include "object-enchant/tr-types.h"
#include "object-enchant/trg-types.h"
#include "util/flag-group.h"
#include "view/display-messages.h"
#include <doctest/doctest.h>

TEST_CASE("grab_one_item_flag sets a flag found in the item flag table")
{
    TrFlags flags{};
    EnumClassFlagGroup<ItemGenerationTraitType> gen_flags;
    ScopedMessageCapture diagnostics;
    CHECK_UNARY(grab_one_item_flag(flags, gen_flags, "STR"));
    CHECK_UNARY(flags.has(TR_STR));
    CHECK_EQ(flags.count(), 1);
    CHECK_UNARY_FALSE(gen_flags.any());
    CHECK_UNARY(diagnostics.messages().empty());
}

TEST_CASE("grab_one_item_flag sets a flag found in the generation flag table")
{
    TrFlags flags{};
    EnumClassFlagGroup<ItemGenerationTraitType> gen_flags;
    ScopedMessageCapture diagnostics;
    CHECK_UNARY(grab_one_item_flag(flags, gen_flags, "INSTA_ART"));
    CHECK_UNARY(gen_flags.has(ItemGenerationTraitType::INSTA_ART));
    CHECK_EQ(gen_flags.count(), 1);
    CHECK_UNARY_FALSE(flags.any());
    CHECK_UNARY(diagnostics.messages().empty());
}

TEST_CASE("grab_one_item_flag keeps the flags already set")
{
    TrFlags flags{ TR_DEX };
    EnumClassFlagGroup<ItemGenerationTraitType> gen_flags{ ItemGenerationTraitType::CURSED };
    CHECK_UNARY(grab_one_item_flag(flags, gen_flags, "STR"));
    CHECK_UNARY(grab_one_item_flag(flags, gen_flags, "INSTA_ART"));
    CHECK_UNARY(flags.has(TR_DEX));
    CHECK_UNARY(flags.has(TR_STR));
    CHECK_EQ(flags.count(), 2);
    CHECK_UNARY(gen_flags.has(ItemGenerationTraitType::CURSED));
    CHECK_UNARY(gen_flags.has(ItemGenerationTraitType::INSTA_ART));
    CHECK_EQ(gen_flags.count(), 2);
}

TEST_CASE("grab_one_item_flag rejects an unknown name without setting or printing anything")
{
    TrFlags flags{ TR_DEX };
    EnumClassFlagGroup<ItemGenerationTraitType> gen_flags{ ItemGenerationTraitType::CURSED };
    ScopedMessageCapture diagnostics;
    for (const auto *name : { "UNKNOWN_FLAG", "", "str", "STR ", "insta_art" }) {
        CAPTURE(name);
        CHECK_UNARY_FALSE(grab_one_item_flag(flags, gen_flags, name));
    }
    CHECK_UNARY(flags.has(TR_DEX));
    CHECK_EQ(flags.count(), 1);
    CHECK_UNARY(gen_flags.has(ItemGenerationTraitType::CURSED));
    CHECK_EQ(gen_flags.count(), 1);
    CHECK_UNARY(diagnostics.messages().empty());
}

TEST_CASE("grab_one_item_flag_or_report sets a found flag without printing anything")
{
    TrFlags flags{};
    EnumClassFlagGroup<ItemGenerationTraitType> gen_flags;
    ScopedMessageCapture diagnostics;
    CHECK_UNARY(grab_one_item_flag_or_report(flags, gen_flags, "STR", "Unknown test flag '{}'."));
    CHECK_UNARY(grab_one_item_flag_or_report(flags, gen_flags, "INSTA_ART", "Unknown test flag '{}'."));
    CHECK_UNARY(flags.has(TR_STR));
    CHECK_EQ(flags.count(), 1);
    CHECK_UNARY(gen_flags.has(ItemGenerationTraitType::INSTA_ART));
    CHECK_EQ(gen_flags.count(), 1);
    CHECK_UNARY(diagnostics.messages().empty());
}

TEST_CASE("grab_one_item_flag_or_report prints the given message once for an unknown name")
{
    TrFlags flags{ TR_DEX };
    EnumClassFlagGroup<ItemGenerationTraitType> gen_flags{ ItemGenerationTraitType::CURSED };
    ScopedMessageCapture diagnostics;
    CHECK_UNARY_FALSE(grab_one_item_flag_or_report(flags, gen_flags, "UNKNOWN_FLAG", "Unknown test flag '{}'."));
    REQUIRE_EQ(diagnostics.messages().size(), 1);
    CHECK_EQ(diagnostics.messages()[0], "Unknown test flag 'UNKNOWN_FLAG'.");
    CHECK_UNARY(flags.has(TR_DEX));
    CHECK_EQ(flags.count(), 1);
    CHECK_UNARY(gen_flags.has(ItemGenerationTraitType::CURSED));
    CHECK_EQ(gen_flags.count(), 1);
}
