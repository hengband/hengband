#include "lore/magic-types-setter.h"
#include "lore/lore-calculator.h"
#include "lore/lore-util.h"
#include "monster-race/race-brightness-mask.h"
#include "player-base/player-class.h"
#include "system/monrace/monrace-definition.h"
#include "system/player-type-definition.h"
#include "term/term-color-types.h"
#include "util/bit-flags-calculator.h"
#include <array>
#include <fmt/base.h>
#include <span>
#include <string_view>

namespace {
using DamageSkillFormat = fmt::format_string<std::string_view>; //!< ダメージを伴う能力の名前の書式。{} でダメージを受ける

//! ダメージを伴う能力の思い出の文言
struct DamageSkillLore {
    // 書式の型は既定のコンストラクタを持たないので、集成体にせずコンストラクタを定義する (MSVC の警告 C4623 を避ける)
    DamageSkillLore(MonsterAbilityType ability_type, DamageSkillFormat format, byte msg_color)
        : ability(ability_type)
        , msg(format)
        , color(msg_color)
    {
    }

    MonsterAbilityType ability;
    DamageSkillFormat msg;
    byte color;
};

//! ダメージを伴わない能力の思い出の文言
struct AbilityLore {
    MonsterAbilityType ability;
    std::string_view msg;
    byte color;
};

/*!
 * @brief モンスターが持つ、ダメージを伴う能力の文言を、表の順に思い出に加える
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param lore_ptr モンスターの思い出
 * @param lores 能力ごとの文言の表
 */
void add_damage_skill_lores(PlayerType *player_ptr, lore_type *lore_ptr, std::span<const DamageSkillLore> lores)
{
    for (const auto &lore : lores) {
        if (lore_ptr->ability_flags.has(lore.ability)) {
            add_lore_of_damage_skill(player_ptr, lore_ptr, lore.ability, lore.msg, lore.color);
        }
    }
}

/*!
 * @brief モンスターが持つ、ダメージを伴わない能力の文言を、表の順に思い出に加える
 * @param lore_ptr モンスターの思い出
 * @param lores 能力ごとの文言の表
 */
void add_ability_lores(lore_type *lore_ptr, std::span<const AbilityLore> lores)
{
    for (const auto &lore : lores) {
        if (lore_ptr->ability_flags.has(lore.ability)) {
            lore_ptr->lore_msgs.emplace_back(lore.msg, lore.color);
        }
    }
}
}

void set_breath_types(PlayerType *player_ptr, lore_type *lore_ptr)
{
    lore_ptr->lore_msgs.clear();

    static const auto lores = std::to_array<DamageSkillLore>({
        { MonsterAbilityType::BR_ACID, _("酸{}", "acid{}"), TERM_GREEN },
        { MonsterAbilityType::BR_ELEC, _("稲妻{}", "lightning{}"), TERM_BLUE },
        { MonsterAbilityType::BR_FIRE, _("火炎{}", "fire{}"), TERM_RED },
        { MonsterAbilityType::BR_COLD, _("冷気{}", "frost{}"), TERM_L_WHITE },
        { MonsterAbilityType::BR_POIS, _("毒{}", "poison{}"), TERM_L_GREEN },
        { MonsterAbilityType::BR_NETH, _("地獄{}", "nether{}"), TERM_L_DARK },
        { MonsterAbilityType::BR_LITE, _("閃光{}", "light{}"), TERM_YELLOW },
        { MonsterAbilityType::BR_DARK, _("暗黒{}", "darkness{}"), TERM_L_DARK },
        { MonsterAbilityType::BR_CONF, _("混乱{}", "confusion{}"), TERM_L_UMBER },
        { MonsterAbilityType::BR_SOUN, _("轟音{}", "sound{}"), TERM_ORANGE },
        { MonsterAbilityType::BR_CHAO, _("カオス{}", "chaos{}"), TERM_VIOLET },
        { MonsterAbilityType::BR_DISE, _("劣化{}", "disenchantment{}"), TERM_VIOLET },
        { MonsterAbilityType::BR_NEXU, _("因果混乱{}", "nexus{}"), TERM_VIOLET },
        { MonsterAbilityType::BR_TIME, _("時間逆転{}", "time{}"), TERM_L_BLUE },
        { MonsterAbilityType::BR_INER, _("遅鈍{}", "inertia{}"), TERM_SLATE },
        { MonsterAbilityType::BR_GRAV, _("重力{}", "gravity{}"), TERM_SLATE },
        { MonsterAbilityType::BR_SHAR, _("破片{}", "shards{}"), TERM_L_UMBER },
        { MonsterAbilityType::BR_PLAS, _("プラズマ{}", "plasma{}"), TERM_L_RED },
        { MonsterAbilityType::BR_FORC, _("フォース{}", "force{}"), TERM_UMBER },
        { MonsterAbilityType::BR_MANA, _("魔力{}", "mana{}"), TERM_L_BLUE },
        { MonsterAbilityType::BR_NUKE, _("放射性廃棄物{}", "toxic waste{}"), TERM_L_GREEN },
        { MonsterAbilityType::BR_DISI, _("分解{}", "disintegration{}"), TERM_SLATE },
        { MonsterAbilityType::BR_VOID, _("虚無{}", "void{}"), TERM_L_DARK },
        { MonsterAbilityType::BR_ABYSS, _("深淵{}", "abyss{}"), TERM_L_DARK },
    });
    add_damage_skill_lores(player_ptr, lore_ptr, lores);
}

