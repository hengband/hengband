/*!
 * @file snatcher-body-attack.cpp
 * @date 2026/12/20
 * @brief 憑依術師が武器を持たずに、憑依先モンスターの打撃で近接攻撃する処理の実装
 */

#include "player-attack/snatcher-body-attack.h"
#include "combat/attack-accuracy.h"
#include "effect/attribute-types.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "floor/geometry.h"
#include "hpmp/hp-mp-processor.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "mind/snatcher.h"
#include "monster-attack/monster-attack-table.h"
#include "monster-race/race-behavior-flags.h"
#include "monster-race/race-brightness-flags.h"
#include "monster-race/race-flags-resistance.h"
#include "monster/monster-damage.h"
#include "monster/monster-describer.h"
#include "monster/monster-info.h"
#include "monster/monster-status-setter.h"
#include "monster/monster-status.h"
#include "monster/monster-timed-effects.h"
#include "player-attack/snatcher-blow-effect.h"
#include "player/attack-defense-types.h"
#include "player/player-damage.h"
#include "spell-kind/earthquake.h"
#include "spell-kind/spells-teleport.h"
#include "system/angband-system.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/gamevalue.h"
#include "system/grid-type-definition.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-record.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "util/bit-flags-calculator.h"
#include "util/dice.h"
#include "util/string-processor.h"
#include "view/display-messages.h"
#include "world/world.h"
#include <algorithm>
#include <fmt/format.h>

struct SnatcherBodyAttack::BlowMethodInfo {
    RaceBlowMethodType method;
    const char *act; //!< 攻撃メッセージ。{} には対象の名前が入る
    bool touched; //!< 相手に直接触れる攻撃か (触れると相手のオーラの反撃を受ける)
    bool is_melee; //!< 外れた際に「ミス」と表示するか

    static const BlowMethodInfo *find(RaceBlowMethodType method);
};

/*!
 * @brief 打撃のメソッドから、メッセージと性質を探す
 * @return 該当が無ければ nullptr
 */
const SnatcherBodyAttack::BlowMethodInfo *SnatcherBodyAttack::BlowMethodInfo::find(RaceBlowMethodType method)
{
    static constexpr BlowMethodInfo TABLE[] = {
        { RaceBlowMethodType::HIT, _("{}を殴った。", "hits {}."), true, true },
        { RaceBlowMethodType::TOUCH, _("{}を触った。", "touches {}."), true, true },
        { RaceBlowMethodType::PUNCH, _("{}をパンチした。", "punches {}."), true, true },
        { RaceBlowMethodType::KICK, _("{}を蹴った。", "kicks {}."), true, true },
        { RaceBlowMethodType::CLAW, _("{}をひっかいた。", "claws {}."), true, true },
        { RaceBlowMethodType::BITE, _("{}を噛んだ。", "bites {}."), true, true },
        { RaceBlowMethodType::STING, _("{}を刺した。", "stings {}."), true, true },
        { RaceBlowMethodType::SLASH, _("{}を斬った。", "slashs {}."), false, true },
        { RaceBlowMethodType::BUTT, _("{}を角で突いた。", "butts {}."), true, true },
        { RaceBlowMethodType::CRUSH, _("{}に体当りした。", "crushes {}."), true, true },
        { RaceBlowMethodType::ENGULF, _("{}を飲み込んだ。", "engulfs {}."), true, true },
        { RaceBlowMethodType::CHARGE, _("{}に請求書をよこした。", "charges {}."), false, true },
        { RaceBlowMethodType::CRAWL, _("{}の体の上を這い回った。", "crawls on {}."), true, false },
        { RaceBlowMethodType::DROOL, _("{}によだれをたらした。", "drools on {}."), false, false },
        { RaceBlowMethodType::SPIT, _("{}に唾を吐いた。", "spits on {}."), false, false },
        { RaceBlowMethodType::EXPLODE, _("爆発した。", "explodes."), false, false },
        { RaceBlowMethodType::GAZE, _("{}をにらんだ。", "gazes at {}."), false, false },
        { RaceBlowMethodType::WAIL, _("{}に泣きついた。", "wails at {}."), false, false },
        { RaceBlowMethodType::SPORE, _("{}に胞子を飛ばした。", "releases spores at {}."), false, false },
        { RaceBlowMethodType::XXX4, _("{}にXXX4を飛ばした。", "projects XXX4's at {}."), false, false },
        { RaceBlowMethodType::BEG, _("{}に金をせがんだ。", "begs {} for money."), false, false },
        { RaceBlowMethodType::INSULT, _("{}を侮辱した。", "insults {}."), false, false },
        { RaceBlowMethodType::MOAN, _("{}にむかってうめいた。", "moans at {}."), false, false },
        { RaceBlowMethodType::SHOW, _("{}にむかって歌った。", "sings to {}."), false, false },
    };

    for (const auto &info : TABLE) {
        if (info.method == method) {
            return &info;
        }
    }

    return nullptr;
}

