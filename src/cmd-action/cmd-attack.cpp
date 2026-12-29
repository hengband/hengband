/*!
 * @file cmd-attack.cpp
 * @brief 攻撃コマンド処理
 */

#include "cmd-action/cmd-attack.h"
#include "artifact/fixed-art-types.h"
#include "avatar/avatar.h"
#include "combat/attack-accuracy.h"
#include "combat/attack-criticality.h"
#include "core/asking-player.h"
#include "core/disturbance.h"
#include "core/stuff-handler.h"
#include "dungeon/dungeon-flag-types.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "monster/monster-damage.h"
#include "monster/monster-describer.h"
#include "monster/monster-status-setter.h"
#include "monster/monster-status.h"
#include "monster/monster-timed-effects.h"
#include "mutation/mutation-flag-types.h"
#include "player-attack/player-attack.h"
#include "player-base/player-class.h"
#include "player-info/equipment-info.h"
#include "player-info/samurai-data-type.h"
#include "player-status/player-energy.h"
#include "player-status/player-hand-types.h"
#include "player/attack-defense-types.h"
#include "player/player-damage.h"
#include "player/player-skill.h"
#include "player/player-status-flags.h"
#include "player/player-status.h"
#include "status/action-setter.h"
#include "system/angband-exceptions.h"
#include "system/dungeon/dungeon-definition.h"
#include "system/floor/floor-info.h"
#include "system/grid-type-definition.h"
#include "system/item/item-entity.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "timed-effect/timed-effects.h"
#include "tracking/lore-tracker.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "wizard/wizard-messages.h"
#include <array>

/*!
 * @brief プレイヤーの変異要素による打撃処理
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param m_idx 攻撃目標となったモンスターの参照ID
 * @param attack 変異要素による攻撃要素の種類
 * @param fear 攻撃を受けたモンスターが恐慌状態に陥ったかを返す参照ポインタ
 * @param mdeath 攻撃を受けたモンスターが死亡したかを返す参照ポインタ
 */
static void natural_attack(PlayerType *player_ptr, MONSTER_IDX m_idx, PlayerMutationType attack, bool *fear, bool *mdeath)
{
    WEIGHT n_weight = 0;
    auto &monster = player_ptr->current_floor_ptr->m_list[m_idx];
    const auto &monrace = monster.get_monrace();

    Dice dice{};
    concptr atk_desc;
    switch (attack) {
    case PlayerMutationType::SCOR_TAIL:
        dice = Dice(3, 7);
        n_weight = 5;
        atk_desc = _("尻尾", "tail");
        break;
    case PlayerMutationType::HORNS:
        dice = Dice(2, 6);
        n_weight = 15;
        atk_desc = _("角", "horns");
        break;
    case PlayerMutationType::BEAK:
        dice = Dice(2, 4);
        n_weight = 5;
        atk_desc = _("クチバシ", "beak");
        break;
    case PlayerMutationType::TRUNK:
        dice = Dice(1, 4);
        n_weight = 35;
        atk_desc = _("象の鼻", "trunk");
        break;
    case PlayerMutationType::TENTACLES:
        dice = Dice(2, 5);
        n_weight = 5;
        atk_desc = _("触手", "tentacles");
        break;
    default:
        THROW_EXCEPTION(std::range_error, _("未定義の部位", "undefined body part"));
    }

    const auto m_name = monster_desc(player_ptr, monster, 0);
    int bonus = player_ptr->to_h_m + (PlayerLevel::get_instance().current() * 6 / 5);
    int chance = (player_ptr->skill_thn + (bonus * BTH_PLUS_ADJ));

    bool is_hit = (monrace.kind_flags.has_not(MonsterKindType::QUANTUM)) || !randint0(2);
    is_hit &= test_hit_norm(player_ptr, chance, monrace.ac, monster.ml);
    if (!is_hit) {
        sound(SoundKind::MISS);
        msg_print(_("ミス！ {}にかわされた。", "You miss {}."), m_name);
        return;
    }

    sound(SoundKind::HIT);
    msg_print(_("{}を{}で攻撃した。", "You hit {} with your {}."), m_name, atk_desc);

    auto k = critical_norm(player_ptr, n_weight, bonus, dice.roll(), (int16_t)bonus, HISSATSU_NONE);
    k += player_ptr->to_d_m;
    if (k < 0) {
        k = 0;
    }

    k = mon_damage_mod(player_ptr, monster, k, false);
    msg_print_wizard_damage(*player_ptr->current_floor_ptr, monster, k);
    if (k > 0) {
        anger_monster(player_ptr, monster);
    }

    switch (attack) {
    case PlayerMutationType::SCOR_TAIL:
        project(player_ptr, 0, 0, monster.fy, monster.fx, k, AttributeType::POIS, PROJECT_KILL);
        *mdeath = !monster.is_valid();
        break;
    case PlayerMutationType::HORNS:
    case PlayerMutationType::BEAK:
    case PlayerMutationType::TRUNK:
    case PlayerMutationType::TENTACLES:
    default: {
        MonsterDamageProcessor mdp(player_ptr, m_idx, k, fear, AttributeType::ATTACK);
        *mdeath = mdp.mon_take_hit("");
        break;
    }
    }

    touch_zap_player(monster, player_ptr);
}

