/*!
 * @file test-wizard-monster-modifier.cpp
 * @brief モンスター設定メニューのテスト
 */

#include "locale/language-switcher.h"
#include "term/screen-processor.h"
#include "term/z-term.h"
#include "test/scoped-input-term.h"
#include "util/finalizer.h"
#include "wizard/wizard-monster-modifier.h"

#include <doctest/doctest.h>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::vector<std::vector<std::string>> shown_pages;
std::vector<std::string> shown_prompts;
std::string_view keys_left;

std::string read_from(const int y, const int x_start)
{
    const auto &[width, height] = term_get_size();
    (void)height;
    std::string line;
    for (auto x = x_start; x < width; ++x) {
        line.append(term_what_cell(x, y)->character.view());
    }

    while (!line.empty() && ((line.back() == ' ') || (line.back() == '\t') || (line.back() == '\0'))) {
        line.pop_back();
    }

    return line;
}

void push_menu_key()
{
    std::vector<std::string> page;
    const auto &[width, height] = term_get_size();
    (void)width;
    for (auto y = 1; y < height; ++y) {
        const auto entry = read_from(y, 15);
        if (!entry.empty()) {
            page.push_back(entry);
        }
    }

    shown_pages.push_back(std::move(page));
    shown_prompts.push_back(read_from(0, 0));
    REQUIRE_UNARY_FALSE(keys_left.empty());
    REQUIRE_EQ(term_key_push(keys_left.front()), 0);
    keys_left.remove_prefix(1);
}

const std::vector<std::string> &menu_at_head()
{
    static const std::vector<std::string> lines = {
        _("a) 睡眠を付与", "a) Grant sleep"),
        _("A) 睡眠を解除", "A) Clear sleep"),
        _("b) 加速を付与", "b) Grant haste"),
        _("B) 加速を解除", "B) Clear haste"),
        _("c) 減速を付与", "c) Grant slow"),
        _("C) 減速を解除", "C) Clear slow"),
        _("d) 朦朧を付与", "d) Grant stun"),
        _("D) 朦朧を解除", "D) Clear stun"),
        _("e) 混乱を付与", "e) Grant confuse"),
        _("E) 混乱を解除", "E) Clear confuse"),
        _("f) 恐怖を付与", "f) Grant scare"),
        _("F) 恐怖を解除", "F) Clear scare"),
        _("g) 無敵を付与", "g) Grant invulnerable"),
        _("G) 無敵を解除", "G) Clear invulnerable"),
        _("h) モンスターの群れ生成", "h) Summon monsters"),
        _("i) 指定モンスター生成", "i) Summon target monster"),
        _("j) 指定モンスターをペットとして生成", "j) Summon target monster as pet"),
        _("k) 指定モンスターをクローンとして生成", "k) Summon target monster as clone"),
        _("l) フロア相当のモンスター生成", "l) Generate monsters for this floor"),
        _("L) フロア相当のモンスター召喚", "L) Summon monsters for this floor"),
        _("m) フロア相当のユニーク生成", "m) Generate unique monsters for this floor"),
        _("M) フロア相当のユニーク召喚", "M) Summon unique monsters for this floor"),
    };
    return lines;
}

std::vector<std::string> page_of(const int begin, const int count)
{
    const auto &lines = menu_at_head();
    std::vector<std::string> page(lines.begin() + begin, lines.begin() + begin + count);
    page.emplace_back("-- more --");
    return page;
}

} // namespace

TEST_CASE("The monster debug menu shows the command list at HEAD")
{
    test::ScopedInputTerm term;
    put_str("KEEP", 10, 0);
    const auto restore_hook = util::make_finalizer([] { term_inkey_wait_hook = nullptr; });
    term_inkey_wait_hook = push_menu_key;
    // 端末は 24 行。1 ページは term_height - 5 で 19 行。全 22 行なので 2 ページになる。
    constexpr int first_page_count = 19;

    SUBCASE("space shows the rest of the list and escape restores the screen")
    {
        shown_pages.clear();
        shown_prompts.clear();
        keys_left = " \033";
        wizard_monster_modifier(&term.player());

        REQUIRE_EQ(shown_pages.size(), 2);
        CHECK_EQ(shown_pages[0], page_of(0, first_page_count));
        CHECK_EQ(shown_pages[1], page_of(first_page_count, static_cast<int>(menu_at_head().size()) - first_page_count));
        CHECK_EQ(term_what_cell(0, 10)->character.front(), 'K');
        CHECK_EQ(term_what_cell(1, 10)->character.front(), 'E');
        CHECK_EQ(term_what_cell(2, 10)->character.front(), 'E');
        CHECK_EQ(term_what_cell(3, 10)->character.front(), 'P');
    }

    SUBCASE("a runs sleep grant and escape cancels the turn prompt")
    {
        shown_pages.clear();
        shown_prompts.clear();
        keys_left = "a\033";
        wizard_monster_modifier(&term.player());

        REQUIRE_EQ(shown_pages.size(), 2);
        CHECK_EQ(shown_pages[0], page_of(0, first_page_count));
        CHECK_NE(shown_prompts[1].find(_("ターン数", "Turns")), std::string::npos);
    }
}
