#include "mspell/mspell-summon.h"
#include "core/disturbance.h"
#include "effect/attribute-types.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "game-option/birth-options.h"
#include "monster-floor/monster-summon.h"
#include "monster-floor/place-monster-types.h"
#include "monster/monster-describer.h"
#include "monster/monster-description-types.h"
#include "monster/monster-info.h"
#include "monster/monster-status.h"
#include "mspell/mspell-result.h"
#include "mspell/mspell-util.h"
#include "mspell/specified-summon.h"
#include "spell-kind/spells-launcher.h"
#include "spell/spells-summon.h"
#include "spell/summon-types.h"
#include "system/enums/monrace/monrace-id.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "timed-effect/timed-effects.h"
#include "util/bit-flags-calculator.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include <fmt/format.h>
#include <string_view>

//! 盲目のときに、モンスターが召喚呪文を唱えたことを伝えるメッセージ
constexpr MSpellMessageFormat MUMBLES = _("{}が何かをつぶやいた。", "{} mumbles.");

/* summoning number */
constexpr int S_NUM_6 = 6;
constexpr int S_NUM_4 = 4;

//! 1 体を召喚する呪文で、盲目のプレイヤーに召喚されたことを伝えるメッセージ (S_ANGEL は 1 体だけ召喚できたときに使う)
constexpr std::string_view HEAR_SOMETHING_APPEAR = _("何かが間近に現れた音がする。", "You hear something appear nearby.");

//! 複数を召喚しようとする呪文で、盲目のプレイヤーに召喚されたことを伝えるメッセージ (1 体だけ召喚できたときも使う。S_ANGEL は 2 体以上召喚できたときに使う)
constexpr std::string_view HEAR_MANY_THINGS_APPEAR = _("多くのものが間近に現れた音がする。", "You hear many things appear nearby.");

/*!
 * @brief モンスターが召喚呪文を使った際にプレイヤーの連続行動を止める処理 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 * @param known モンスターが近くにいる場合TRUE
 * @param see_either モンスターを視認可能な場合TRUE
 */
static void summon_disturb(PlayerType *player_ptr, int target_type, bool known, bool see_either)
{
    bool mon_to_mon = target_type == MONSTER_TO_MONSTER;
    bool mon_to_player = target_type == MONSTER_TO_PLAYER;
    if (mon_to_player || (mon_to_mon && known && see_either)) {
        disturb(player_ptr, true, true);
    }
}

/*!
 * @brief 召喚でユニーク・モンスターを許すかを決める
 * @param floor フロアへの参照
 * @param m_idx 呪文を唱えるモンスターID
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 * @return 許すならPM_ALLOW_UNIQUE
 * @details プレイヤーが対象なら常に許し、モンスターが対象なら唱えたモンスターがペットでないときだけ許す。
 */
static BIT_FLAGS decide_unique_mode(const FloorType &floor, MONSTER_IDX m_idx, int target_type)
{
    if ((target_type == MONSTER_TO_PLAYER) || !floor.m_list[m_idx].is_pet()) {
        return PM_ALLOW_UNIQUE;
    }

    return 0;
}

/*!
 * @brief 召喚呪文を唱えたメッセージを出し、プレイヤーの連続行動を止める
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 * @param to_player プレイヤーが対象で盲目でないときのメッセージ
 * @param to_mons モンスターが対象で盲目でないときのメッセージ
 * @details 盲目のときは、対象にかかわらず何かをつぶやいたと伝える。
 * モンスターが対象のときは、唱えたモンスターと対象のどちらかがプレイヤーの近くにいて、かつどちらかが見えるときだけ、
 * メッセージを出して連続行動を止める (どちらかが近くにいても、どちらも見えないときは物音を立てる)。
 */
static void announce_summon_spell(PlayerType *player_ptr, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type, MSpellMessageFormat to_player, MSpellMessageFormat to_mons)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto see_either = see_monster(player_ptr, m_idx) || see_monster(player_ptr, t_idx);
    const auto known = monster_near_player(floor, m_idx, t_idx);
    const mspell_cast_msg_blind msg(MUMBLES, to_player, to_mons);
    monspell_message(player_ptr, m_idx, t_idx, msg, target_type);
    summon_disturb(player_ptr, target_type, known, see_either);
}