constexpr auto MUTATION_ATTACK_METHODS = std::to_array({
    PlayerMutationType::HORNS,
    PlayerMutationType::BEAK,
    PlayerMutationType::SCOR_TAIL,
    PlayerMutationType::TRUNK,
    PlayerMutationType::TENTACLES,
});

/*!
 * @brief 両手がふさがっているなど、どの手段でも近接攻撃ができないかを返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 攻撃できないなら true (突然変異による攻撃ができるときは false)
 */
bool cannot_attack_in_melee(PlayerType *player_ptr)
{
    return !can_attack_with_main_hand(player_ptr) && !can_attack_with_sub_hand(player_ptr) && player_ptr->muta.has_none_of(MUTATION_ATTACK_METHODS.begin(), MUTATION_ATTACK_METHODS.end());
}

/*!
 * @brief 『斬鉄剣』で、見えている女性のモンスターを攻撃できないかを返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param monster 攻撃する相手
 * @return 攻撃できないなら true (朦朧・混乱・幻覚のときや、相手が見えていないときは攻撃できる)
 */
bool is_attack_refused_by_zantetsu(PlayerType *player_ptr, const MonsterEntity &monster)
{
    const auto effects = player_ptr->effects();
    const auto is_unaware = effects->stun().is_active() || effects->confusion().is_active() || effects->hallucination().is_active() || !monster.ml;
    return monster.get_monrace().is_female() && !is_unaware && player_ptr->is_wielding(FixedArtifactId::ZANTETSU);
}

/*!
 * @brief プレイヤーの打撃処理メインルーチン。攻撃を断ったかどうかを区別して返す
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 攻撃目標のY座標
 * @param x 攻撃目標のX座標
 * @param mode 発動中の剣術ID
 * @return 攻撃できなかったとき (攻撃できない状態、友好的な相手への確認で断ったときなど) は tl::nullopt、攻撃したときは相手を倒したか
 * @details
 * If no "weapon" is available, then "punch" the monster one time.
 */
