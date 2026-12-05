/*!
 * @file cmd-mind.cpp
 * @date 2026/12/11
 * @author Habu
 * @brief 各職業の特殊技能実装 / Special magics
 * @details Copyright (c) 1997 Ben Harrison, James E. Wilson, Robert A. Koeneke\n
 * This software may be copied and distributed for educational, research,\n
 * and not for profit purposes provided that this copyright and statement\n
 * are included in all such copies.  Other copyrights may also apply.\n
 * 2005 henkma \n
 * 2014 Deskull rearranged comment for Doxygen.\n
 */

#include "cmd-action/cmd-mind.h"
#include "action/action-limited.h"
#include "bot/bot-json-output.h"
#include "core/asking-player.h"
#include "core/window-redrawer.h"
#include "effect/attribute-types.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "game-option/disturbance-options.h"
#include "game-option/input-options.h"
#include "grid/grid.h"
#include "io/input-context.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "mind/mind-berserker.h"
#include "mind/mind-dancer.h"
#include "mind/mind-explanations-table.h"
#include "mind/mind-force-trainer.h"
#include "mind/mind-info.h"
#include "mind/mind-mindcrafter.h"
#include "mind/mind-mirror-master.h"
#include "mind/mind-ninja.h"
#include "mind/mind-numbers.h"
#include "mind/mind-power-getter.h"
#include "mind/mind-types.h"
#include "player-base/player-class.h"
#include "player-base/player-dancer.h"
#include "player-status/player-energy.h"
#include "player/player-damage.h"
#include "player/player-status.h"
#include "spell-kind/spells-teleport.h"
#include "spell/spell-info.h"
#include "status/bad-status-setter.h"
#include "status/base-status.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "util/enum-converter.h"
#include "view/display-messages.h"
#include "view/display-util.h"
#include <fmt/format.h>

/*!
 * @brief 職業別特殊技能の処理用構造体
 */
struct cm_type {
    MindKindType use_mind; //!< 使った職業技能構造体
    concptr mind_explanation; //!< 特殊技能の説明
    SPELL_IDX n; //!< 職業種別毎ID
    int b; //!< 失敗時チャート用乱数
    PERCENTAGE chance; //!< 失敗率
    PLAYER_LEVEL plev; //!< 取得レベル
    int old_csp; //!< 行使前のMP
    bool cast; //!< 行使の成否
    int mana_cost; //!< 最終算出消費MP
    bool on_mirror; //!< 鏡の上に乗っているどうかの判定
};

/*!
 * @brief 職業技能処理構造体の初期化
 */
static cm_type *initialize_cm_type(PlayerType *player_ptr, cm_type *cm_ptr)
{
    cm_ptr->n = 0;
    cm_ptr->b = 0;
    cm_ptr->plev = player_ptr->lev;
    cm_ptr->old_csp = player_ptr->csp;
    cm_ptr->cast = false;
    cm_ptr->on_mirror = false;
    return cm_ptr;
}

/*!
 * @brief 職業別の行使可能な技能種別を構造体に付加する
 */
static void switch_mind_kind(PlayerType *player_ptr, cm_type *cm_ptr)
{
    switch (player_ptr->pclass) {
    case PlayerClassType::MINDCRAFTER:
        cm_ptr->use_mind = MindKindType::MINDCRAFTER;
        cm_ptr->mind_explanation = _("精神", "skill");
        break;
    case PlayerClassType::FORCETRAINER:
        cm_ptr->use_mind = MindKindType::KI;
        cm_ptr->mind_explanation = _("気", "skill");
        break;
    case PlayerClassType::BERSERKER:
        cm_ptr->use_mind = MindKindType::BERSERKER;
        cm_ptr->mind_explanation = _("怒り", "skill");
        break;
    case PlayerClassType::MIRROR_MASTER:
        cm_ptr->use_mind = MindKindType::MIRROR_MASTER;
        cm_ptr->mind_explanation = _("鏡魔法", "skill");
        break;
    case PlayerClassType::NINJA:
        cm_ptr->use_mind = MindKindType::NINJUTSU;
        cm_ptr->mind_explanation = _("精神", "skill");
        break;
    case PlayerClassType::DANCER:
        cm_ptr->use_mind = MindKindType::DANCER;
        cm_ptr->mind_explanation = _("技", "technique");
        break;
    default:
        cm_ptr->use_mind = (MindKindType)0;
        cm_ptr->mind_explanation = _("超能力", "skill");
        break;
    }
}

/*!
 * @brief 技を使うのに足りる MP・HP・拍があるかを確かめる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param cm_ptr 特殊能力の使用の情報
 * @return 使ってよいなら true (MP が足りなくても、無理を承知で使うと答えたら true)
 */