SnatcherBodyAttack::SnatcherBodyAttack(PlayerType *player_ptr, const Pos2D &target_pos)
    : player_ptr(player_ptr)
    , floor(*player_ptr->current_floor_ptr)
    , target_pos(target_pos)
    , m_idx(player_ptr->current_floor_ptr->get_grid(target_pos).m_idx)
    , target(player_ptr->current_floor_ptr->m_list[m_idx])
    , target_race(target.get_monrace())
    , body_race(Snatcher(player_ptr).get_body().get_monrace())
    , is_visible(is_seen(player_ptr, target))
    , m_name(monster_desc(player_ptr, target, 0))
    // 素手の攻撃 (自然攻撃) と同じ基礎補正を使う。to_h[0] / to_d[0] は to_h_m / to_d_m と同じ腕力・朦朧などを含むため、加えると二重になる
    , chance(player_ptr->skill_thn + (player_ptr->to_h_m * BTH_PLUS_ADJ))
{
}

/*!
 * @brief 憑依先モンスターの打撃で、対象を攻撃する
 * @return 攻撃の結果。攻撃しなかったときは、恐怖も死亡もしていない
 */
MeleeAttackResult SnatcherBodyAttack::execute()
{
    if (this->m_idx == 0) {
        return {};
    }

    if (this->body_race.behavior_flags.has(MonsterBehaviorType::NEVER_BLOW)) {
        msg_print(_("この身体では攻撃できない。", "This body cannot attack."));
        return {};
    }

    this->wake_target();
    for (auto i = 0; i < MAX_NUM_BLOWS; i++) {
        const auto &blow = this->body_race.blows[i];
        if (!this->can_continue() || (blow.method == RaceBlowMethodType::NONE)) {
            break;
        }

        if (!this->execute_blow(blow)) {
            break;
        }
    }

    this->teleport_if_thief();
    return { .fear = this->fear, .mdeath = this->mdeath };
}

/*!
 * @brief 打撃を始めたときの対象 (旧個体) が、いなくなったかを返す
 * @details 死亡のほか、CHAOS 打撃などの変身でも、旧個体は削除される (同じスロットが新個体に再利用される場合を含む)。
 * 地震などで別のマスへ動いただけなら、旧個体はいなくなっていない。
 */
bool SnatcherBodyAttack::is_original_target_gone() const
{
    return !this->target.is_valid() || (&this->target.get_monrace() != &this->target_race);
}

/*!
 * @brief 対象が死亡したかを返す
 * @details 旧個体がいなくても、同じ座標に生存した新個体がいれば、変身したのであり、死亡ではない。
 * 対象が別のマスへ動いただけ (地震など) の場合も死亡ではない。動いたかどうかは can_continue() で調べる
 */
bool SnatcherBodyAttack::is_target_dead() const
{
    return this->is_original_target_gone() && !this->floor.get_grid(this->target_pos).has_monster();
}

/*!
 * @brief 次の打撃を続けられるかを調べる
 * @details プレイヤーが死んだか、対象が死んだ・変身した・動いた・離れた (地震など) なら、残りの打撃は行わない。
 * 変身後の新個体は別の対象なので、旧個体への打撃を続けない
 */
bool SnatcherBodyAttack::can_continue() const
{
    if (this->player_ptr->is_dead || this->is_original_target_gone() || (this->floor.get_grid(this->target_pos).m_idx != this->m_idx)) {
        return false;
    }

    return Grid::calc_distance(this->player_ptr->get_position(), this->target_pos) <= 1;
}

/*!
 * @brief 攻撃を受けたモンスターを起こす
 */
void SnatcherBodyAttack::wake_target() const
{
    (void)this->floor.set_monster_timed_effect(this->m_idx, MonsterTimedEffect::SLEEP, 0);
    if (this->target_race.brightness_flags.has_any_of({ MonsterBrightnessType::HAS_LITE_1, MonsterBrightnessType::HAS_LITE_2 })) {
        DeferredUpdateRequests::get_instance().set_flag(StatusRecalculatingFlag::MONSTER_LITE);
    }
}

/*!
 * @brief 打撃が命中するかを判定する
 */
