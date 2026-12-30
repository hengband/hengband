#include "spell-realm/spells-hex.h"
#include "core/asking-player.h"
#include "core/window-redrawer.h"
#include "effect/effect-characteristics.h"
#include "effect/effect-processor.h"
#include "monster/monster-describer.h"
#include "monster/monster-description-types.h"
#include "player-base/player-class.h"
#include "player-info/spell-hex-data-type.h"
#include "player/attack-defense-types.h"
#include "player/player-realm.h"
#include "player/player-skill.h"
#include "realm/realm-hex-numbers.h"
#include "spell-realm/spells-crusade.h"
#include "spell-realm/spells-song.h"
#include "spell/magic-type.h"
#include "spell/spell-info.h"
#include "spell/spells-execution.h"
#include "status/action-setter.h"
#include "system/angband-exceptions.h"
#include "system/deferred-update-requests.h"
#include "system/floor/floor-info.h"
#include "system/monrace/monrace-definition.h"
#include "system/monster-entity.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "util/bit-flags-calculator.h"
#include "util/int-char-converter.h"
#include "view/display-messages.h"
#include <fmt/format.h>

/*!< 呪術の最大詠唱数 */
constexpr int MAX_KEEP = 4;

SpellHex::SpellHex(PlayerType *player_ptr)
    : player_ptr(player_ptr)
    , spell_hex_data(PlayerClass(player_ptr).get_specific_data<spell_hex_data_type>())
{
}

/*!
 * @brief 維持している呪術が変わったときの更新を予約する
 * @details 呪術の効果で変わる能力 (最大 HP・最大 MP・覚えられる呪文の数を含む) を計算し直し、
 * 拡張ステータスと HP・MP の表示を描き直す。呪術を唱えたとき (途中で取りやめたときを除く)・止めたとき・中断していた呪術を再開したときに呼ばれる。
 * 維持している間の毎ターンの処理 (CONTNUATION) では、維持している呪術の組は変わらないので呼ばない。
 */
void SpellHex::request_casting_change_updates()
{
    auto &dur = DeferredUpdateRequests::get_instance();
    dur.request_player_status_recalculation();
    dur.set_flag(MainWindowRedrawingFlag::EXTRA);
    dur.request_hp_mp_redrawing();
}

/*!
 * @brief プレイヤーが詠唱中の全呪術を停止する
 */
void SpellHex::stop_all_spells()
{
    if (!this->spell_hex_data) {
        return;
    }

    for (auto spell : this->get_casting_spells()) {
        exe_spell(this->player_ptr, RealmType::HEX, spell, SpellProcessType::STOP);
    }

    this->spell_hex_data->casting_spells.clear();
    if (this->player_ptr->action == ACTION_SPELL) {
        set_action(this->player_ptr, ACTION_NONE);
    }

    request_casting_change_updates();
}

/*!
 * @brief 中断後に再開待ちとなっている呪術を破棄する
 */
void SpellHex::discard_interrupted_spells()
{
    if (this->spell_hex_data) {
        this->spell_hex_data->interrupting_spells.clear();
    }
}

/*!
 * @brief 詠唱フラグとは別に継続する我慢・復讐を解除する
 * @details 状態の表示は、我慢・復讐を表示していたときだけ描き直しを要求する。
 */
void SpellHex::clear_revenge()
{
    if (!this->spell_hex_data) {
        return;
    }

    this->set_revenge_type(SpellHexRevengeType::NONE);
    this->set_revenge_power(0, true);
    this->set_revenge_turn(0, true);
}

/*!
 * @brief プレイヤーが詠唱中の呪術から選択式で一つまたは全てを停止する
 * @return 停止したらtrue、停止をキャンセルしたらfalse
 */
