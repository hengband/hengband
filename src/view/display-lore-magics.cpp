#include "view/display-lore-magics.h"
#include "lore/lore-calculator.h"
#include "lore/lore-util.h"
#include "monster-race/race-ability-flags.h"
#include "system/monrace/monrace-definition.h"
#include "term/term-color-types.h"
#include "util/string-processor.h"
#include <fmt/format.h>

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

    int m = lore_ptr->monrace->r_cast_spell;
    int n = lore_ptr->monrace->freq_spell;
    if (m > 100 || lore_ptr->know_everything) {
        lore_ptr->output.write(fmt::format(_("(確率:1/{})", "; 1 time in {}"), 100 / n));
    } else if (m) {
        n = ((n + 9) / 10) * 10;
        lore_ptr->output.write(fmt::format(_("(確率:約1/{})", "; about 1 time in {}"), 100 / n));
    }

    lore_ptr->output.write(_("。", ".  "));
}

namespace {
using AbilityLabelFormat = fmt::format_string<std::string_view>; //!< 能力の名前の書式。{} でダメージを受ける

struct AbilityCellDef {
    // 書式の型は既定のコンストラクタを持たないので、集成体にせずコンストラクタを定義する (MSVC の警告 C4623 を避ける)
    AbilityCellDef(MonsterAbilityType ability, AbilityLabelFormat jp_label, AbilityLabelFormat en_label, byte label_color)
        : flag(ability)
        , jp(jp_label)
        , en(en_label)
        , color(label_color)
    {
    }

    MonsterAbilityType flag;
    AbilityLabelFormat jp;
    AbilityLabelFormat en;
    byte color;
};

static std::string build_magic_label(PlayerType *player_ptr, lore_type *lore_ptr, MonsterAbilityType type, AbilityLabelFormat msg)
{
    const std::string_view label(msg.get().data(), msg.get().size());
    if (label.find("{}") == std::string_view::npos) {
        return std::string(label);
    }

    if (!lore_ptr->is_details_known() && !lore_ptr->know_everything) {
        return fmt::format(msg, std::string_view());
    }

    return fmt::format(msg, std::string_view(get_skill_damage(player_ptr, lore_ptr, type)));
}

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
    return lore_ptr->monrace->r_ability_flags.has(flag) ? FlagState::HAVE : FlagState::UNKNOWN;
}

static std::string mind_tag(const lore_type *lore_ptr)
{
    const bool fully_known = lore_ptr->know_everything || lore_ptr->is_details_known();
    const auto &flags = fully_known ? lore_ptr->monrace->behavior_flags : lore_ptr->monrace->r_behavior_flags;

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
    const int m = lore_ptr->monrace->r_cast_spell;
    int n = lore_ptr->monrace->freq_spell;
    if (n <= 0) {
        const bool fully_known = lore_ptr->know_everything || lore_ptr->is_details_known();
        return fully_known ? "---" : "???";
    }

    if (m > 100 || lore_ptr->know_everything) {
        return fmt::format("1/{}", 100 / n);
    }
    if (m) {
        n = ((n + 9) / 10) * 10;
        return fmt::format(_("約1/{}", "about 1/{}"), 100 / n);
    }
    return "???";
}