bool SnatcherBodyAttack::hits() const
{
    return test_hit_norm(this->player_ptr, this->chance, this->target_race.ac, this->is_visible);
}

/*!
 * @brief 打撃を外したときのメッセージを表示する
 * @details 近接の打撃の方法に限る
 */
void SnatcherBodyAttack::show_miss_message(const BlowMethodInfo *method_info) const
{
    if ((method_info == nullptr) || !method_info->is_melee) {
        return;
    }

    sound(SoundKind::MISS);
    msg_print(_("ミス！ {}にかわされた。", "You miss {}."), this->m_name);
}

/*!
 * @brief 打撃が当たったときのメッセージを表示する
 */
void SnatcherBodyAttack::show_blow_message(const BlowMethodInfo *method_info) const
{
    if (method_info == nullptr) {
        return;
    }

    const auto act = fmt::format(fmt::runtime(method_info->act), this->m_name);
    msg_print(str_upcase_first(act));
}

/*!
 * @brief 打撃のダメージを計算する
 * @details 補正が出目を下回っても、ダメージは負にならない (負にすると対象を回復させてしまう)
 */
int SnatcherBodyAttack::calc_damage(const MonsterBlow &blow, const SnatcherBlowEffect &effect) const
{
    auto damage = std::max(0, this->player_ptr->to_d_m + blow.damage_dice.roll());
    if (effect.reduced_by_ac) {
        damage -= (damage * std::min<int>(this->target_race.ac, 150) / 250);
    }

    return damage;
}

/*!
 * @brief 打撃を1回行う
 * @return 次の打撃に進めるなら true。対象を倒した、または対象が変身したら false
 */
bool SnatcherBodyAttack::execute_blow(const MonsterBlow &blow)
{
    const auto *method_info = BlowMethodInfo::find(blow.method);
    if (!this->hits()) {
        this->show_miss_message(method_info);
        return true;
    }

    this->show_blow_message(method_info);
    const auto effect = SnatcherBlowEffect::from(blow.effect);
    auto damage = this->calc_damage(blow, effect);
    if (effect.steal && one_in_(2)) {
        this->is_thief_blinking = true;
    }

    if (effect.no_damage || (blow.method == RaceBlowMethodType::EXPLODE)) {
        return true;
    }

    // ダメージの確定は、物理打撃と属性攻撃のそれぞれ1か所でのみ行う。
    // 無敵の貫通判定は1打につき1回だけ (物理打撃は mon_damage_mod、属性攻撃は project() の内部)。
    const auto quake_damage = damage;
    const auto hp_before = this->target.hp;
    const auto target_died = effect.is_physical() ? this->attack_physically(damage) : this->attack_with_attribute(effect, damage);
    // 旧個体は、死亡のほか変身でもいなくなる。いなくなった旧個体には、吸血や反応などの後続処理を行わない
    const auto original_target_gone = target_died || this->is_original_target_gone();
    this->drain_life(effect, original_target_gone, hp_before);
    if (!original_target_gone) {
        this->react_to_survivor((method_info != nullptr) && method_info->touched, effect.is_physical(), damage);
    }

    // 地震は、とどめを刺した場合も含めて、打撃の後に起こす。
    // 地震で対象が別のマスへ動いても死亡ではないので、確定した死亡を保持したまま、実際に死んだかを確認する。
    // 変身した場合は、生存した新個体を死亡として返さないが、旧個体への打撃は止める
    this->cause_earthquake(effect, quake_damage);
    if (target_died || this->is_target_dead()) {
        this->mdeath = true;
    }

    return !this->mdeath && !this->is_original_target_gone();
}

/*!
 * @brief 物理打撃で、通常の近接攻撃と同じ経路でダメージを与える
 * @param damage 与えるダメージ。無敵・全耐性による補正後の値で更新する
 * @return 対象を倒したら true
 * @details project() の MISSILE は、RESIST_ALL の対象に完全に無効にされ、軽減後のダメージも0になってしまうため、使わない。
 */
bool SnatcherBodyAttack::attack_physically(int &damage)
{
    damage = mon_damage_mod(this->player_ptr, this->target, damage, false);
    if (AngbandWorld::get_instance().wizard) {
        msg_print(_("{}/{} のダメージを与えた。", "You do {} (out of {}) damage."), damage, this->target.hp);
    }

    MonsterDamageProcessor mdp(this->player_ptr, this->m_idx, damage, &this->fear, AttributeType::ATTACK);
    return mdp.mon_take_hit("");
}