/*!
 * @brief 召喚呪文を唱えたメッセージを出し、プレイヤーの連続行動を止める (プレイヤーとモンスターのどちらが対象でも同じメッセージ)
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 * @param message 盲目でないときのメッセージ
 */
static void announce_summon_spell(PlayerType *player_ptr, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type, MSpellMessageFormat message)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, message, message);
}

/*!
 * @brief 指定したレベルでモンスターを召喚する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param rlev 召喚のレベル
 * @param m_idx 呪文を唱えるモンスターID
 * @param type 召喚するモンスターの種類
 * @param num 召喚を試みる回数
 * @param mode 召喚のモード
 * @return 召喚できたモンスターの数
 */
static int summon_monsters(PlayerType *player_ptr, POSITION y, POSITION x, DEPTH rlev, MONSTER_IDX m_idx, summon_type type, int num, BIT_FLAGS mode)
{
    auto count = 0;
    for (auto k = 0; k < num; k++) {
        if (summon_specific(player_ptr, y, x, rlev, type, mode, m_idx)) {
            count++;
        }
    }

    return count;
}

/*!
 * @brief 呪文を唱えたモンスターのレベルでモンスターを召喚する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param type 召喚するモンスターの種類
 * @param num 召喚を試みる回数
 * @param mode 召喚のモード
 * @return 召喚できたモンスターの数
 */
static int summon_monsters(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, summon_type type, int num, BIT_FLAGS mode)
{
    const auto rlev = monster_level_idx(*player_ptr->current_floor_ptr, m_idx);
    return summon_monsters(player_ptr, y, x, rlev, m_idx, type, num, mode);
}

/*!
 * @brief 召喚した後に、盲目のプレイヤーに召喚されたことを伝え、モンスター同士なら物音を立てる (近くにいるかを渡す版)
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 * @param count 召喚できたモンスターの数
 * @param known 唱えたモンスターと対象のどちらかがプレイヤーの近くにいるか
 * @param blind_message プレイヤーが対象で盲目のときに伝えるメッセージ
 * @return 呪文の結果。プレイヤーが対象ならラーニング可。
 * @details 盲目のときのメッセージと物音は、どちらも 1 体以上召喚できたときだけ行う。盲目のときのメッセージはプレイヤーが対象のときに伝え、
 * 物音はモンスターが対象で、唱えたモンスターと対象のどちらかがプレイヤーの近くにいて、対象が見えないときに立てる。
 */
static MonsterSpellResult finish_summon_spell_with_nearness(PlayerType *player_ptr, MONSTER_IDX t_idx, int target_type, int count, bool known, std::string_view blind_message)
{
    auto res = MonsterSpellResult::make_valid();
    res.learnable = target_type == MONSTER_TO_PLAYER;
    if (count == 0) {
        return res;
    }

    if (target_type == MONSTER_TO_PLAYER) {
        if (player_ptr->effects()->blindness().is_active()) {
            msg_print(blind_message);
        }

        return res;
    }

    if (known && !see_monster(player_ptr, t_idx)) {
        player_ptr->current_floor_ptr->monster_noise = true;
    }

    return res;
}

/*!
 * @brief 召喚した後に、盲目のプレイヤーに召喚されたことを伝え、モンスター同士なら物音を立てる
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 * @param count 召喚できたモンスターの数
 * @param blind_message プレイヤーが対象で盲目のときに伝えるメッセージ
 * @return 呪文の結果。プレイヤーが対象ならラーニング可。
 * @details 近くにいるかは、召喚した後に求める。
 */
static MonsterSpellResult finish_summon_spell(PlayerType *player_ptr, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type, int count, std::string_view blind_message)
{
    const auto known = monster_near_player(*player_ptr->current_floor_ptr, m_idx, t_idx);
    return finish_summon_spell_with_nearness(player_ptr, t_idx, target_type, count, known, blind_message);
}

