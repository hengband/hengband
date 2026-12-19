/*!
 * @file test-baseitem-definition.cpp
 * @brief ベースアイテム定義のテスト
 */

#include "artifact/random-art-effects.h"
#include "object-enchant/tr-types.h"
#include "system/baseitem/baseitem-definition.h"

#include <doctest/doctest.h>

#include <string>

TEST_CASE("BaseitemDefinition::clone_without_required_fields preserves only optional fields")
{
    BaseitemDefinition original;
    original.name = "Required name";
    original.init_symbol({ 7, '!' });
    original.bi_key = BaseitemKey(ItemKindType::POTION, 1);
    original.level = 12;
    original.weight = 13;
    original.cost = 14;
    original.text = "Flavor";
    original.flavor_name = "Unknown";
    original.pval = 1;
    original.ac = 2;
    original.damage_dice = Dice(3, 4);
    original.to_h = 5;
    original.to_d = 6;
    original.to_a = 7;
    for (size_t i = 0; i < original.alloc_tables.size(); ++i) {
        original.alloc_tables[i] = { static_cast<int>(i + 8), static_cast<short>(i + 9) };
    }
    original.act_idx = RandomArtActType::LIGHT;
    original.flags.set(TR_STR);
    original.gen_flags.set(ItemGenerationTraitType::INSTA_ART);
    original.natural_generation = false;
    original.easy_know = true;

    auto cloned = original.clone_without_required_fields();
    CHECK_UNARY(cloned.name.empty());
    CHECK_EQ(cloned.get_symbol(), DisplaySymbol{});
    CHECK_EQ(cloned.bi_key, BaseitemKey{});
    CHECK_EQ(cloned.level, 0);
    CHECK_EQ(cloned.weight, 0);
    CHECK_EQ(cloned.cost, 0);
    CHECK_EQ(cloned.text, original.text);
    CHECK_EQ(cloned.flavor_name, original.flavor_name);
    CHECK_EQ(cloned.pval, original.pval);
    CHECK_EQ(cloned.ac, original.ac);
    CHECK_EQ(cloned.damage_dice, original.damage_dice);
    CHECK_EQ(cloned.to_h, original.to_h);
    CHECK_EQ(cloned.to_d, original.to_d);
    CHECK_EQ(cloned.to_a, original.to_a);
    for (size_t i = 0; i < original.alloc_tables.size(); ++i) {
        CHECK_EQ(cloned.alloc_tables[i].level, original.alloc_tables[i].level);
        CHECK_EQ(cloned.alloc_tables[i].chance, original.alloc_tables[i].chance);
    }
    CHECK_EQ(cloned.act_idx, original.act_idx);
    CHECK_EQ(cloned.flags, original.flags);
    CHECK_EQ(cloned.gen_flags, original.gen_flags);
    CHECK_EQ(cloned.natural_generation, original.natural_generation);
    CHECK_EQ(cloned.easy_know, original.easy_know);

    cloned.text = "Changed";
    cloned.flavor_name = "Changed";
    cloned.alloc_tables[0] = { 20, 21 };
    cloned.flags.set(TR_DEX);
    cloned.gen_flags.clear();
    cloned.natural_generation = true;
    CHECK_EQ(original.name, "Required name");
    CHECK_EQ(original.get_symbol(), DisplaySymbol(7, '!'));
    CHECK_EQ(original.bi_key, BaseitemKey(ItemKindType::POTION, 1));
    CHECK_EQ(original.level, 12);
    CHECK_EQ(original.weight, 13);
    CHECK_EQ(original.cost, 14);
    CHECK_EQ(original.text, "Flavor");
    CHECK_EQ(original.flavor_name, "Unknown");
    CHECK_EQ(original.alloc_tables[0].level, 8);
    CHECK_EQ(original.alloc_tables[0].chance, 9);
    CHECK_UNARY_FALSE(original.flags.has(TR_DEX));
    CHECK_UNARY(original.gen_flags.has(ItemGenerationTraitType::INSTA_ART));
    CHECK_UNARY_FALSE(original.natural_generation);
}

TEST_CASE("BaseitemDefinition::has_allocation requires a positive sum of chances")
{
    BaseitemDefinition baseitem;
    CHECK_UNARY_FALSE(baseitem.has_allocation());
    baseitem.alloc_tables[0] = { 5, 0 };
    CHECK_UNARY_FALSE(baseitem.has_allocation());
    baseitem.alloc_tables[3] = { 10, 1 };
    CHECK_UNARY(baseitem.has_allocation());
}

/*!
 * @brief 知識の一覧の候補は、生成情報を持つか、自然生成しないことが明示されたもの
 * @details 生成情報も natural_generation: false も持たないもの (INSTA_ART の本体など) は候補にしない。
 */
TEST_CASE("BaseitemDefinition::is_knowledge_candidate accepts allocations or natural_generation false")
{
    BaseitemDefinition baseitem;
    CHECK_UNARY(baseitem.natural_generation);
    CHECK_UNARY_FALSE(baseitem.is_knowledge_candidate());
    baseitem.natural_generation = false;
    CHECK_UNARY(baseitem.is_knowledge_candidate());
    baseitem.natural_generation = true;
    baseitem.alloc_tables[0] = { 5, 1 };
    CHECK_UNARY(baseitem.is_knowledge_candidate());
}

TEST_CASE("BaseitemDefinition::stripped_name removes trailing tilde and hash")
{
    BaseitemDefinition baseitem;

    baseitem.name = "Potion~";
    CHECK_EQ(baseitem.stripped_name(), "Potion ");

    baseitem.name = "Statue#";
    CHECK_EQ(baseitem.stripped_name(), "Statue ");
}

TEST_CASE("BaseitemDefinition::stripped_name removes both leading and trailing tilde and hash")
{
    BaseitemDefinition baseitem;

    baseitem.name = "#Statue#";
    CHECK_EQ(baseitem.stripped_name(), "Statue ");

    baseitem.name = "~Potion~";
    CHECK_EQ(baseitem.stripped_name(), "Potion ");
}

TEST_CASE("BaseitemDefinition::stripped_name keeps spaces between words")
{
    BaseitemDefinition baseitem;

    baseitem.name = "& Ration~ of Food";
    CHECK_EQ(baseitem.stripped_name(), "Ration of Food ");

    baseitem.name = "[Conjurings & Tricks]";
    CHECK_EQ(baseitem.stripped_name(), "[Conjurings & Tricks] ");
}

#ifdef JP
TEST_CASE("BaseitemDefinition::stripped_name removes a hash following a multibyte character")
{
    /*
     * 多バイト文字 (ル) の後続のバイトを読み飛ばしたうえで、その直後の '#' を空白にすることを確かめる。
     * テストデータは16進エスケープで書く (src/test/README.md を参照)。
     */
    const std::string ru = "\xe3\x83\xab"; // ル (UTF-8)
    BaseitemDefinition baseitem;
    baseitem.name = ru + "#";
    CHECK_EQ(baseitem.stripped_name(), ru + " ");
}

#endif