static bool check_mind_hp_mp_sufficiency(PlayerType *player_ptr, cm_type *cm_ptr)
{
    if (cm_ptr->use_mind == MindKindType::DANCER) {
        if (cm_ptr->mana_cost > PlayerDancer(player_ptr).get_beat()) {
            msg_print(_("拍が足りません。", "You do not have enough beat to use this technique."));
            return false;
        }

        return true;
    }

    if ((cm_ptr->use_mind == MindKindType::BERSERKER) || (cm_ptr->use_mind == MindKindType::NINJUTSU)) {
        if (cm_ptr->mana_cost > player_ptr->chp) {
            msg_print(_("ＨＰが足りません。", "You do not have enough hp to use this power."));
            return false;
        }

        return true;
    }

    if (cm_ptr->mana_cost <= player_ptr->csp) {
        return true;
    }

    msg_print(_("ＭＰが足りません。", "You do not have enough mana to use this power."));
    if (!over_exert) {
        return false;
    }

    return input_check(_("それでも挑戦しますか? ", "Attempt it anyway? "));
}

static void check_mind_mindcrafter(PlayerType *player_ptr, cm_type *cm_ptr)
{
    if (cm_ptr->use_mind != MindKindType::MINDCRAFTER) {
        return;
    }

    if (cm_ptr->b < 5) {
        msg_print(_("なんてこった！頭の中が真っ白になった！", "Oh, no! Your mind has gone blank!"));
        lose_all_info(player_ptr);
        return;
    }

    BadStatusSetter bss(player_ptr);
    if (cm_ptr->b < 15) {
        msg_print(_("奇妙な光景が目の前で踊っている...", "Weird visions seem to dance before your eyes..."));
        (void)bss.mod_hallucination(5 + randint1(10));
        return;
    }

    if (cm_ptr->b < 45) {
        msg_print(_("あなたの頭は混乱した！", "Your brain is addled!"));
        (void)bss.mod_confusion(randnum1<short>(8));
        return;
    }

    if (cm_ptr->b < 90) {
        (void)bss.mod_stun(randnum1<short>(8));
        return;
    }

    msg_print(_("{}の力が制御できない氾流となって解放された！", "Your mind unleashes its power in an uncontrollable storm!"), cm_ptr->mind_explanation);
    project(player_ptr, PROJECT_WHO_UNCTRL_POWER, 2 + cm_ptr->plev / 10, player_ptr->y, player_ptr->x, cm_ptr->plev * 2, AttributeType::MANA,
        PROJECT_JUMP | PROJECT_KILL | PROJECT_GRID | PROJECT_ITEM);
    player_ptr->csp = std::max(0, player_ptr->csp - cm_ptr->plev * std::max(1, cm_ptr->plev / 10));
}

static void check_mind_mirror_master(PlayerType *player_ptr, cm_type *cm_ptr)
{
    if (cm_ptr->use_mind != MindKindType::MIRROR_MASTER) {
        return;
    }

    if (cm_ptr->b < 51) {
        return;
    }

    if (cm_ptr->b < 81) {
        msg_print(_("鏡の世界の干渉を受けた！", "Weird visions seem to dance before your eyes..."));
        teleport_player(player_ptr, 10, TELEPORT_PASSIVE);
        return;
    }

    if (cm_ptr->b < 96) {
        msg_print(_("まわりのものがキラキラ輝いている！", "Your brain is addled!"));
        (void)BadStatusSetter(player_ptr).mod_hallucination(5 + randint1(10));
        return;
    }

    msg_print(_("{}の力が制御できない氾流となって解放された！", "Your mind unleashes its power in an uncontrollable storm!"), cm_ptr->mind_explanation);
    project(player_ptr, PROJECT_WHO_UNCTRL_POWER, 2 + cm_ptr->plev / 10, player_ptr->y, player_ptr->x, cm_ptr->plev * 2, AttributeType::MANA,
        PROJECT_JUMP | PROJECT_KILL | PROJECT_GRID | PROJECT_ITEM);
    player_ptr->csp = std::max(0, player_ptr->csp - cm_ptr->plev * std::max(1, cm_ptr->plev / 10));
}

/*!
 * @brief 技に失敗したときの職業ごとの副作用を処理する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param cm_ptr 特殊能力の使用の情報
 * @details 狂戦士・忍者・踊り子には副作用が無い
 */
static void check_mind_class(PlayerType *player_ptr, cm_type *cm_ptr)
{
    if ((cm_ptr->use_mind == MindKindType::BERSERKER) || (cm_ptr->use_mind == MindKindType::NINJUTSU) || (cm_ptr->use_mind == MindKindType::DANCER)) {
        return;
    }

    if ((cm_ptr->use_mind == MindKindType::KI) && (cm_ptr->n != 5) && get_current_ki(player_ptr)) {
        msg_print(_("気が散ってしまった．．．", "Your improved Force has gone away..."));
        set_current_ki(player_ptr, true, 0);
    }

    if (randint1(100) >= (cm_ptr->chance / 2)) {
        return;
    }

    cm_ptr->b = randint1(100);
    check_mind_mindcrafter(player_ptr, cm_ptr);
    check_mind_mirror_master(player_ptr, cm_ptr);
}