static void decide_summon_kin_caster(
    PlayerType *player_ptr, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type, std::string_view m_name, const bool known)
{
    auto &floor = *player_ptr->current_floor_ptr;
    const auto &monster = floor.m_list[m_idx];
    bool see_either = see_monster(player_ptr, m_idx) || see_monster(player_ptr, t_idx);
    bool mon_to_mon = target_type == MONSTER_TO_MONSTER;
    bool mon_to_player = target_type == MONSTER_TO_PLAYER;

    if (monster.r_idx == MonraceId::SERPENT || monster.r_idx == MonraceId::ZOMBI_SERPENT) {
        mspell_cast_msg_blind msg(MUMBLES,
            _("{}がダンジョンの主を召喚した。", "{} magically summons guardians of dungeons."),
            _("{}がダンジョンの主を召喚した。", "{} magically summons guardians of dungeons."));

        monspell_message(player_ptr, m_idx, t_idx, msg, target_type);
        return;
    }

    if (monster.r_idx == MonraceId::PERORODZILLA) {
        mspell_cast_msg_blind msg(_("{}が何かを吐き出す音がした。", "You hear {2} vomit something."),
            _("{}が小さなペロロを吐き出した！", "{} vomits minion Peroros!"),
            _("{}が小さなペロロを吐き出した！", "{} vomits minion Peroros!"));

        monspell_message(player_ptr, m_idx, t_idx, msg, target_type);
        return;
    }

    summon_disturb(player_ptr, target_type, known, see_either);

    if (player_ptr->effects()->blindness().is_active()) {
        if (mon_to_player) {
            msg_print(_("{}が何かをつぶやいた。", "{} mumbles."), str_upcase_first(m_name));
        }
    } else if (mon_to_player || (mon_to_mon && known && see_either)) {
#ifdef JP
        msg_print("{}が魔法で{}を召喚した。", m_name, monster.get_pronoun_of_summoned_kin());
#else
        const auto m_poss = monster_desc(player_ptr, monster, MD_PRON_VISIBLE | MD_POSSESSIVE);
        msg_print("{} magically summons {} {}.", str_upcase_first(m_name), m_poss, monster.get_pronoun_of_summoned_kin());
#endif
    }

    if (mon_to_mon && known && !see_either) {
        floor.monster_noise = true;
    }
}

