#pragma once

#include "system/angband.h"
#include <fmt/base.h>
#include <string>
#include <string_view>

enum class MonsterAbilityType;

struct lore_type;
class PlayerType;
std::string get_skill_damage(PlayerType *player_ptr, lore_type *lore_ptr, MonsterAbilityType ms_type);

/*!
 * @brief モンスターの能力の、思い出に載せる名前と色
 * @details 名前の書式の {} には、ダメージを伴う能力ならダメージを入れる (知らなければ空にする)
 */
struct MonsterAbilityLabel {
    using Format = fmt::format_string<std::string_view>;

    // 書式の型は既定のコンストラクタを持たないので、集成体にせずコンストラクタを定義する (MSVC の警告 C4623 を避ける)
    MonsterAbilityLabel(MonsterAbilityType ability_type, Format label_format, byte label_color)
        : ability(ability_type)
        , format(label_format)
        , color(label_color)
    {
    }

    MonsterAbilityType ability;
    Format format;
    byte color;
};

std::string format_ability_label(PlayerType *player_ptr, lore_type *lore_ptr, MonsterAbilityType ability, MonsterAbilityLabel::Format format);
void add_lore_of_damage_skill(PlayerType *player_ptr, lore_type *lore_ptr, MonsterAbilityType ms_type, MonsterAbilityLabel::Format msg, byte color);
void set_flags_for_full_knowledge(lore_type *lore_ptr);