/*!
 * @brief 属性攻撃を、project() で与える (耐性・無敵の判定は project() の内部で行われる)
 * @return 対象を倒したら true
 */
bool SnatcherBodyAttack::attack_with_attribute(const SnatcherBlowEffect &effect, int damage) const
{
    const auto project_dam = (effect.attribute == AttributeType::OLD_SLEEP) ? this->player_ptr->lev * 2 : damage;
    (void)project(this->player_ptr, 0, 0, this->target_pos.y, this->target_pos.x, project_dam, effect.attribute, PROJECT_KILL | PROJECT_STOP);
    return this->is_target_dead();
}

/*!
 * @brief 実際に与えたダメージ (対象のHPの減少量) で吸血回復する
 */
void SnatcherBodyAttack::drain_life(const SnatcherBlowEffect &effect, bool target_died, int hp_before) const
{
    if (!effect.drain_life || !this->target_race.has_living_flag()) {
        return;
    }

    const auto dealt = std::max(0, target_died ? hp_before : (hp_before - this->target.hp));
    if (dealt <= 2) {
        return;
    }

    const auto did_heal = this->player_ptr->chp < this->player_ptr->mhp;
    const auto heal = (dealt >= 6) ? Dice::roll(4, dealt / 6) : 0;
    (void)hp_player(this->player_ptr, heal);
    if (did_heal) {
        msg_print(_("{}から生命力を吸い取った！", "Drains life from {}!"), this->m_name);
    }
}

/*!
 * @brief 対象が生きていれば、怒らせ、混乱の接触攻撃とオーラによる反撃を処理する
 * @param touched 相手に直接触れる攻撃か
 * @param is_physical 物理打撃か (属性攻撃は、project() を通る効果処理の側で怒らせる)
 * @param damage 与えたダメージ
 */
void SnatcherBodyAttack::react_to_survivor(bool touched, bool is_physical, int damage) const
{
    if (is_physical && (damage > 0)) {
        // 非敵対の対象も敵対化させる
        anger_monster(this->player_ptr, this->target);
    }

    if (touched && any_bits(this->player_ptr->special_attack, ATTACK_CONFUSE)) {
        this->confuse_target();
    }

    if (touched) {
        touch_zap_player(this->target, this->player_ptr);
    }
}

/*!
 * @brief 手の輝き (混乱の接触攻撃) で、対象を混乱させる
 */
void SnatcherBodyAttack::confuse_target() const
{
    auto &monrace = this->target.get_monrace();
    this->player_ptr->special_attack &= ~(ATTACK_CONFUSE);
    msg_print(_("手の輝きがなくなった。", "Your hands stop glowing."));
    DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::TIMED_EFFECT);
    const auto name = str_upcase_first(this->m_name);
    if (monrace.resistance_flags.has(MonsterResistanceType::NO_CONF)) {
        if (is_original_ap_and_seen(this->player_ptr, this->target)) {
            this->target.get_record().learn_resistance(MonsterResistanceType::NO_CONF);
        }

        msg_print(_("{}には効果がなかった。", "{} is unaffected."), name);
        return;
    }

    if (evaluate_percent(monrace.level)) {
        msg_print(_("{}には効果がなかった。", "{} is unaffected."), name);
        return;
    }

    msg_print(_("{}は混乱したようだ。", "{} appears confused."), name);
    (void)this->floor.set_monster_timed_effect(this->m_idx, MonsterTimedEffect::CONFUSION, this->target.get_timed_effect(MonsterTimedEffect::CONFUSION) + 10 + randint0(this->player_ptr->lev) / 5);
}

/*!
 * @brief 地震を起こす (ダメージが23を超える場合)
 * @details 対象やプレイヤーが動く・死ぬ可能性があるため、次の打撃の前に、can_continue() で再確認する
 */
void SnatcherBodyAttack::cause_earthquake(const SnatcherBlowEffect &effect, int damage) const
{
    if (effect.shatter && (damage > 23) && !this->player_ptr->is_dead) {
        (void)earthquake(this->player_ptr, this->player_ptr->get_position(), 8);
    }
}

/*!
 * @brief 盗む打撃をした場合、笑って逃げる (ランダムにテレポートする)
 */
void SnatcherBodyAttack::teleport_if_thief() const
{
    if (!this->is_thief_blinking || this->player_ptr->is_dead) {
        return;
    }

    msg_print(_("笑って逃げた！", "Flees laughing!"));
    teleport_player(this->player_ptr, MAX_PLAYER_SIGHT * 2 + 5, TELEPORT_SPONTANEOUS);
}