/*!
 * @brief 特殊能力の種類に応じて技を使う
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param cm_ptr 特殊能力の使用の情報
 * @return 特殊能力の種類が分かれば true
 */
static bool switch_mind_class(PlayerType *player_ptr, cm_type *cm_ptr)
{
    switch (cm_ptr->use_mind) {
    case MindKindType::MINDCRAFTER:
        cm_ptr->cast = cast_mindcrafter_spell(player_ptr, i2enum<MindMindcrafterType>(cm_ptr->n));
        return true;
    case MindKindType::KI:
        cm_ptr->cast = cast_force_spell(player_ptr, i2enum<MindForceTrainerType>(cm_ptr->n));
        return true;
    case MindKindType::BERSERKER:
        cm_ptr->cast = cast_berserk_spell(player_ptr, i2enum<MindBerserkerType>(cm_ptr->n));
        return true;
    case MindKindType::MIRROR_MASTER:
        if (player_ptr->current_floor_ptr->grid_array[player_ptr->y][player_ptr->x].is_mirror()) {
            cm_ptr->on_mirror = true;
        }

        cm_ptr->cast = cast_mirror_spell(player_ptr, i2enum<MindMirrorMasterType>(cm_ptr->n));
        return true;
    case MindKindType::NINJUTSU:
        cm_ptr->cast = cast_ninja_spell(player_ptr, i2enum<MindNinjaType>(cm_ptr->n));
        return true;
    case MindKindType::DANCER:
        cm_ptr->cast = cast_dancer_spell(player_ptr, i2enum<MindDancerType>(cm_ptr->n));
        return true;
    default:
        msg_print(_("謎の能力:{}, {}", "Mystery power:{}, {}"), enum2i(cm_ptr->use_mind), cm_ptr->n);
        return false;
    }
}

/*!
 * @brief 技を使った後の行動力を決める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param cm_ptr 特殊能力の使用の情報
 */
static void mind_turn_passing(PlayerType *player_ptr, cm_type *cm_ptr)
{
    PlayerEnergy energy(player_ptr);
    if ((cm_ptr->use_mind == MindKindType::DANCER) && cm_ptr->cast) {
        if (const auto dancer_energy = MindDancer::get_spell_energy(i2enum<MindDancerType>(cm_ptr->n))) {
            energy.set_player_turn_energy(static_cast<ENERGY>(*dancer_energy));
            return;
        }
    }

    if (cm_ptr->on_mirror && PlayerClass(player_ptr).equals(PlayerClassType::MIRROR_MASTER)) {
        if (cm_ptr->n == 3 || cm_ptr->n == 5 || cm_ptr->n == 7 || cm_ptr->n == 16) {
            energy.set_player_turn_energy(50);
            return;
        }
    }

    energy.set_player_turn_energy(100);
}

static bool judge_mind_chance(PlayerType *player_ptr, cm_type *cm_ptr)
{
    if (!evaluate_percent(cm_ptr->chance)) {
        sound(SoundKind::ZAP);
        return switch_mind_class(player_ptr, cm_ptr) && cm_ptr->cast;
    }

    if (flush_failure) {
        flush();
    }

    msg_print(_("{}の集中に失敗した！", "You failed to concentrate hard enough for {}!"), cm_ptr->mind_explanation);
    sound(SoundKind::FAIL);
    check_mind_class(player_ptr, cm_ptr);
    return true;
}

static void mind_reflection(PlayerType *player_ptr, cm_type *cm_ptr)
{
    int oops = cm_ptr->mana_cost - cm_ptr->old_csp;
    if ((player_ptr->csp - cm_ptr->mana_cost) < 0) {
        player_ptr->csp_frac = 0;
    }

    player_ptr->csp = std::max(0, player_ptr->csp - cm_ptr->mana_cost);
    msg_print(_("{}を集中しすぎて気を失ってしまった！", "You faint from the effort!"), cm_ptr->mind_explanation);
    (void)BadStatusSetter(player_ptr).mod_paralysis(roll_spell_over_exertion_duration(oops));
    if (one_in_(2)) {
        return;
    }

    const auto perm = one_in_(4);
    msg_print(_("自分の精神を攻撃してしまった！", "You have damaged your mind!"));
    (void)dec_stat(player_ptr, A_WIS, 15 + randint1(10), perm);
}

/*!
 * @brief 技に使った MP・HP を減らす
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param cm_ptr 特殊能力の使用の情報
 * @details MP が足りないまま使ったときは反動を受ける。踊り子は MP を使わない
 */