void set_ball_types(PlayerType *player_ptr, lore_type *lore_ptr)
{
    static const auto lores = std::to_array<DamageSkillLore>({
        { MonsterAbilityType::BA_ACID, _("アシッド・ボール{}", "produce acid balls{}"), TERM_GREEN },
        { MonsterAbilityType::BA_ELEC, _("サンダー・ボール{}", "produce lightning balls{}"), TERM_BLUE },
        { MonsterAbilityType::BA_FIRE, _("ファイア・ボール{}", "produce fire balls{}"), TERM_RED },
        { MonsterAbilityType::BA_COLD, _("アイス・ボール{}", "produce frost balls{}"), TERM_L_WHITE },
        { MonsterAbilityType::BA_POIS, _("悪臭雲{}", "produce poison balls{}"), TERM_L_GREEN },
        { MonsterAbilityType::BA_NETH, _("地獄球{}", "produce nether balls{}"), TERM_L_DARK },
        { MonsterAbilityType::BA_WATE, _("ウォーター・ボール{}", "produce water balls{}"), TERM_BLUE },
        { MonsterAbilityType::BA_NUKE, _("放射能球{}", "produce balls of radiation{}"), TERM_L_GREEN },
        { MonsterAbilityType::BA_MANA, _("魔力の嵐{}", "invoke mana storms{}"), TERM_L_BLUE },
        { MonsterAbilityType::BA_DARK, _("暗黒の嵐{}", "invoke darkness storms{}"), TERM_L_DARK },
        { MonsterAbilityType::BA_LITE, _("スターバースト{}", "invoke starburst{}"), TERM_YELLOW },
        { MonsterAbilityType::BA_CHAO, _("純ログルス{}", "invoke raw Logrus{}"), TERM_VIOLET },
        { MonsterAbilityType::BA_VOID, _("虚無の嵐{}", "invoke void storms{}"), TERM_L_DARK },
        { MonsterAbilityType::BA_ABYSS, _("深淵の嵐{}", "invoke abyss storms{}"), TERM_L_DARK },
        { MonsterAbilityType::BA_METEOR, _("メテオスウォーム{}", "invoke meteor swarm{}"), TERM_UMBER },
    });
    add_damage_skill_lores(player_ptr, lore_ptr, lores);
}

void set_particular_types(PlayerType *player_ptr, lore_type *lore_ptr)
{
    if (lore_ptr->ability_flags.has(MonsterAbilityType::HAND_DOOM)) {
        lore_ptr->lore_msgs.emplace_back(_("破滅の手(40%-60%)", "invoke the Hand of Doom(40%-60%)"), TERM_VIOLET);
    }

    static const auto lores = std::to_array<DamageSkillLore>({
        { MonsterAbilityType::PSY_SPEAR, _("光の剣{}", "psycho-spear{}"), TERM_YELLOW },
        { MonsterAbilityType::DRAIN_MANA, _("魔力吸収{}", "drain mana{}"), TERM_SLATE },
        { MonsterAbilityType::MIND_BLAST, _("精神攻撃{}", "cause mind blasting{}"), TERM_L_RED },
        { MonsterAbilityType::BRAIN_SMASH, _("脳攻撃{}", "cause brain smashing{}"), TERM_RED },
        { MonsterAbilityType::CAUSE_1, _("軽傷＋呪い{}", "cause light wounds and cursing{}"), TERM_L_WHITE },
        { MonsterAbilityType::CAUSE_2, _("重傷＋呪い{}", "cause serious wounds and cursing{}"), TERM_L_WHITE },
        { MonsterAbilityType::CAUSE_3, _("致命傷＋呪い{}", "cause critical wounds and cursing{}"), TERM_L_WHITE },
        { MonsterAbilityType::CAUSE_4, _("秘孔を突く{}", "cause mortal wounds{}"), TERM_L_WHITE },
    });
    add_damage_skill_lores(player_ptr, lore_ptr, lores);
}

