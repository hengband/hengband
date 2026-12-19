/*!
 * @file wizard-monster-modifier.cpp
 * @brief モンスター設定のデバッグメニュー
 */

#include "wizard/wizard-monster-modifier.h"
#include "core/asking-player.h"
#include "io/input-key-requester.h"
#include "locale/language-switcher.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "util/enum-converter.h"
#include "util/int-char-converter.h"
#include "view/display-messages.h"
#include "wizard/wizard-spells.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fmt/format.h>
#include <string>
#include <string_view>
#include <tl/optional.hpp>

namespace {

enum class MonsterAction : uint8_t {
    SUMMON_HORDE,
    SUMMON_SPECIFIC,
    SUMMON_PET,
    SUMMON_CLONE,
    GENERATE_FLOOR,
    SUMMON_FLOOR,
};

struct MonsterActionMenuLine {
    char symbol;
    MonsterAction action;
    std::string_view description;

    std::string format_caption() const;
    void run(PlayerType *player_ptr) const;
};

constexpr std::array monster_debug_menu = {
    MonsterActionMenuLine{ 'h', MonsterAction::SUMMON_HORDE, _("モンスターの群れ生成", "Summon monsters") },
    MonsterActionMenuLine{ 'i', MonsterAction::SUMMON_SPECIFIC, _("指定モンスター生成", "Summon target monster") },
    MonsterActionMenuLine{ 'j', MonsterAction::SUMMON_PET, _("指定モンスターをペットとして生成", "Summon target monster as pet") },
    MonsterActionMenuLine{ 'k', MonsterAction::SUMMON_CLONE, _("指定モンスターをクローンとして生成", "Summon target monster as clone") },
    MonsterActionMenuLine{ 'l', MonsterAction::GENERATE_FLOOR, _("フロア相当のモンスター生成", "Generate monsters for this floor") },
    MonsterActionMenuLine{ 'L', MonsterAction::SUMMON_FLOOR, _("フロア相当のモンスター召喚", "Summon monsters for this floor") },
};

constexpr auto menu_line_count = static_cast<int>(monster_debug_menu.size());

int repeat_count()
{
    const auto requested = command_arg == 0 ? 1 : static_cast<int>(command_arg);
    return std::clamp(requested, 1, 999);
}

/*!
 * @brief メニューに出す操作の文言を返す
 * @return 行が持つ文字列
 */
std::string MonsterActionMenuLine::format_caption() const
{
    return std::string(this->description);
}

/*!
 * @brief この行の生成または召喚を実行する
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void MonsterActionMenuLine::run(PlayerType *player_ptr) const
{
    switch (this->action) {
    case MonsterAction::SUMMON_HORDE:
        wiz_summon_horde(player_ptr);
        return;
    case MonsterAction::SUMMON_SPECIFIC:
        wiz_summon_specific_monster(player_ptr, i2enum<MonraceId>(command_arg));
        return;
    case MonsterAction::SUMMON_PET:
        wiz_summon_pet(player_ptr, i2enum<MonraceId>(command_arg));
        return;
    case MonsterAction::SUMMON_CLONE:
        wiz_summon_clone(player_ptr, i2enum<MonraceId>(command_arg));
        return;
    case MonsterAction::GENERATE_FLOOR:
        wiz_generate_random_monster(player_ptr, repeat_count());
        return;
    case MonsterAction::SUMMON_FLOOR:
        wiz_summon_random_monster(player_ptr, repeat_count());
        return;
    }
}

void display_monster_debug_menu(const int page, const int page_size, const int max_page)
{
    for (int y = 1; y < page_size + 3; y++) {
        term_erase(14, y, 64);
    }

    int row = 1;
    for (int i = 0; i < page_size; i++) {
        const auto index = page * page_size + i;
        if (index >= menu_line_count) {
            break;
        }

        const auto &line = monster_debug_menu[index];
        put_str(fmt::format("{}) {}", line.symbol, line.format_caption()), row++, 15);
    }

    if (max_page > 1) {
        put_str("-- more --", row, 15);
    }
}

tl::optional<MonsterActionMenuLine> menu_line_of(const char symbol)
{
    for (const auto &line : monster_debug_menu) {
        if (line.symbol == symbol) {
            return line;
        }
    }

    return tl::nullopt;
}

bool is_page_key(const char symbol)
{
    return (symbol == ' ') || (symbol == '<') || (symbol == '>') || (symbol == KTRL('a'));
}

}

/*!
 * @brief モンスターのデバッグサブメニューを開く
 * @param player_ptr プレイヤーへの参照ポインタ
 * @details ページ送りはデバッグメニュー本体と同じく空白、<、>、Ctrl+A。ESC と改行で閉じる。
 */
void wizard_monster_modifier(PlayerType *player_ptr)
{
    const auto &[term_width, term_height] = term_get_size();
    (void)term_width;
    const auto page_size = std::max(1, term_height - 5);
    const auto max_page = (menu_line_count + page_size - 1) / page_size;
    int page = 0;
    while (true) {
        screen_save();
        display_monster_debug_menu(page, page_size, max_page);
        const auto command = input_command("Monster Command: ");
        screen_load();
        const auto symbol = command.value_or(ESCAPE);
        if ((symbol == ESCAPE) || (symbol == '\n') || (symbol == '\r')) {
            return;
        }

        if (is_page_key(symbol)) {
            page = (page + 1) % max_page;
            continue;
        }

        const auto chosen = menu_line_of(symbol);
        if (!chosen) {
            msg_print("That is not a valid debug command.");
            return;
        }

        chosen->run(player_ptr);
        return;
    }
}