/*!
 * @brief RF6_S_KINの処理。救援召喚。使用するモンスターの種類により、実処理に分岐させる。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_KIN(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    auto &floor = *player_ptr->current_floor_ptr;
    const auto &monster = floor.m_list[m_idx];
    const auto rlev = monster_level_idx(floor, m_idx);
    const auto m_name = monster_name(player_ptr, m_idx);

    const auto see_either = see_monster(player_ptr, m_idx) || see_monster(player_ptr, t_idx);
    const auto known = monster_near_player(floor, m_idx, t_idx);

    summon_disturb(player_ptr, target_type, known, see_either);

    decide_summon_kin_caster(player_ptr, m_idx, t_idx, target_type, m_name, known);
    int count = 0;
    switch (monster.r_idx) {
    case MonraceId::MENELDOR:
    case MonraceId::GWAIHIR:
    case MonraceId::THORONDOR:
        count += summon_EAGLE(player_ptr, y, x, rlev, m_idx);
        break;
    case MonraceId::BULLGATES:
        count += summon_EDGE(player_ptr, y, x, rlev, m_idx);
        break;
    case MonraceId::SERPENT:
    case MonraceId::ZOMBI_SERPENT:
        count += summon_guardian(player_ptr, y, x, rlev, m_idx, t_idx, target_type);
        break;
    case MonraceId::TIAMAT:
        count += summon_HIGHEST_DRAGON(player_ptr, y, x, m_idx);
        break;
    case MonraceId::CALDARM:
        count += summon_LOCKE_CLONE(player_ptr, y, x, m_idx);
        break;
    case MonraceId::LOUSY:
        count += summon_LOUSE(player_ptr, y, x, rlev, m_idx);
        break;
    case MonraceId::VAIF:
        count += summon_MOAI(player_ptr, y, x, rlev, m_idx);
        break;
    case MonraceId::DEMON_SLAYER_SENIOR:
        count += summon_DEMON_SLAYER(player_ptr, y, x, m_idx);
        break;
    case MonraceId::ALDUIN:
        count += summon_HIGHEST_DRAGON(player_ptr, y, x, m_idx);
        break;
    case MonraceId::MIRAAK:
        count += summon_APOCRYPHA(player_ptr, y, x, m_idx);
        break;
    case MonraceId::IMHOTEP:
        count += summon_PYRAMID(player_ptr, y, x, rlev, m_idx);
        break;
    case MonraceId::JOBZ:
        count += summon_EYE_PHORN(player_ptr, y, x, rlev, m_idx);
        break;
    case MonraceId::QUEEN_VESPOID:
        count += summon_VESPOID(player_ptr, y, x, rlev, m_idx);
        break;
    case MonraceId::YENDOR_WIZARD_1:
        count += summon_YENDER_WIZARD(player_ptr, y, x, m_idx);
        break;
    case MonraceId::LEE_QIEZI:
        msg_print(_("しかし、誰も来てくれなかった…。", "However, no one answered the call..."));
        break;
    case MonraceId::THUNDERS:
        count += summon_THUNDERS(player_ptr, y, x, rlev, m_idx);
        break;
    case MonraceId::OOTSUKI:
        count += summon_PLASMA(player_ptr, y, x, rlev, m_idx);
        break;
    case MonraceId::LAFFEY_II:
        count += summon_LAFFEY_II(player_ptr, Pos2D(y, x), m_idx);
        break;
    case MonraceId::HUNGRY_OLD_MAN:
        count += summon_POLYGON(player_ptr, y, x, m_idx);
        break;
    case MonraceId::PERORODZILLA:
        count += summon_PEROROMINION(player_ptr, y, x, m_idx);
        break;
    default:
        count += summon_monsters(player_ptr, y, x, rlev, m_idx, SUMMON_KIN, S_NUM_4, PM_ALLOW_GROUP);
        break;
    }

    return finish_summon_spell_with_nearness(player_ptr, t_idx, target_type, count, known, HEAR_MANY_THINGS_APPEAR);
}

/*!
 * @brief RF6_S_CYBERの処理。サイバー・デーモン召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_CYBER(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}がサイバーデーモンを召喚した！", "{} magically summons Cyberdemons!"));

    const auto &monster = player_ptr->current_floor_ptr->m_list[m_idx];
    const auto is_friendly_to_monster = monster.is_friendly() && (target_type == MONSTER_TO_MONSTER);
    const auto count = is_friendly_to_monster ? summon_monsters(player_ptr, y, x, m_idx, SUMMON_CYBER, 1, PM_ALLOW_GROUP) : summon_cyber(player_ptr, y, x, m_idx);

    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, _("重厚な足音が近くで聞こえる。", "You hear heavy steps nearby."));
}

/*!
 * @brief RF6_S_MONSTERの処理。モンスター一体召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_MONSTER(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法で仲間を召喚した！", "{} magically summons help!"));

    // モンスターが対象のときは、群れでの召喚を許さない
    auto mode = decide_unique_mode(*player_ptr->current_floor_ptr, m_idx, target_type);
    if (target_type == MONSTER_TO_PLAYER) {
        mode |= PM_ALLOW_GROUP;
    }

    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_NONE, 1, mode);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, HEAR_SOMETHING_APPEAR);
}

/*!
 * @brief RF6_S_MONSTERSの処理。モンスター複数召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_MONSTERS(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法でモンスターを召喚した！", "{} magically summons monsters!"));
    const auto mode = PM_ALLOW_GROUP | decide_unique_mode(*player_ptr->current_floor_ptr, m_idx, target_type);
    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_NONE, S_NUM_6, mode);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, HEAR_MANY_THINGS_APPEAR);
}

/*!
 * @brief RF6_S_ANTの処理。アリ召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_ANT(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法でアリを召喚した。", "{} magically summons ants."));
    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_ANT, S_NUM_6, PM_ALLOW_GROUP);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, HEAR_MANY_THINGS_APPEAR);
}

/*!
 * @brief RF6_S_SPIDERの処理。クモ召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_SPIDER(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法でクモを召喚した。", "{} magically summons spiders."));
    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_SPIDER, S_NUM_6, PM_ALLOW_GROUP);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, HEAR_MANY_THINGS_APPEAR);
}

/*!
 * @brief RF6_S_HOUNDの処理。ハウンド召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_HOUND(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法でハウンドを召喚した。", "{} magically summons hounds."));
    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_HOUND, S_NUM_4, PM_ALLOW_GROUP);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, HEAR_MANY_THINGS_APPEAR);
}

/*!
 * @brief RF6_S_HYDRAの処理。ヒドラ召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_HYDRA(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法でヒドラを召喚した。", "{} magically summons hydras."));
    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_HYDRA, S_NUM_4, PM_ALLOW_GROUP);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, HEAR_MANY_THINGS_APPEAR);
}

/*!
 * @brief RF6_S_ANGELの処理。天使一体召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_ANGEL(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法で天使を召喚した！", "{} magically summons an angel!"));

    const auto &monrace = player_ptr->current_floor_ptr->m_list[m_idx].get_monrace();
    auto num = 1;
    if (monrace.kind_flags.has(MonsterKindType::UNIQUE)) {
        num += monrace.level / 40;
    }

    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_ANGEL, num, PM_ALLOW_GROUP);
    const auto blind_message = (count < 2) ? HEAR_SOMETHING_APPEAR : HEAR_MANY_THINGS_APPEAR;
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, blind_message);
}

/*!
 * @brief RF6_S_DEMONの処理。デーモン一体召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_DEMON(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}は魔法で混沌の宮廷から悪魔を召喚した！", "{} magically summons a demon from the Courts of Chaos!"));
    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_DEMON, 1, PM_ALLOW_GROUP);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, HEAR_SOMETHING_APPEAR);
}

/*!
 * @brief RF6_S_UNDEADの処理。アンデッド一体召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_UNDEAD(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法でアンデッドの強敵を召喚した！", "{} magically summons an undead adversary!"),
        _("{}が魔法でアンデッドを召喚した。", "{} magically summons undead."));
    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_UNDEAD, 1, PM_ALLOW_GROUP);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, HEAR_SOMETHING_APPEAR);
}

/*!
 * @brief RF6_S_DRAGONの処理。ドラゴン一体召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_DRAGON(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法でドラゴンを召喚した！", "{} magically summons a dragon!"));
    const auto mode = PM_ALLOW_GROUP | decide_unique_mode(*player_ptr->current_floor_ptr, m_idx, target_type);
    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_DRAGON, 1, mode);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, HEAR_SOMETHING_APPEAR);
}

/*!
 * @brief RF6_S_HI_UNDEADの処理。強力なアンデッド召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_HI_UNDEAD(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto &monster = floor.m_list[m_idx];
    const auto see_either = see_monster(player_ptr, m_idx) || see_monster(player_ptr, t_idx);
    const auto known = monster_near_player(floor, m_idx, t_idx);
    summon_disturb(player_ptr, target_type, known, see_either);

    auto count = 0;
    if (monster.can_ring_boss_call_nazgul() && (target_type == MONSTER_TO_PLAYER)) {
        count = summon_NAZGUL(player_ptr, y, x, m_idx);
    } else {
        mspell_cast_msg_blind msg(MUMBLES,
            _("{}が魔法で強力なアンデッドを召喚した！", "{} magically summons greater undead!"),
            _("{}が魔法でアンデッドを召喚した。", "{} magically summons undead."));
        monspell_message(player_ptr, m_idx, t_idx, msg, target_type);
        const auto mode = PM_ALLOW_GROUP | decide_unique_mode(floor, m_idx, target_type);
        count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_HI_UNDEAD, S_NUM_6, mode);
    }

    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, _("間近で何か多くのものが這い回る音が聞こえる。", "You hear many creepy things appear nearby."));
}

/*!
 * @brief RF6_S_HI_DRAGONの処理。古代ドラゴン召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_HI_DRAGON(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法で古代ドラゴンを召喚した！", "{} magically summons ancient dragons!"));
    const auto mode = PM_ALLOW_GROUP | decide_unique_mode(*player_ptr->current_floor_ptr, m_idx, target_type);
    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_HI_DRAGON, S_NUM_4, mode);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, _("多くの力強いものが間近に現れた音が聞こえる。", "You hear many powerful things appear nearby."));
}

/*!
 * @brief RF6_S_AMBERITESの処理。アンバーの王族召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_AMBERITES(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}がアンバーの王族を召喚した！", "{} magically summons Lords of Amber!"));
    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_AMBERITES, S_NUM_4, PM_ALLOW_GROUP | PM_ALLOW_UNIQUE);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, _("何者かが次元を超えて現れた気配がした。", "You feel shadow shifting by immortal beings."));
}

/*!
 * @brief RF6_S_UNIQUEの処理。ユニーク・モンスター召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_UNIQUE(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法で特別な強敵を召喚した！", "{} magically summons special opponents!"));

    // 1 回目の召喚の途中で唱えたモンスターが倒れても、2 回目も同じレベルで召喚する
    const auto rlev = monster_level_idx(*player_ptr->current_floor_ptr, m_idx);
    constexpr BIT_FLAGS mode = PM_ALLOW_GROUP | PM_ALLOW_UNIQUE;
    auto count = summon_monsters(player_ptr, y, x, rlev, m_idx, SUMMON_UNIQUE, S_NUM_4, mode);
    const auto uniques_are_summoned = count > 0;

    // ユニーク・モンスターを召喚できなかった分は、唱えたモンスターの属性に応じたモンスターを召喚する
    const auto &monster = player_ptr->current_floor_ptr->m_list[m_idx];
    summon_type non_unique_type = SUMMON_HI_UNDEAD;
    if ((monster.sub_align & (SUB_ALIGN_GOOD | SUB_ALIGN_EVIL)) == (SUB_ALIGN_GOOD | SUB_ALIGN_EVIL)) {
        non_unique_type = SUMMON_NONE;
    } else if (monster.sub_align & SUB_ALIGN_GOOD) {
        non_unique_type = SUMMON_ANGEL;
    }

    count += summon_monsters(player_ptr, y, x, rlev, m_idx, non_unique_type, S_NUM_4 - count, mode);
    const auto blind_message = fmt::format(_("多くの{}が間近に現れた音が聞こえる。", "You hear many {} appear nearby."),
        uniques_are_summoned ? _("力強いもの", "powerful things") : _("もの", "things"));
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, blind_message);
}

/*!
 * @brief RF6_S_DEAD_UNIQUEの処理。撃破済みユニーク・モンスターをクローンとして召喚。 /
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 対象の地点のy座標
 * @param x 対象の地点のx座標
 * @param m_idx 呪文を唱えるモンスターID
 * @param t_idx 呪文を受けるモンスターID。プレイヤーの場合はdummyで0とする。
 * @param target_type プレイヤーを対象とする場合MONSTER_TO_PLAYER、モンスターを対象とする場合MONSTER_TO_MONSTER
 *
 * プレイヤーが対象ならラーニング可。
 */
MonsterSpellResult spell_RF6_S_DEAD_UNIQUE(PlayerType *player_ptr, POSITION y, POSITION x, MONSTER_IDX m_idx, MONSTER_IDX t_idx, int target_type)
{
    announce_summon_spell(player_ptr, m_idx, t_idx, target_type, _("{}が魔法で特別な強敵を蘇らせた！", "{} magically animates special opponents!"));
    const auto count = summon_monsters(player_ptr, y, x, m_idx, SUMMON_DEAD_UNIQUE, S_NUM_4, PM_ALLOW_GROUP | PM_ALLOW_UNIQUE | PM_CLONE);
    return finish_summon_spell(player_ptr, m_idx, t_idx, target_type, count, _("多くの力強いものが間近に蘇った音が聞こえる。", "You hear many powerful things animate nearby."));
}