void set_bolt_types(PlayerType *player_ptr, lore_type *lore_ptr)
{
    static const auto lores = std::to_array<DamageSkillLore>({
        { MonsterAbilityType::BO_ACID, _("アシッド・ボルト{}", "produce acid bolts{}"), TERM_GREEN },
        { MonsterAbilityType::BO_ELEC, _("サンダー・ボルト{}", "produce lightning bolts{}"), TERM_BLUE },
        { MonsterAbilityType::BO_FIRE, _("ファイア・ボルト{}", "produce fire bolts{}"), TERM_RED },
        { MonsterAbilityType::BO_COLD, _("アイス・ボルト{}", "produce frost bolts{}"), TERM_L_WHITE },
        { MonsterAbilityType::BO_NETH, _("地獄の矢{}", "produce nether bolts{}"), TERM_L_DARK },
        { MonsterAbilityType::BO_WATE, _("ウォーター・ボルト{}", "produce water bolts{}"), TERM_BLUE },
        { MonsterAbilityType::BO_MANA, _("魔力の矢{}", "produce mana bolts{}"), TERM_L_BLUE },
        { MonsterAbilityType::BO_PLAS, _("プラズマ・ボルト{}", "produce plasma bolts{}"), TERM_L_RED },
        { MonsterAbilityType::BO_ICEE, _("極寒の矢{}", "produce ice bolts{}"), TERM_WHITE },
        { MonsterAbilityType::BO_VOID, _("ヴォイド・ボルト{}", "produce void bolts{}"), TERM_L_DARK },
        { MonsterAbilityType::BO_ABYSS, _("アビス・ボルト{}", "produce abyss bolts{}"), TERM_L_DARK },
        { MonsterAbilityType::BO_METEOR, _("メテオストライク{}", "produce meteor strikes{}"), TERM_UMBER },
        { MonsterAbilityType::BO_LITE, _("スターライトアロー{}", "produce starlight arrow{}"), TERM_YELLOW },
        { MonsterAbilityType::MISSILE, _("マジックミサイル{}", "produce magic missiles{}"), TERM_SLATE },
    });
    add_damage_skill_lores(player_ptr, lore_ptr, lores);
}

void set_status_types(lore_type *lore_ptr)
{
    static const auto lores = std::to_array<AbilityLore>({
        { MonsterAbilityType::SCARE, _("恐怖", "terrify"), TERM_SLATE },
        { MonsterAbilityType::BLIND, _("目くらまし", "blind"), TERM_L_DARK },
        { MonsterAbilityType::CONF, _("混乱", "confuse"), TERM_L_UMBER },
        { MonsterAbilityType::SLOW, _("減速", "slow"), TERM_UMBER },
        { MonsterAbilityType::HOLD, _("麻痺", "paralyze"), TERM_RED },
        { MonsterAbilityType::HASTE, _("加速", "haste-self"), TERM_L_GREEN },
        { MonsterAbilityType::HEAL, _("治癒", "heal-self"), TERM_WHITE },
        { MonsterAbilityType::INVULNER, _("無敵化", "make invulnerable"), TERM_WHITE },
        { MonsterAbilityType::DISPEL, _("魔力消去", "dispel-magic"), TERM_L_WHITE },
    });
    add_ability_lores(lore_ptr, lores);
}

/*!
 * @details 間にザ・ワールドが入っているが、元々こうなので敢えて修正はしない
 */
