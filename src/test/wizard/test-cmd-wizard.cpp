/*!
 * @file test-cmd-wizard.cpp
 * @brief デバッグコマンド一覧のテスト
 */

#include "locale/language-switcher.h"
#include "term/screen-processor.h"
#include "term/z-term.h"
#include "test/scoped-input-term.h"
#include "util/finalizer.h"
#include "wizard/cmd-wizard.h"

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

const std::vector<std::string> &debug_menu_at_head()
{
    static const std::vector<std::string> lines = {
        _(" a) 全状態回復", " a) Restore all status"),
        _(" b) 現在のターゲットを引き寄せる", " b) Teleport target back"),
        _(" c) オブジェクト生成", " c) Create object"),
        _(" C) 固定アーティファクト生成", " C) Create fixed artifact"),
        _(" d) 全感知", " d) Detection all"),
        _(" D) 次元の扉", " D) Dimension door"),
        _(" e) 能力値変更", " e) Modify player status"),
        _(" E) 青魔法を全取得/エッセンスを全取得", " E) Learn all blue magics / Obtain all essences"),
        _(" f) *鑑定*", " f) *Idenfity*"),
        _(" F) 地形ID変更", " F) Modify feature type under player"),
        _(" G) ゲーム設定コマンドメニュー", " G) Modify game configurations"),
        _(" i) 鑑定", " i) Idenfity"),
        _(" I) アイテム設定コマンドメニュー", " I) Modify item configurations"),
        _(" j) 指定ダンジョン階にワープ", " j) Jump to floor depth of target dungeon"),
        _(" k) 指定ダメージ・半径0の指定属性のボールを自分に放つ", " k) Fire a zero ball to self"),
        _(" m) モンスター設定コマンドメニュー", " m) Modify monster configurations"),
        _(" M) 魔法の地図", " M) Magic mapping"),
        _(" o) オブジェクトの能力変更", " o) Modift object abilities"),
        _(" O) オプション設定をダンプ", " O) Dump current options"),
        _(" p) ショート・テレポート", " p) Phase door"),
        _(" P) プレイヤー設定変更メニュー", " P) Modify player configurations"),
        _(" r) カオスパトロンの報酬", " r) Get reward of chaos patron"),
        _(" t) テレポート", " t) Teleport self"),
        _(" u) 啓蒙(忍者以外)", " u) Wiz-lite all floor except Ninja"),
        _(" w) 啓蒙(忍者配慮)", " w) Wiz-lite all floor"),
        _(" x) 経験値を得る(指定可)", " x) Get experience"),
        _(" X) 所持品を初期状態に戻す", " X) Return inventory to initial"),
        _(" y) ダメージ100万・半径0の射撃のボールを放つ", " y) Cast missile ball had power a million"),
        _(" Y) 指定ダメージ・半径0の指定属性のボールを放つ", " Y) Cast zero ball had power a thousand"),
        _(" z) 近隣のモンスター消去", " z) Terminate near monsters"),
        _(" Z) フロアの全モンスター消去", " Z) Terminate all monsters in floor"),
        _(" @) 特殊スペルの発動", " @) Activate specified spells"),
        _(" \") スポイラーのダンプ", " \") Dump spoiler"),
        _(" ?) ヘルプ表示", " ?) Help"),
    };
    return lines;
}

std::vector<std::string> page_of(const int begin, const int count)
{
    const auto &lines = debug_menu_at_head();
    std::vector<std::string> page(lines.begin() + begin, lines.begin() + begin + count);
    page.emplace_back("-- more --");
    return page;
}

} // namespace

TEST_CASE("The debug command menu shows the command list at HEAD")
{
    test::ScopedInputTerm term;
    put_str("KEEP", 10, 0);
    const auto restore_hook = util::make_finalizer([] { term_inkey_wait_hook = nullptr; });
    term_inkey_wait_hook = push_menu_key;
    // 端末は 24 行。1 ページは term_height - 5 で 19 行。全 34 行なので 2 ページになる。
    constexpr int first_page_count = 19;

    SUBCASE("space shows the rest of the list and escape restores the screen")
    {
        shown_pages.clear();
        shown_prompts.clear();
        keys_left = " \033";
        do_cmd_debug(&term.player());

        REQUIRE_EQ(shown_pages.size(), 2);
        CHECK_EQ(shown_pages[0], page_of(0, first_page_count));
        CHECK_EQ(shown_pages[1], page_of(first_page_count, static_cast<int>(debug_menu_at_head().size()) - first_page_count));
        CHECK_EQ(term_what_cell(0, 10)->character.front(), 'K');
        CHECK_EQ(term_what_cell(1, 10)->character.front(), 'E');
        CHECK_EQ(term_what_cell(2, 10)->character.front(), 'E');
        CHECK_EQ(term_what_cell(3, 10)->character.front(), 'P');
    }

    SUBCASE("m opens the monster menu")
    {
        shown_pages.clear();
        shown_prompts.clear();
        keys_left = "m\033";
        do_cmd_debug(&term.player());

        REQUIRE_EQ(shown_pages.size(), 2);
        CHECK_EQ(shown_prompts[0], "Debug Command:");
        CHECK_EQ(shown_prompts[1], "Monster Command:");
        CHECK_NE(shown_pages[1].front().find(_("a) 睡眠を付与", "a) Grant sleep")), std::string::npos);
    }
}
