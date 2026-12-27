/*!
 * @file wizard-monster-modifier.cpp
 * @brief モンスター設定のデバッグメニュー
 */

#include "wizard/wizard-monster-modifier.h"
#include "core/asking-player.h"
#include "io/input-key-requester.h"
#include "locale/language-switcher.h"
#include "monster/monster-timed-effects.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "util/enum-converter.h"
#include "util/int-char-converter.h"
#include "view/display-messages.h"
#include "wizard/wizard-monster-timed-effect.h"
#include "wizard/wizard-monster-unique.h"
#include "wizard/wizard-spells.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fmt/format.h>
#include <string>
#include <string_view>
#include <tl/optional.hpp>
#include <variant>

namespace {

enum class MonsterAction : uint8_t {
    SUMMON_HORDE,
    SUMMON_SPECIFIC,
    SUMMON_PET,
    SUMMON_CLONE,
    GENERATE_FLOOR,
    SUMMON_FLOOR,
    GENERATE_UNIQUE,
    SUMMON_UNIQUE,
};

struct TimedEffectMenuLine {
    char symbol;
    MonsterTimedEffect effect;
    bool clears;

    std::string format_caption() const;
    void run(PlayerType *player_ptr) const;
};

struct MonsterActionMenuLine {
    char symbol;
    MonsterAction action;
    std::string_view description;

    std::string format_caption() const;
    void run(PlayerType *player_ptr) const;
};

using MonsterDebugMenuLine = std::variant<TimedEffectMenuLine, MonsterActionMenuLine>;

constexpr auto monster_debug_menu = std::to_array({
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'a', MonsterTimedEffect::SLEEP, false } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'A', MonsterTimedEffect::SLEEP, true } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'b', MonsterTimedEffect::FAST, false } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'B', MonsterTimedEffect::FAST, true } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'c', MonsterTimedEffect::SLOW, false } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'C', MonsterTimedEffect::SLOW, true } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'd', MonsterTimedEffect::STUN, false } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'D', MonsterTimedEffect::STUN, true } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'e', MonsterTimedEffect::CONFUSION, false } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'E', MonsterTimedEffect::CONFUSION, true } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'f', MonsterTimedEffect::FEAR, false } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'F', MonsterTimedEffect::FEAR, true } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'g', MonsterTimedEffect::INVULNERABILITY, false } },
    MonsterDebugMenuLine{ TimedEffectMenuLine{ 'G', MonsterTimedEffect::INVULNERABILITY, true } },
    MonsterDebugMenuLine{ MonsterActionMenuLine{ 'h', MonsterAction::SUMMON_HORDE, _("モンスターの群れ生成", "Summon monsters") } },
    MonsterDebugMenuLine{ MonsterActionMenuLine{ 'i', MonsterAction::SUMMON_SPECIFIC, _("指定モンスター生成", "Summon target monster") } },
    MonsterDebugMenuLine{ MonsterActionMenuLine{ 'j', MonsterAction::SUMMON_PET, _("指定モンスターをペットとして生成", "Summon target monster as pet") } },
    MonsterDebugMenuLine{ MonsterActionMenuLine{ 'k', MonsterAction::SUMMON_CLONE, _("指定モンスターをクローンとして生成", "Summon target monster as clone") } },
    MonsterDebugMenuLine{ MonsterActionMenuLine{ 'l', MonsterAction::GENERATE_FLOOR, _("フロア相当のモンスター生成", "Generate monsters for this floor") } },
    MonsterDebugMenuLine{ MonsterActionMenuLine{ 'L', MonsterAction::SUMMON_FLOOR, _("フロア相当のモンスター召喚", "Summon monsters for this floor") } },
    MonsterDebugMenuLine{ MonsterActionMenuLine{ 'm', MonsterAction::GENERATE_UNIQUE, _("フロア相当のユニーク生成", "Generate unique monsters for this floor") } },
    MonsterDebugMenuLine{ MonsterActionMenuLine{ 'M', MonsterAction::SUMMON_UNIQUE, _("フロア相当のユニーク召喚", "Summon unique monsters for this floor") } },
});

constexpr auto menu_line_count = static_cast<int>(monster_debug_menu.size());

int repeat_count()
{
    const auto requested = command_arg == 0 ? 1 : static_cast<int>(command_arg);
    return std::clamp(requested, 1, 999);
}

std::string effect_text(const MonsterTimedEffect effect, const bool clears)
{
    const auto &label = effect_type_to_label.at(effect);
    return clears ? fmt::format(_("{}を解除", "Clear {}"), label) : fmt::format(_("{}を付与", "Grant {}"), label);
}

/*!
 * @brief メニューに出す効果の文言を返す
 * @return 付与または解除の文言
 */
std::string TimedEffectMenuLine::format_caption() const
{
    return effect_text(this->effect, this->clears);
}

/*!
 * @brief この行の時限効果を、視界内のモンスターへ付ける
 * @param player_ptr プレイヤーへの参照ポインタ
 */
void TimedEffectMenuLine::run(PlayerType *player_ptr) const
{
    grant_monster_timed_effect(player_ptr, this->effect, this->clears);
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
    case MonsterAction::GENERATE_UNIQUE:
        place_floor_unique_monsters(player_ptr, UniqueMonsterPlacement::GENERATE);
        return;
    case MonsterAction::SUMMON_UNIQUE:
        place_floor_unique_monsters(player_ptr, UniqueMonsterPlacement::SUMMON);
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
        const auto symbol = std::visit([](const auto &entry) { return entry.symbol; }, line);
        const auto caption = std::visit([](const auto &entry) { return entry.format_caption(); }, line);
        put_str(fmt::format("{}) {}", symbol, caption), row++, 15);
    }

    if (max_page > 1) {
        put_str("-- more --", row, 15);
    }
}

tl::optional<MonsterDebugMenuLine> menu_line_of(const char symbol)
{
    for (const auto &line : monster_debug_menu) {
        const auto line_symbol = std::visit([](const auto &entry) { return entry.symbol; }, line);
        if (line_symbol == symbol) {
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

        std::visit([player_ptr](const auto &entry) { entry.run(player_ptr); }, *chosen);
        return;
    }
}