static void print_table(PlayerType *player_ptr, lore_type *lore_ptr, concptr header, const std::vector<AbilityCellDef> &defs)
{
    auto COL_NUM = 6;
    int col = 0;
    auto any = false;
    for (const auto &d : defs) {
        const auto st = get_ability_state(lore_ptr, d.flag);
        if (st == FlagState::HAVE) {
            auto label = build_magic_label(player_ptr, lore_ptr, d.flag, _(d.jp, d.en));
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

static const std::vector<AbilityCellDef> &launch_defs()
{
    static const std::vector<AbilityCellDef> defs = {
        { MonsterAbilityType::ROCKET, "ロケット{}", "rocket{}", TERM_UMBER },
        { MonsterAbilityType::SHOOT, "射撃{}", "shoot{}", TERM_UMBER },
    };
    return defs;
}

static const std::vector<AbilityCellDef> &breath_defs()
{
    static const std::vector<AbilityCellDef> defs = {
        { MonsterAbilityType::BR_ACID, "酸{}", "acid{}", TERM_GREEN },
        { MonsterAbilityType::BR_ELEC, "稲妻{}", "lightning{}", TERM_BLUE },
        { MonsterAbilityType::BR_FIRE, "火炎{}", "fire{}", TERM_RED },
        { MonsterAbilityType::BR_COLD, "冷気{}", "frost{}", TERM_L_WHITE },
        { MonsterAbilityType::BR_POIS, "毒{}", "poison{}", TERM_L_GREEN },
        { MonsterAbilityType::BR_NETH, "地獄{}", "nether{}", TERM_L_DARK },
        { MonsterAbilityType::BR_LITE, "閃光{}", "light{}", TERM_YELLOW },
        { MonsterAbilityType::BR_DARK, "暗黒{}", "darkness{}", TERM_L_DARK },
        { MonsterAbilityType::BR_CONF, "混乱{}", "confusion{}", TERM_L_UMBER },
        { MonsterAbilityType::BR_SOUN, "轟音{}", "sound{}", TERM_ORANGE },
        { MonsterAbilityType::BR_CHAO, "カオス{}", "chaos{}", TERM_VIOLET },
        { MonsterAbilityType::BR_DISE, "劣化{}", "disenchantment{}", TERM_VIOLET },
        { MonsterAbilityType::BR_NEXU, "因果混乱{}", "nexus{}", TERM_VIOLET },
        { MonsterAbilityType::BR_TIME, "時間逆転{}", "time{}", TERM_L_BLUE },
        { MonsterAbilityType::BR_INER, "遅鈍{}", "inertia{}", TERM_SLATE },
        { MonsterAbilityType::BR_GRAV, "重力{}", "gravity{}", TERM_SLATE },
        { MonsterAbilityType::BR_SHAR, "破片{}", "shards{}", TERM_L_UMBER },
        { MonsterAbilityType::BR_PLAS, "プラズマ{}", "plasma{}", TERM_L_RED },
        { MonsterAbilityType::BR_FORC, "フォース{}", "force{}", TERM_UMBER },
        { MonsterAbilityType::BR_MANA, "魔力{}", "mana{}", TERM_L_BLUE },
        { MonsterAbilityType::BR_NUKE, "放射性廃棄物{}", "toxic waste{}", TERM_L_GREEN },
        { MonsterAbilityType::BR_DISI, "分解{}", "disintegration{}", TERM_SLATE },
        { MonsterAbilityType::BR_VOID, "虚無{}", "void{}", TERM_L_DARK },
        { MonsterAbilityType::BR_ABYSS, "深淵{}", "abyss{}", TERM_L_DARK },
    };
    return defs;
}

static const std::vector<AbilityCellDef> &attack_magic_defs()
{
    static const std::vector<AbilityCellDef> defs = {
        // set_ball_types()
        { MonsterAbilityType::BA_ACID, "酸球{}", "acid ball{}", TERM_GREEN },
        { MonsterAbilityType::BA_ELEC, "雷球{}", "lightning ball{}", TERM_BLUE },
        { MonsterAbilityType::BA_FIRE, "炎球{}", "fire ball{}", TERM_RED },
        { MonsterAbilityType::BA_COLD, "冷球{}", "frost ball{}", TERM_L_WHITE },
        { MonsterAbilityType::BA_POIS, "悪臭雲{}", "poison ball{}", TERM_L_GREEN },
        { MonsterAbilityType::BA_NETH, "地獄球{}", "nether ball{}", TERM_L_DARK },
        { MonsterAbilityType::BA_WATE, "水球{}", "water ball{}", TERM_BLUE },
        { MonsterAbilityType::BA_NUKE, "放射能球{}", "balls of radiation{}", TERM_L_GREEN },
        { MonsterAbilityType::BA_MANA, "魔力嵐{}", "mana storm{}", TERM_L_BLUE },
        { MonsterAbilityType::BA_DARK, "暗黒嵐{}", "darkness storm{}", TERM_L_DARK },
        { MonsterAbilityType::BA_LITE, "スターバースト{}", "star burst{}", TERM_YELLOW },
        { MonsterAbilityType::BA_CHAO, "純ログルス{}", "logrus{}", TERM_VIOLET },
        { MonsterAbilityType::BA_VOID, "虚無嵐{}", "void storm{}", TERM_L_DARK },
        { MonsterAbilityType::BA_ABYSS, "深淵嵐{}", "abyss storm{}", TERM_L_DARK },
        { MonsterAbilityType::BA_METEOR, "メテオスウォーム{}", "meteor swarm{}", TERM_UMBER },

        // set_particular_types()
        { MonsterAbilityType::HAND_DOOM, "破滅の手(40%-60%)", "the Hand of Doom(40%-60%)", TERM_VIOLET },
        { MonsterAbilityType::PSY_SPEAR, "光の剣{}", "psycho-spear{}", TERM_YELLOW },
        { MonsterAbilityType::DRAIN_MANA, "魔力吸収{}", "drain mana{}", TERM_SLATE },
        { MonsterAbilityType::MIND_BLAST, "精神攻撃{}", "mind blasting{}", TERM_L_RED },
        { MonsterAbilityType::BRAIN_SMASH, "脳攻撃{}", "brain smashing{}", TERM_RED },
        { MonsterAbilityType::CAUSE_1, "軽傷{}", "light wounds{}", TERM_L_WHITE },
        { MonsterAbilityType::CAUSE_2, "重傷{}", "serious wounds{}", TERM_L_WHITE },
        { MonsterAbilityType::CAUSE_3, "致命傷{}", "critical wounds{}", TERM_L_WHITE },
        { MonsterAbilityType::CAUSE_4, "秘孔{}", "mortal wounds{}", TERM_L_WHITE },

        // set_bolt_types()
        { MonsterAbilityType::BO_ACID, "酸矢{}", "acid bolt{}", TERM_GREEN },
        { MonsterAbilityType::BO_ELEC, "雷矢{}", "lightning bolt{}", TERM_BLUE },
        { MonsterAbilityType::BO_FIRE, "炎矢{}", "fire bolt{}", TERM_RED },
        { MonsterAbilityType::BO_COLD, "冷矢{}", "frost bolt{}", TERM_L_WHITE },
        { MonsterAbilityType::BO_NETH, "地獄矢{}", "nether bolt{}", TERM_L_DARK },
        { MonsterAbilityType::BO_WATE, "水矢{}", "water bolt{}", TERM_BLUE },
        { MonsterAbilityType::BO_MANA, "魔力矢{}", "mana bolt{}", TERM_L_BLUE },
        { MonsterAbilityType::BO_PLAS, "プラズマ矢{}", "plasma bolt{}", TERM_L_RED },
        { MonsterAbilityType::BO_ICEE, "極寒矢{}", "ice bolt{}", TERM_L_WHITE },
        { MonsterAbilityType::BO_VOID, "虚無矢{}", "void bolt{}", TERM_L_DARK },
        { MonsterAbilityType::BO_ABYSS, "深淵矢{}", "abyss bolt{}", TERM_L_DARK },
        { MonsterAbilityType::BO_METEOR, "メテオストライク{}", "meteor strike{}", TERM_UMBER },
        { MonsterAbilityType::BO_LITE, "スターライトアロー{}", "starlight arrow{}", TERM_YELLOW },
        { MonsterAbilityType::MISSILE, "マジックミサイル{}", "magic missile{}", TERM_L_WHITE },
    };
    return defs;
}

static const std::vector<AbilityCellDef> &summon_magic_defs()
{
    static const std::vector<AbilityCellDef> defs = {
        // set_summon_types()
        { MonsterAbilityType::S_MONSTER, "モンスター一体", "a monster", TERM_SLATE },
        { MonsterAbilityType::S_MONSTERS, "モンスター複数", "monsters", TERM_L_WHITE },
        { MonsterAbilityType::S_KIN, "救援", "aid", TERM_ORANGE },
        { MonsterAbilityType::S_ANT, "アリ", "ants", TERM_RED },
        { MonsterAbilityType::S_SPIDER, "クモ", "spiders", TERM_L_DARK },
        { MonsterAbilityType::S_HOUND, "ハウンド", "hounds", TERM_L_UMBER },
        { MonsterAbilityType::S_HYDRA, "ヒドラ", "hydras", TERM_L_GREEN },
        { MonsterAbilityType::S_ANGEL, "天使", "an angel", TERM_YELLOW },
        { MonsterAbilityType::S_DEMON, "デーモン", "a demon", TERM_L_RED },
        { MonsterAbilityType::S_UNDEAD, "アンデッド", "an undead", TERM_L_DARK },
        { MonsterAbilityType::S_DRAGON, "ドラゴン", "a dragon", TERM_ORANGE },
        { MonsterAbilityType::S_HI_UNDEAD, "強力なアンデッド", "Greater Undead", TERM_L_DARK },
        { MonsterAbilityType::S_HI_DRAGON, "古代ドラゴン", "Ancient Dragons", TERM_ORANGE },
        { MonsterAbilityType::S_CYBER, "サイバーデーモン", "Cyberdemons", TERM_UMBER },
        { MonsterAbilityType::S_AMBERITES, "アンバーの王族", "Lords of Amber", TERM_VIOLET },
        { MonsterAbilityType::S_UNIQUE, "ユニークモンスター", "Unique Monsters", TERM_VIOLET },
        { MonsterAbilityType::S_DEAD_UNIQUE, "ユニークモンスター口寄せ", "animate Unique Monsters", TERM_VIOLET },
    };
    return defs;
}

static const std::vector<AbilityCellDef> &support_magic_defs()
{
    static const std::vector<AbilityCellDef> defs = {
        // set_status_types()
        { MonsterAbilityType::SCARE, "恐怖", "terrify", TERM_SLATE },
        { MonsterAbilityType::BLIND, "目くらまし", "blind", TERM_L_DARK },
        { MonsterAbilityType::CONF, "混乱", "confuse", TERM_L_UMBER },
        { MonsterAbilityType::SLOW, "減速", "slow", TERM_UMBER },
        { MonsterAbilityType::HOLD, "麻痺", "paralyze", TERM_RED },
        { MonsterAbilityType::HASTE, "加速", "haste-self", TERM_L_GREEN },
        { MonsterAbilityType::HEAL, "治癒", "heal-self", TERM_WHITE },
        { MonsterAbilityType::INVULNER, "無敵化", "make invulnerable", TERM_WHITE },
        { MonsterAbilityType::DISPEL, "魔力消去", "dispel-magic", TERM_L_WHITE },

        // set_teleport_types()
        { MonsterAbilityType::BLINK, "ショートテレポート", "blink-self", TERM_UMBER },
        { MonsterAbilityType::TPORT, "テレポート", "teleport-self", TERM_ORANGE },
        { MonsterAbilityType::WORLD, "時を止める", "stop time", TERM_L_BLUE },
        { MonsterAbilityType::TELE_TO, "テレポートバック", "teleport to", TERM_L_UMBER },
        { MonsterAbilityType::TELE_AWAY, "テレポートアウェイ", "teleport away", TERM_UMBER },
        { MonsterAbilityType::TELE_LEVEL, "テレポート・レベル", "teleport level", TERM_ORANGE },

        // set_floor_types()
        { MonsterAbilityType::DARKNESS, "暗闇", "create darkness", TERM_L_DARK },
        { MonsterAbilityType::TRAPS, "トラップ", "create traps", TERM_BLUE },
        { MonsterAbilityType::FORGET, "記憶消去", "cause amnesia", TERM_BLUE },
        { MonsterAbilityType::RAISE_DEAD, "死者復活", "raise dead", TERM_RED },
    };
    return defs;
}
} // namespace

void display_monster_magic_rate(lore_type *lore_ptr)
{
    const bool fully_known = lore_ptr->know_everything || lore_ptr->is_details_known();
    if (!fully_known && lore_ptr->monrace->r_ability_flags.none()) {
        return;
    }

    lore_ptr->output.write(fmt::format(_("特技使用率:{} ", "AbilityRate:{} "), rate_tag(lore_ptr)));
    lore_ptr->output.write(mind_tag(lore_ptr));
    lore_ptr->output.write("\n");
}

void display_monster_magic_tables(PlayerType *player_ptr, lore_type *lore_ptr)
{
    const bool fully_known = lore_ptr->know_everything || lore_ptr->is_details_known();
    if (!fully_known && lore_ptr->monrace->r_ability_flags.none()) {
        return;
    }

    print_table(player_ptr, lore_ptr, _("[発射] ", "[Launching] "), launch_defs());
    print_table(player_ptr, lore_ptr, _("[ブレス] ", "[Breath] "), breath_defs());
    print_table(player_ptr, lore_ptr, _("[攻撃魔法] ", "[Attack magic] "), attack_magic_defs());
    print_table(player_ptr, lore_ptr, _("[召喚魔法] ", "[Summon magic] "), summon_magic_defs());
    print_table(player_ptr, lore_ptr, _("[その他魔法] ", "[Other magic] "), support_magic_defs());
}