bool SpellHex::stop_spells_with_selection()
{
    if (!this->is_spelling_any()) {
        msg_print(_("呪文を詠唱していません。", "You are not casting a spell."));
        return false;
    }

    auto casting_num = this->get_casting_num();
    if ((casting_num == 1) || (PlayerLevel::get_instance().current() < 35)) {
        this->stop_all_spells();
        return true;
    }

    constexpr auto fmt = _("どの呪文の詠唱を中断しますか？(呪文 {:c}-{:c}, 'l'全て, ESC)", "Which spell do you stop casting? (Spell {:c}-{:c}, 'l' to all, ESC)");
    const auto prompt = fmt::format(fmt, I2A(0), I2A(casting_num - 1));
    screen_save();
    const auto &[is_all, choice] = select_spell_stopping(prompt);
    if (is_all) {
        return true;
    }

    screen_load();
    if (choice) {
        auto n = this->get_casting_spells()[A2I(*choice)];
        exe_spell(this->player_ptr, RealmType::HEX, n, SpellProcessType::STOP);
        this->reset_casting_flag(i2enum<spell_hex_type>(n));
    }

    request_casting_change_updates();
    return choice.has_value();
}

/*!
 * @brief 中断する呪術を選択する
 * @param out_val 呪文名
 * @return
 * Item1: 全ての呪文を中断するならばtrue、1つの呪文を中断するならばfalse
 * Item2: 選択が完了したらtrue、キャンセルならばfalse
 * Item3: 選択した呪文番号 (a～d、lの5択)
 */
std::pair<bool, tl::optional<char>> SpellHex::select_spell_stopping(std::string_view prompt)
{
    while (true) {
        this->display_casting_spells_list();
        const auto choice_opt = input_command(prompt);
        if (!choice_opt) {
            return { false, tl::nullopt };
        }

        auto choice = *choice_opt;
        if (isupper(choice)) {
            choice = static_cast<char>(tolower(choice));
        }

        if (choice == 'l') {
            screen_load();
            this->stop_all_spells();
            return { true, choice };
        }

        if ((choice < I2A(0)) || (choice > I2A(this->get_casting_num() - 1))) {
            continue;
        }

        return { false, choice };
    }
}

void SpellHex::display_casting_spells_list()
{
    constexpr auto y = 1;
    constexpr auto x = 20;
    auto n = 0;
    term_erase(x, y);
    prt(_("     名前", "     Name"), y, x + 5);
    for (auto spell : this->get_casting_spells()) {
        term_erase(x, y + n + 1);
        const auto &spell_name = PlayerRealm::get_spell_name(RealmType::HEX, spell);
        put_str(fmt::format("{:c})  {}", I2A(n), spell_name), y + n + 1, x + 2);
        n++;
    }
}

/*!
 * @brief 一定時間毎に呪術で消費するMPを処理する
 */
void SpellHex::decrease_mana()
{
    if (!this->spell_hex_data) {
        return;
    }

    if (this->spell_hex_data->casting_spells.none() && this->spell_hex_data->interrupting_spells.none()) {
        return;
    }

    auto need_restart = this->check_restart();
    if (this->player_ptr->anti_magic) {
        this->stop_all_spells();
        return;
    }

    if (!this->process_mana_cost(need_restart)) {
        return;
    }

    this->gain_exp();
    for (auto spell : this->get_casting_spells()) {
        exe_spell(this->player_ptr, RealmType::HEX, spell, SpellProcessType::CONTNUATION);
    }
}

/*!
 * @brief 継続的な呪文の詠唱が可能な程度にMPが残っているか確認し、残量に応じて継続・中断を行う
 * @param need_restart 詠唱を再開するか否か
 * @return MPが足りているか否か
 * @todo 64ビットの割り算をしなければいけない箇所には見えない. 調査の後不要ならば消すこと.
 */
bool SpellHex::process_mana_cost(const bool need_restart)
{
    auto need_mana = this->calc_need_mana();
    uint need_mana_frac = 0;
    s64b_div(&need_mana, &need_mana_frac, 0, 3); /* Divide by 3 */
    need_mana += this->get_casting_num() - 1;

    auto enough_mana = s64b_cmp(this->player_ptr->csp, this->player_ptr->csp_frac, need_mana, need_mana_frac) >= 0;
    if (!enough_mana) {
        this->stop_all_spells();
        return false;
    }

    s64b_sub(&(this->player_ptr->csp), &(this->player_ptr->csp_frac), need_mana, need_mana_frac);
    auto &dur = DeferredUpdateRequests::get_instance();
    dur.set_flag(MainWindowRedrawingFlag::MP);
    if (!need_restart) {
        return true;
    }

    msg_print(_("詠唱を再開した。", "You restart casting."));
    this->player_ptr->action = ACTION_SPELL;
    dur.request_monster_update_and_map_redrawing();
    // 中断していた呪術が戻り、維持している呪術の組が変わる (状態の表示と行動の表示は拡張ステータスに含まれる)
    request_casting_change_updates();
    return true;
}

