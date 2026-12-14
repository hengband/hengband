/*!
 * @file display-lore-magics.cpp
 * @brief モンスターの思い出のうち、魔法の表示
 */

#include "view/display-lore-magics.h"
#include "lore/lore-util.h"
#include "lore/magic-types-setter.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "util/string-processor.h"
#include <array>
#include <fmt/format.h>
#include <span>

void display_monster_breath(lore_type *lore_ptr)
{
    lore_ptr->breath = false;
    if (lore_ptr->lore_msgs.empty()) {
        return;
    }

    lore_ptr->breath = true;
    lore_ptr->output.write(fmt::format(_("{}は", "{}"), str_upcase_first(Who::who(lore_ptr->msex))));
    for (int n = 0; const auto &[msg, color] : lore_ptr->lore_msgs) {
#ifdef JP
        if (n != 0) {
            lore_ptr->output.write("や");
        }
#else
        if (n == 0) {
            lore_ptr->output.write(" may breathe ");
        } else if (n < std::ssize(lore_ptr->lore_msgs) - 1) {
            lore_ptr->output.write(", ");
        } else {
            lore_ptr->output.write(" or ");
        }
#endif
        lore_ptr->output.write(color, msg);
        n++;
    }

#ifdef JP
    lore_ptr->output.write("のブレスを吐くことがある");
#endif
}

void display_monster_magic_types(lore_type *lore_ptr)
{
    lore_ptr->magic = false;
    if (lore_ptr->lore_msgs.empty()) {
        return;
    }

    lore_ptr->magic = true;
    if (lore_ptr->breath) {
        lore_ptr->output.write(_("、なおかつ", ", and is also"));
    } else {
        lore_ptr->output.write(fmt::format(_("{}は", "{} is"), str_upcase_first(Who::who(lore_ptr->msex))));
    }

#ifdef JP
    if (lore_ptr->behavior_flags.has(MonsterBehaviorType::SMART)) {
        lore_ptr->output.write(TERM_YELLOW, "的確に");
    }

    lore_ptr->output.write("魔法を使うことができ、");
#else
    lore_ptr->output.write(" magical, casting spells");
    if (lore_ptr->behavior_flags.has(MonsterBehaviorType::SMART)) {
        lore_ptr->output.write(TERM_YELLOW, " intelligently");
    }
#endif

    for (int n = 0; const auto &[msg, color] : lore_ptr->lore_msgs) {
#ifdef JP
        if (n != 0) {
            lore_ptr->output.write("、");
        }
#else
        if (n == 0) {
            lore_ptr->output.write(" which ");
        } else if (n < std::ssize(lore_ptr->lore_msgs) - 1) {
            lore_ptr->output.write(", ");
        } else {
            lore_ptr->output.write(" or ");
        }
#endif
        lore_ptr->output.write(color, msg);
        n++;
    }

#ifdef JP
    lore_ptr->output.write("の呪文を唱えることがある");
#endif
}

void display_mosnter_magic_possibility(lore_type *lore_ptr)
{
    if (!lore_ptr->breath && !lore_ptr->magic && !lore_ptr->shoot && !lore_ptr->rocket) {
        return;
    }

    const auto seen_spell_kinds = lore_ptr->record->get_seen_spell_kinds_count();
    int n = lore_ptr->monrace->freq_spell;
    if (seen_spell_kinds > 100 || lore_ptr->know_everything) {
        lore_ptr->output.write(fmt::format(_("(確率:1/{})", "; 1 time in {}"), 100 / n));
    } else if (lore_ptr->record->has_seen_spell()) {
        n = ((n + 9) / 10) * 10;
        lore_ptr->output.write(fmt::format(_("(確率:約1/{})", "; about 1 time in {}"), 100 / n));
    }

    lore_ptr->output.write(_("。", ".  "));
}