void set_teleport_types(lore_type *lore_ptr)
{
    static const auto lores = std::to_array<AbilityLore>({
        { MonsterAbilityType::BLINK, _("ショートテレポート", "blink-self"), TERM_UMBER },
        { MonsterAbilityType::TPORT, _("テレポート", "teleport-self"), TERM_ORANGE },
        { MonsterAbilityType::WORLD, _("時を止める", "stop time"), TERM_L_BLUE },
        { MonsterAbilityType::TELE_TO, _("テレポートバック", "teleport to"), TERM_L_UMBER },
        { MonsterAbilityType::TELE_AWAY, _("テレポートアウェイ", "teleport away"), TERM_UMBER },
        { MonsterAbilityType::TELE_LEVEL, _("テレポート・レベル", "teleport level"), TERM_ORANGE },
    });
    add_ability_lores(lore_ptr, lores);
}

void set_floor_types(PlayerType *player_ptr, lore_type *lore_ptr)
{
    if (lore_ptr->ability_flags.has(MonsterAbilityType::DARKNESS)) {
        if (!PlayerClass(player_ptr).equals(PlayerClassType::NINJA) || lore_ptr->monrace->kind_flags.has_not(MonsterKindType::UNDEAD) || lore_ptr->monrace->resistance_flags.has(MonsterResistanceType::HURT_LITE) || (lore_ptr->monrace->brightness_flags.has_any_of(dark_mask))) {
            lore_ptr->lore_msgs.emplace_back(_("暗闇", "create darkness"), TERM_L_DARK);
        } else {
            lore_ptr->lore_msgs.emplace_back(_("閃光", "create light"), TERM_YELLOW);
        }
    }

    static const auto lores = std::to_array<AbilityLore>({
        { MonsterAbilityType::TRAPS, _("トラップ", "create traps"), TERM_BLUE },
        { MonsterAbilityType::FORGET, _("記憶消去", "cause amnesia"), TERM_BLUE },
        { MonsterAbilityType::RAISE_DEAD, _("死者復活", "raise dead"), TERM_RED },
    });
    add_ability_lores(lore_ptr, lores);
}

void set_summon_types(lore_type *lore_ptr)
{
    static const auto lores = std::to_array<AbilityLore>({
        { MonsterAbilityType::S_MONSTER, _("モンスター一体召喚", "summon a monster"), TERM_SLATE },
        { MonsterAbilityType::S_MONSTERS, _("モンスター複数召喚", "summon monsters"), TERM_L_WHITE },
        { MonsterAbilityType::S_KIN, _("救援召喚", "summon aid"), TERM_ORANGE },
        { MonsterAbilityType::S_ANT, _("アリ召喚", "summon ants"), TERM_RED },
        { MonsterAbilityType::S_SPIDER, _("クモ召喚", "summon spiders"), TERM_L_DARK },
        { MonsterAbilityType::S_HOUND, _("ハウンド召喚", "summon hounds"), TERM_L_UMBER },
        { MonsterAbilityType::S_HYDRA, _("ヒドラ召喚", "summon hydras"), TERM_L_GREEN },
        { MonsterAbilityType::S_ANGEL, _("天使一体召喚", "summon an angel"), TERM_YELLOW },
        { MonsterAbilityType::S_DEMON, _("デーモン一体召喚", "summon a demon"), TERM_L_RED },
        { MonsterAbilityType::S_UNDEAD, _("アンデッド一体召喚", "summon an undead"), TERM_L_DARK },
        { MonsterAbilityType::S_DRAGON, _("ドラゴン一体召喚", "summon a dragon"), TERM_ORANGE },
        { MonsterAbilityType::S_HI_UNDEAD, _("強力なアンデッド召喚", "summon Greater Undead"), TERM_L_DARK },
        { MonsterAbilityType::S_HI_DRAGON, _("古代ドラゴン召喚", "summon Ancient Dragons"), TERM_ORANGE },
        { MonsterAbilityType::S_CYBER, _("サイバーデーモン召喚", "summon Cyberdemons"), TERM_UMBER },
        { MonsterAbilityType::S_AMBERITES, _("アンバーの王族召喚", "summon Lords of Amber"), TERM_VIOLET },
        { MonsterAbilityType::S_UNIQUE, _("ユニーク・モンスター召喚", "summon Unique Monsters"), TERM_VIOLET },
        { MonsterAbilityType::S_DEAD_UNIQUE, _("ユニーク・モンスター口寄せ", "animate Unique Monsters"), TERM_VIOLET },
    });
    add_ability_lores(lore_ptr, lores);
}