static void process_hard_concentration(PlayerType *player_ptr, cm_type *cm_ptr)
{
    // 踊り子は MP を使わない (拍は技ごとに使う)
    if (cm_ptr->use_mind == MindKindType::DANCER) {
        return;
    }

    if ((cm_ptr->use_mind == MindKindType::BERSERKER) || (cm_ptr->use_mind == MindKindType::NINJUTSU)) {
        take_hit(player_ptr, DAMAGE_USELIFE, cm_ptr->mana_cost, _("過度の集中", "concentrating too hard"));
        DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::HP);
        return;
    }

    if (cm_ptr->mana_cost > cm_ptr->old_csp) {
        mind_reflection(player_ptr, cm_ptr);
        return;
    }

    player_ptr->csp -= cm_ptr->mana_cost;
    if (player_ptr->csp < 0) {
        player_ptr->csp = 0;
    }

    if ((cm_ptr->use_mind == MindKindType::MINDCRAFTER) && (cm_ptr->n == 13)) {
        player_ptr->csp = 0;
        player_ptr->csp_frac = 0;
    }
}

/*!
 * @brief 特殊技能コマンドのメインルーチン /
 */
void do_cmd_mind(PlayerType *player_ptr)
{
    cm_type tmp_cm;
    cm_type *cm_ptr = initialize_cm_type(player_ptr, &tmp_cm);
    if (cmd_limit_confused(player_ptr)) {
        return;
    }

    // 技の一覧は選び終えると消えるので、選んでいる間だけ登録する
    const auto is_selected = [player_ptr, cm_ptr] {
        BotDrawnScreenScope bot_screen;
        return MindPowerGetter(player_ptr).get_mind_power(&cm_ptr->n, false);
    }();
    if (!is_selected) {
        return;
    }

    switch_mind_kind(player_ptr, cm_ptr);
    const auto mind_chance = calc_mind_power_chance(player_ptr, cm_ptr->use_mind, cm_ptr->n);
    cm_ptr->chance = mind_chance.chance;
    cm_ptr->mana_cost = mind_chance.mana_cost;
    if (!check_mind_hp_mp_sufficiency(player_ptr, cm_ptr)) {
        return;
    }

    if (!judge_mind_chance(player_ptr, cm_ptr)) {
        return;
    }

    mind_turn_passing(player_ptr, cm_ptr);
    process_hard_concentration(player_ptr, cm_ptr);
    auto &dur = DeferredUpdateRequests::get_instance();
    dur.set_flag(MainWindowRedrawingFlag::MP);
}

/*!
 * @brief 技を調べるときの特殊能力の種類を職業から決める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 特殊能力の種類
 */
static MindKindType decide_use_mind_browse(PlayerType *player_ptr)
{
    switch (player_ptr->pclass) {
    case PlayerClassType::MINDCRAFTER:
        return MindKindType::MINDCRAFTER;
    case PlayerClassType::FORCETRAINER:
        return MindKindType::KI;
    case PlayerClassType::BERSERKER:
        return MindKindType::BERSERKER;
    case PlayerClassType::NINJA:
        return MindKindType::NINJUTSU;
    case PlayerClassType::MIRROR_MASTER:
        return MindKindType::MIRROR_MASTER;
    case PlayerClassType::DANCER:
        return MindKindType::DANCER;
    default:
        return (MindKindType)0; // 実質PlayerClassType::MINDCRAFTERと同じ.
    }
}

/*!
 * @brief 現在プレイヤーが使用可能な特殊技能の一覧表示 /
 */
void do_cmd_mind_browse(PlayerType *player_ptr)
{
    SPELL_IDX n = 0;
    MindKindType use_mind = decide_use_mind_browse(player_ptr);

    // 閲覧では技を選んで説明を出している間も一覧が残るので、閲覧を終えるまで登録する
    BotDrawnScreenScope bot_screen;
    screen_save();
    while (true) {
        if (!MindPowerGetter(player_ptr).get_mind_power(&n, true)) {
            screen_load();
            return;
        }

        term_erase(12, 21);
        term_erase(12, 20);
        term_erase(12, 19);
        term_erase(12, 18);
        term_erase(12, 17);
        term_erase(12, 16);
        display_wrap_around(mind_tips[enum2i(use_mind)][n], 62, 17, 15);

        switch (use_mind) {
        case MindKindType::MIRROR_MASTER:
        case MindKindType::NINJUTSU:
        case MindKindType::DANCER: {
            constexpr auto prompt = _("何かキーを押して下さい。", "Hit any key.");
            prt(prompt, 0, 0);
            (void)input_key_with_context(InputKind::ANY_KEY, prompt);
            break;
        }
        default:
            break;
        }
    }
}