bool SpellHex::check_restart()
{
    if (this->spell_hex_data->interrupting_spells.none()) {
        return false;
    }

    this->spell_hex_data->casting_spells = this->spell_hex_data->interrupting_spells;
    this->spell_hex_data->interrupting_spells.clear();
    return true;
}

int SpellHex::calc_need_mana()
{
    auto need_mana = 0;
    for (auto spell_id : this->get_casting_spells()) {
        const auto &spell = PlayerRealm::get_spell_info(RealmType::HEX, spell_id);
        need_mana += mod_need_mana(this->player_ptr, spell.smana, spell_id, RealmType::HEX);
    }

    return need_mana;
}

void SpellHex::gain_exp()
{
    PlayerSkill ps(player_ptr);
    for (auto spell : this->get_casting_spells()) {
        ps.gain_continuous_spell_skill_exp(RealmType::HEX, spell);
    }
}

/*!
 * @brief 詠唱中の呪術の一覧を返す
 * @details 再開や停止で詠唱フラグが変わっても古い一覧を使わないよう、呼ぶたびに詠唱フラグから作る。
 * @return 詠唱中の呪術の番号 (昇順)
 */
std::vector<int> SpellHex::get_casting_spells() const
{
    std::vector<int> spells;
    if (!this->spell_hex_data) {
        return spells;
    }

    HexSpellFlagGroup::get_flags(this->spell_hex_data->casting_spells, std::back_inserter(spells));
    if (spells.size() > MAX_KEEP) {
        THROW_EXCEPTION(std::logic_error, "Invalid numbers of hex magics keep!");
    }

    return spells;
}

/*!
 * @brief プレイヤーの呪術詠唱枠がすでに最大かどうかを返す
 * @return すでに全枠を利用しているならTRUEを返す
 */
bool SpellHex::is_casting_full_capacity() const
{
    auto k_max = (PlayerLevel::get_instance().current() / 15) + 1;
    k_max = std::min(k_max, MAX_KEEP);
    return this->get_casting_num() >= k_max;
}

/*!
 * @brief 一定ゲームターン毎に復讐処理の残り期間の判定を行う
 */
void SpellHex::continue_revenge()
{
    if (!this->spell_hex_data || (this->get_revenge_turn() == 0)) {
        return;
    }

    switch (this->get_revenge_type()) {
    case SpellHexRevengeType::PATIENCE:
        exe_spell(this->player_ptr, RealmType::HEX, HEX_PATIENCE, SpellProcessType::CONTNUATION);
        return;
    case SpellHexRevengeType::REVENGE:
        exe_spell(this->player_ptr, RealmType::HEX, HEX_REVENGE, SpellProcessType::CONTNUATION);
        return;
    default:
        return;
    }
}

/*!
 * @brief 復讐ダメージの追加を行う
 * @param dam 蓄積されるダメージ量
 */
void SpellHex::store_vengeful_damage(int dam)
{
    if (!this->spell_hex_data || (this->get_revenge_turn() == 0)) {
        return;
    }

    this->set_revenge_power(dam, false);
}

/*!
 * @brief 呪術結界の判定
 * @param m_idx 判定の対象となるモンスターID
 * @return 呪術の効果が適用されるならTRUEを返す
 * @details v3.0.0現在は反テレポート・反魔法・反増殖の3種類
 */
bool SpellHex::check_hex_barrier(MONSTER_IDX m_idx, spell_hex_type type) const
{
    const auto &monster = this->player_ptr->current_floor_ptr->m_list[m_idx];
    const auto &monrace = monster.get_monrace();
    return this->is_spelling_specific(type) && ((PlayerLevel::get_instance().current() * 3 / 2) >= randint1(monrace.level));
}

bool SpellHex::is_spelling_specific(int hex) const
{
    return this->spell_hex_data && this->spell_hex_data->casting_spells.has(i2enum<spell_hex_type>(hex));
}