tl::optional<bool> try_cmd_attack(PlayerType *player_ptr, POSITION y, POSITION x, combat_options mode)
{
    const auto &floor = *player_ptr->current_floor_ptr;
    const auto &grid = floor.grid_array[y][x];
    const auto &monster = floor.m_list[grid.m_idx];
    const auto &monrace = monster.get_monrace();
    disturb(player_ptr, false, true);
    PlayerEnergy(player_ptr).set_player_turn_energy(100);
    if (cannot_attack_in_melee(player_ptr)) {
        sound(SoundKind::ATTACK_FAILED);
        msg_print(_("{}攻撃できない。", "You cannot attack."), (empty_hands(player_ptr, false) == EMPTY_HAND_NONE) ? "両手がふさがって" : "");
        return tl::nullopt;
    }

    const auto m_name = monster_desc(player_ptr, monster, 0);
    const auto effects = player_ptr->effects();
    const auto is_hallucinated = effects->hallucination().is_active();
    if (monster.ml) {
        if (!is_hallucinated) {
            LoreTracker::get_instance().set_trackee(monster.ap_r_idx);
        }

        health_track(*player_ptr->current_floor_ptr, grid.m_idx);
    }

    const auto is_confused = effects->confusion().is_active();
    const auto is_stunned = effects->stun().is_active();
    if (is_attack_refused_by_zantetsu(player_ptr, monster)) {
        sound(SoundKind::ATTACK_FAILED);
        msg_print(_("拙者、おなごは斬れぬ！", "I can not attack women!"));
        return tl::nullopt;
    }

    if (floor.get_dungeon_definition().flags.has(DungeonFeatureType::NO_MELEE)) {
        sound(SoundKind::ATTACK_FAILED);
        msg_print(_("なぜか攻撃することができない。", "Something prevents you from attacking."));
        return tl::nullopt;
    }

    if (!monster.is_hostile() && !(is_stunned || is_confused || is_hallucinated || is_shero(player_ptr) || !monster.ml)) {
        if (player_ptr->is_wielding(FixedArtifactId::STORMBRINGER)) {
            msg_print(_("黒い刃は強欲に{}を攻撃した！", "Your black blade greedily attacks {}!"), m_name);
            chg_virtue(player_ptr, Virtue::INDIVIDUALISM, 1);
            chg_virtue(player_ptr, Virtue::HONOUR, -1);
            chg_virtue(player_ptr, Virtue::JUSTICE, -1);
            chg_virtue(player_ptr, Virtue::COMPASSION, -1);
        } else if (!PlayerClass(player_ptr).equals(PlayerClassType::BERSERKER)) {
            if (input_check(_("本当に攻撃しますか？", "Really hit it? "))) {
                chg_virtue(player_ptr, Virtue::INDIVIDUALISM, 1);
                chg_virtue(player_ptr, Virtue::HONOUR, -1);
                chg_virtue(player_ptr, Virtue::JUSTICE, -1);
                chg_virtue(player_ptr, Virtue::COMPASSION, -1);
            } else {
                msg_print(_("{}を攻撃するのを止めた。", "You stop to avoid hitting {}."), m_name);
                return tl::nullopt;
            }
        }
    }

    if (effects->fear().is_active()) {
        if (monster.ml) {
            sound(SoundKind::ATTACK_FAILED);
            msg_print(_("恐くて{}を攻撃できない！", "You are too fearful to attack {}!"), m_name);
        } else {
            sound(SoundKind::ATTACK_FAILED);
            msg_print(_("そっちには何か恐いものがいる！", "There is something scary in your way!"));
        }

        (void)player_ptr->current_floor_ptr->set_monster_timed_effect(grid.m_idx, MonsterTimedEffect::SLEEP, 0);
        return tl::nullopt;
    }

    if (monster.has_timed_effect(MonsterTimedEffect::SLEEP)) {
        if (monrace.kind_flags.has_not(MonsterKindType::EVIL) || one_in_(5)) {
            chg_virtue(player_ptr, Virtue::COMPASSION, -1);
        }
        if (monrace.kind_flags.has_not(MonsterKindType::EVIL) || one_in_(5)) {
            chg_virtue(player_ptr, Virtue::HONOUR, -1);
        }
    }

    if (can_attack_with_main_hand(player_ptr) && can_attack_with_sub_hand(player_ptr)) {
        if (((player_ptr->skill_exp[PlayerSkillKindType::TWO_WEAPON] - 1000) / 200) < monrace.level) {
            PlayerSkill(player_ptr).gain_two_weapon_skill_exp();
        }
    }

    if (player_ptr->riding) {
        PlayerSkill(player_ptr).gain_riding_skill_exp_on_melee_attack(monrace);
    }

    player_ptr->riding_t_m_idx = grid.m_idx;
    bool fear = false;
    bool mdeath = false;
    if (can_attack_with_main_hand(player_ptr)) {
        exe_player_attack_to_monster(player_ptr, y, x, &fear, &mdeath, 0, mode);
    }
    if (can_attack_with_sub_hand(player_ptr) && !mdeath) {
        exe_player_attack_to_monster(player_ptr, y, x, &fear, &mdeath, 1, mode);
    }

    // 影踏みは当たれば必ず会心の攻撃なので、会心にならない自然攻撃は加えない
    if (!mdeath && (mode != DANCER_SHADOW_STEP)) {
        for (auto m : MUTATION_ATTACK_METHODS) {
            if (player_ptr->muta.has(m) && !mdeath) {
                natural_attack(player_ptr, grid.m_idx, m, &fear, &mdeath);
            }
        }
    }

    // カオス武器で変身した相手は別の番号へ置き直されているので、座標から取り直す
    const auto &monster_attacked = floor.m_list[grid.m_idx];
    if (fear && monster_attacked.ml && !mdeath) {
        sound(SoundKind::FLEE);
        msg_print(_("{}は恐怖して逃げ出した！", "{} flees in terror!"), str_upcase_first(monster_desc(player_ptr, monster_attacked, 0)));
    }

    if (PlayerClass(player_ptr).samurai_stance_is(SamuraiStanceType::IAI) && ((mode != HISSATSU_IAI) || mdeath)) {
        set_action(player_ptr, ACTION_NONE);
    }

    return mdeath;
}

/*!
 * @brief プレイヤーの打撃処理メインルーチン
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param y 攻撃目標のY座標
 * @param x 攻撃目標のX座標
 * @param mode 発動中の剣術ID
 * @return 攻撃して相手を倒したら true (攻撃しなかったときは false)
 */
bool do_cmd_attack(PlayerType *player_ptr, POSITION y, POSITION x, combat_options mode)
{
    return try_cmd_attack(player_ptr, y, x, mode).value_or(false);
}

/*!
 * @brief コマンドの対象のマスに立ちふさがっているモンスターを攻撃する
 * @param player_ptr プレイヤーへの参照ポインタ
 * @param pos 対象のマスの座標
 * @details 扉を開けるなどのコマンドで、対象のマスにモンスターがいたときに使う。
 * ゲームのターンは do_cmd_attack() が消費する。
 */
void attack_blocking_monster(PlayerType *player_ptr, const Pos2D &pos)
{
    msg_print(_("モンスターが立ちふさがっている！", "There is a monster in the way!"));
    do_cmd_attack(player_ptr, pos.y, pos.x, HISSATSU_NONE);
}