namespace {
enum class FlagState {
    HAVE,
    ABSENT,
    UNKNOWN
};

static FlagState get_ability_state(lore_type *lore_ptr, MonsterAbilityType flag)
{
    const bool fully_known = lore_ptr->know_everything || lore_ptr->is_details_known();
    if (fully_known) {
        return lore_ptr->monrace->ability_flags.has(flag) ? FlagState::HAVE : FlagState::ABSENT;
    }
    return lore_ptr->record->has_known_ability(flag) ? FlagState::HAVE : FlagState::UNKNOWN;
}

static std::string mind_tag(const lore_type *lore_ptr)
{
    const bool fully_known = lore_ptr->know_everything || lore_ptr->is_details_known();
    const auto &flags = fully_known ? lore_ptr->monrace->behavior_flags : lore_ptr->record->get_known_habits();

    const bool has_smart = flags.has(MonsterBehaviorType::SMART);
    const bool has_stupid = flags.has(MonsterBehaviorType::STUPID);

    if (has_smart && has_stupid) {
        return _("[聡明][愚昧]", "[SMART][STUPID]");
    }
    if (has_smart) {
        return _("[聡明]", "[SMART]");
    }
    if (has_stupid) {
        return _("[愚昧]", "[STUPID]");
    }

    return fully_known ? "---" : "???";
}

static std::string rate_tag(const lore_type *lore_ptr)
{
    const auto seen_spell_kinds = lore_ptr->record->get_seen_spell_kinds_count();
    int n = lore_ptr->monrace->freq_spell;
    if (n <= 0) {
        const bool fully_known = lore_ptr->know_everything || lore_ptr->is_details_known();
        return fully_known ? "---" : "???";
    }

    if (seen_spell_kinds > 100 || lore_ptr->know_everything) {
        return fmt::format("1/{}", 100 / n);
    }
    if (lore_ptr->record->has_seen_spell()) {
        n = ((n + 9) / 10) * 10;
        return fmt::format(_("約1/{}", "about 1/{}"), 100 / n);
    }
    return "???";
}

static void print_table(PlayerType *player_ptr, lore_type *lore_ptr, concptr header, std::span<const MonsterAbilityLabel> defs)
{
    auto COL_NUM = 6;
    int col = 0;
    auto any = false;
    for (const auto &d : defs) {
        const auto st = get_ability_state(lore_ptr, d.ability);
        if (st == FlagState::HAVE) {
            auto label = format_ability_label(player_ptr, lore_ptr, d.ability, d.format);
            lore_ptr->lore_msgs.emplace_back(label + " ", d.color);
            col++;
            any = true;
            if (col >= COL_NUM) {
                lore_ptr->lore_msgs.emplace_back("\n", d.color);
                col = 0;
            }
        }
    }
    if (any) {
        lore_ptr->output.write(header);
    }

    for (const auto &[msg, color] : lore_ptr->lore_msgs) {
        lore_ptr->output.write(color, msg);
    }

    if (col != 0) {
        lore_ptr->output.write("\n");
    }
    lore_ptr->lore_msgs.clear();
}

static std::span<const MonsterAbilityLabel> launch_defs()
{
    static const auto defs = std::to_array<MonsterAbilityLabel>({
        { MonsterAbilityType::ROCKET, _("ロケット{}", "rocket{}"), TERM_UMBER },
        { MonsterAbilityType::SHOOT, _("射撃{}", "shoot{}"), TERM_UMBER },
    });
    return defs;
}

static std::span<const MonsterAbilityLabel> attack_magic_defs()
{
    static const auto defs = std::to_array<MonsterAbilityLabel>({
        // set_ball_types()
        { MonsterAbilityType::BA_ACID, _("酸球{}", "acid ball{}"), TERM_GREEN },
        { MonsterAbilityType::BA_ELEC, _("雷球{}", "lightning ball{}"), TERM_BLUE },
        { MonsterAbilityType::BA_FIRE, _("炎球{}", "fire ball{}"), TERM_RED },
        { MonsterAbilityType::BA_COLD, _("冷球{}", "frost ball{}"), TERM_L_WHITE },
        { MonsterAbilityType::BA_POIS, _("悪臭雲{}", "poison ball{}"), TERM_L_GREEN },
        { MonsterAbilityType::BA_NETH, _("地獄球{}", "nether ball{}"), TERM_L_DARK },
        { MonsterAbilityType::BA_WATE, _("水球{}", "water ball{}"), TERM_BLUE },
        { MonsterAbilityType::BA_NUKE, _("放射能球{}", "balls of radiation{}"), TERM_L_GREEN },
        { MonsterAbilityType::BA_MANA, _("魔力嵐{}", "mana storm{}"), TERM_L_BLUE },
        { MonsterAbilityType::BA_DARK, _("暗黒嵐{}", "darkness storm{}"), TERM_L_DARK },
        { MonsterAbilityType::BA_LITE, _("スターバースト{}", "star burst{}"), TERM_YELLOW },
        { MonsterAbilityType::BA_CHAO, _("純ログルス{}", "logrus{}"), TERM_VIOLET },
        { MonsterAbilityType::BA_VOID, _("虚無嵐{}", "void storm{}"), TERM_L_DARK },
        { MonsterAbilityType::BA_ABYSS, _("深淵嵐{}", "abyss storm{}"), TERM_L_DARK },
        { MonsterAbilityType::BA_METEOR, _("メテオスウォーム{}", "meteor swarm{}"), TERM_UMBER },

        // set_particular_types()
        { MonsterAbilityType::HAND_DOOM, _("破滅の手(40%-60%)", "the Hand of Doom(40%-60%)"), TERM_VIOLET },
        { MonsterAbilityType::PSY_SPEAR, _("光の剣{}", "psycho-spear{}"), TERM_YELLOW },
        { MonsterAbilityType::DRAIN_MANA, _("魔力吸収{}", "drain mana{}"), TERM_SLATE },
        { MonsterAbilityType::MIND_BLAST, _("精神攻撃{}", "mind blasting{}"), TERM_L_RED },
        { MonsterAbilityType::BRAIN_SMASH, _("脳攻撃{}", "brain smashing{}"), TERM_RED },
        { MonsterAbilityType::CAUSE_1, _("軽傷{}", "light wounds{}"), TERM_L_WHITE },
        { MonsterAbilityType::CAUSE_2, _("重傷{}", "serious wounds{}"), TERM_L_WHITE },
        { MonsterAbilityType::CAUSE_3, _("致命傷{}", "critical wounds{}"), TERM_L_WHITE },
        { MonsterAbilityType::CAUSE_4, _("秘孔{}", "mortal wounds{}"), TERM_L_WHITE },

        // set_bolt_types()
        { MonsterAbilityType::BO_ACID, _("酸矢{}", "acid bolt{}"), TERM_GREEN },
        { MonsterAbilityType::BO_ELEC, _("雷矢{}", "lightning bolt{}"), TERM_BLUE },
        { MonsterAbilityType::BO_FIRE, _("炎矢{}", "fire bolt{}"), TERM_RED },
        { MonsterAbilityType::BO_COLD, _("冷矢{}", "frost bolt{}"), TERM_L_WHITE },
        { MonsterAbilityType::BO_NETH, _("地獄矢{}", "nether bolt{}"), TERM_L_DARK },
        { MonsterAbilityType::BO_WATE, _("水矢{}", "water bolt{}"), TERM_BLUE },
        { MonsterAbilityType::BO_MANA, _("魔力矢{}", "mana bolt{}"), TERM_L_BLUE },
        { MonsterAbilityType::BO_PLAS, _("プラズマ矢{}", "plasma bolt{}"), TERM_L_RED },
        { MonsterAbilityType::BO_ICEE, _("極寒矢{}", "ice bolt{}"), TERM_L_WHITE },
        { MonsterAbilityType::BO_VOID, _("虚無矢{}", "void bolt{}"), TERM_L_DARK },
        { MonsterAbilityType::BO_ABYSS, _("深淵矢{}", "abyss bolt{}"), TERM_L_DARK },
        { MonsterAbilityType::BO_METEOR, _("メテオストライク{}", "meteor strike{}"), TERM_UMBER },
        { MonsterAbilityType::BO_LITE, _("スターライトアロー{}", "starlight arrow{}"), TERM_YELLOW },
        { MonsterAbilityType::MISSILE, _("マジックミサイル{}", "magic missile{}"), TERM_L_WHITE },
    });
    return defs;
}

static std::span<const MonsterAbilityLabel> summon_magic_defs()
{
    static const auto defs = std::to_array<MonsterAbilityLabel>({
        // set_summon_types()
        { MonsterAbilityType::S_MONSTER, _("モンスター一体", "a monster"), TERM_SLATE },
        { MonsterAbilityType::S_MONSTERS, _("モンスター複数", "monsters"), TERM_L_WHITE },
        { MonsterAbilityType::S_KIN, _("救援", "aid"), TERM_ORANGE },
        { MonsterAbilityType::S_ANT, _("アリ", "ants"), TERM_RED },
        { MonsterAbilityType::S_SPIDER, _("クモ", "spiders"), TERM_L_DARK },
        { MonsterAbilityType::S_HOUND, _("ハウンド", "hounds"), TERM_L_UMBER },
        { MonsterAbilityType::S_HYDRA, _("ヒドラ", "hydras"), TERM_L_GREEN },
        { MonsterAbilityType::S_ANGEL, _("天使", "an angel"), TERM_YELLOW },
        { MonsterAbilityType::S_DEMON, _("デーモン", "a demon"), TERM_L_RED },
        { MonsterAbilityType::S_UNDEAD, _("アンデッド", "an undead"), TERM_L_DARK },
        { MonsterAbilityType::S_DRAGON, _("ドラゴン", "a dragon"), TERM_ORANGE },
        { MonsterAbilityType::S_HI_UNDEAD, _("強力なアンデッド", "Greater Undead"), TERM_L_DARK },
        { MonsterAbilityType::S_HI_DRAGON, _("古代ドラゴン", "Ancient Dragons"), TERM_ORANGE },
        { MonsterAbilityType::S_CYBER, _("サイバーデーモン", "Cyberdemons"), TERM_UMBER },
        { MonsterAbilityType::S_AMBERITES, _("アンバーの王族", "Lords of Amber"), TERM_VIOLET },
        { MonsterAbilityType::S_UNIQUE, _("ユニークモンスター", "Unique Monsters"), TERM_VIOLET },
        { MonsterAbilityType::S_DEAD_UNIQUE, _("ユニークモンスター口寄せ", "animate Unique Monsters"), TERM_VIOLET },
    });
    return defs;
}

static std::span<const MonsterAbilityLabel> support_magic_defs()
{
    static const auto defs = std::to_array<MonsterAbilityLabel>({
        // set_status_types()
        { MonsterAbilityType::SCARE, _("恐怖", "terrify"), TERM_SLATE },
        { MonsterAbilityType::BLIND, _("目くらまし", "blind"), TERM_L_DARK },
        { MonsterAbilityType::CONF, _("混乱", "confuse"), TERM_L_UMBER },
        { MonsterAbilityType::SLOW, _("減速", "slow"), TERM_UMBER },
        { MonsterAbilityType::HOLD, _("麻痺", "paralyze"), TERM_RED },
        { MonsterAbilityType::HASTE, _("加速", "haste-self"), TERM_L_GREEN },
        { MonsterAbilityType::HEAL, _("治癒", "heal-self"), TERM_WHITE },
        { MonsterAbilityType::INVULNER, _("無敵化", "make invulnerable"), TERM_WHITE },
        { MonsterAbilityType::DISPEL, _("魔力消去", "dispel-magic"), TERM_L_WHITE },

        // set_teleport_types()
        { MonsterAbilityType::BLINK, _("ショートテレポート", "blink-self"), TERM_UMBER },
        { MonsterAbilityType::TPORT, _("テレポート", "teleport-self"), TERM_ORANGE },
        { MonsterAbilityType::WORLD, _("時を止める", "stop time"), TERM_L_BLUE },
        { MonsterAbilityType::TELE_TO, _("テレポートバック", "teleport to"), TERM_L_UMBER },
        { MonsterAbilityType::TELE_AWAY, _("テレポートアウェイ", "teleport away"), TERM_UMBER },
        { MonsterAbilityType::TELE_LEVEL, _("テレポート・レベル", "teleport level"), TERM_ORANGE },

        // set_floor_types()
        { MonsterAbilityType::DARKNESS, _("暗闇", "create darkness"), TERM_L_DARK },
        { MonsterAbilityType::TRAPS, _("トラップ", "create traps"), TERM_BLUE },
        { MonsterAbilityType::FORGET, _("記憶消去", "cause amnesia"), TERM_BLUE },
        { MonsterAbilityType::RAISE_DEAD, _("死者復活", "raise dead"), TERM_RED },
    });
    return defs;
}
} // namespace