bool SpellHex::is_spelling_any() const
{
    return this->spell_hex_data && (this->get_casting_num() > 0);
}

void SpellHex::interrupt_spelling()
{
    this->spell_hex_data->interrupting_spells = this->spell_hex_data->casting_spells;
    this->spell_hex_data->casting_spells.clear();
}

/*!
 * @brief 呪術「目には目を」の効果処理
 * @param m_idx モンスターのインデックス
 * @param dam プレイヤーが受けたダメージ
 */
void SpellHex::eyes_on_eyes(MONSTER_IDX m_idx, int dam)
{
    const auto is_eyeeye_finished = (this->player_ptr->tim_eyeeye == 0) && !this->is_spelling_specific(HEX_EYE_FOR_EYE);
    if (is_eyeeye_finished || (dam == 0) || this->player_ptr->is_dead) {
        return;
    }

    const auto &monster = this->player_ptr->current_floor_ptr->m_list[m_idx];
    const auto m_name = monster_desc(this->player_ptr, monster, 0);
#ifdef JP
    msg_print("攻撃が{}自身を傷つけた！", m_name);
#else
    const auto m_name_self = monster_desc(this->player_ptr, monster, MD_PRON_VISIBLE | MD_POSSESSIVE | MD_OBJECTIVE);
    msg_print("The attack of {} has wounded {}!", m_name, m_name_self);
#endif
    const auto y = monster.fy;
    const auto x = monster.fx;
    project(this->player_ptr, 0, 0, y, x, dam, AttributeType::MISSILE, PROJECT_KILL);
    if (this->player_ptr->tim_eyeeye) {
        set_tim_eyeeye(this->player_ptr, this->player_ptr->tim_eyeeye - 5, true);
    }
}

void SpellHex::set_casting_flag(spell_hex_type type)
{
    this->spell_hex_data->casting_spells.set(type);
}

void SpellHex::reset_casting_flag(spell_hex_type type)
{
    this->spell_hex_data->casting_spells.reset(type);
}

int32_t SpellHex::get_casting_num() const
{
    return this->spell_hex_data->casting_spells.count();
}

int32_t SpellHex::get_revenge_power() const
{
    return this->spell_hex_data->revenge_power;
}

void SpellHex::set_revenge_power(int32_t power, bool substitution)
{
    if (substitution) {
        this->spell_hex_data->revenge_power = power;
    } else {
        this->spell_hex_data->revenge_power += power;
    }
}

byte SpellHex::get_revenge_turn() const
{
    return this->spell_hex_data->revenge_turn;
}

/*!
 * @brief 復讐の残りターンをセットするか、残りターン数を減らす
 * @param turn 残りターン (非負整数であること)
 * @param substitution セットならtrue、ターン減少ならfalse
 */
void SpellHex::set_revenge_turn(byte turn, bool substitution)
{
    const auto shown_type = this->get_shown_revenge_type();
    if (substitution) {
        this->spell_hex_data->revenge_turn = turn;
    } else {
        this->spell_hex_data->revenge_turn -= turn;
    }

    if (shown_type != this->get_shown_revenge_type()) {
        DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::TIMED_EFFECT);
    }
}

SpellHexRevengeType SpellHex::get_revenge_type() const
{
    return this->spell_hex_data->revenge_type;
}

void SpellHex::set_revenge_type(SpellHexRevengeType type)
{
    const auto shown_type = this->get_shown_revenge_type();
    this->spell_hex_data->revenge_type = type;
    if (shown_type != this->get_shown_revenge_type()) {
        DeferredUpdateRequests::get_instance().set_flag(MainWindowRedrawingFlag::TIMED_EFFECT);
    }
}

/*!
 * @brief 状態の表示に出している我慢・復讐の種類を返す
 * @return 残りターンがあれば我慢・復讐の種類、無ければ NONE
 * @details 状態の表示 (main-window-stat-poster.cpp) はこの値で我慢・復讐を出すので、変わったら状態の表示を描き直す。
 */
SpellHexRevengeType SpellHex::get_shown_revenge_type() const
{
    return this->spell_hex_data->revenge_turn > 0 ? this->spell_hex_data->revenge_type : SpellHexRevengeType::NONE;
}