void display_monster_magic_rate(lore_type *lore_ptr)
{
    const bool fully_known = lore_ptr->know_everything || lore_ptr->is_details_known();
    if (!fully_known && !lore_ptr->record->has_any_known_abilities()) {
        return;
    }

    lore_ptr->output.write(fmt::format(_("特技使用率:{} ", "AbilityRate:{} "), rate_tag(lore_ptr)));
    lore_ptr->output.write(mind_tag(lore_ptr));
    lore_ptr->output.write("\n");
}

void display_monster_magic_tables(PlayerType *player_ptr, lore_type *lore_ptr)
{
    const bool fully_known = lore_ptr->know_everything || lore_ptr->is_details_known();
    if (!fully_known && !lore_ptr->record->has_any_known_abilities()) {
        return;
    }

    print_table(player_ptr, lore_ptr, _("[発射] ", "[Launching] "), launch_defs());
    print_table(player_ptr, lore_ptr, _("[ブレス] ", "[Breath] "), get_breath_labels());
    print_table(player_ptr, lore_ptr, _("[攻撃魔法] ", "[Attack magic] "), attack_magic_defs());
    print_table(player_ptr, lore_ptr, _("[召喚魔法] ", "[Summon magic] "), summon_magic_defs());
    print_table(player_ptr, lore_ptr, _("[その他魔法] ", "[Other magic] "), support_magic_defs());
}
