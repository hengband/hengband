/*!
 * @file snatcher-spell-caster.cpp
 * @date 2026/12/20
 * @brief 憑依術師が、憑依先の身体の魔法・ブレスを唱える処理の実装
 */

#include "mind/snatcher-spell-caster.h"
#include "action/action-limited.h"
#include "blue-magic/blue-magic-caster.h"
#include "core/asking-player.h"
#include "game-option/disturbance-options.h"
#include "game-option/input-options.h"
#include "game-option/text-display-options.h"
#include "io/input-context.h"
#include "io/input-key-requester.h"
#include "main/sound-definitions-table.h"
#include "main/sound-of-music.h"
#include "mind/snatcher.h"
#include "monster-race/race-ability-mask.h"
#include "mspell/monster-power-table.h"
#include "player-status/player-energy.h"
#include "player/player-status-table.h"
#include "realm/realm-types.h"
#include "spell/spell-info.h"
#include "status/bad-status-setter.h"
#include "status/base-status.h"
#include "system/deferred-update-requests.h"
#include "system/monrace/monrace-definition.h"
#include "system/player-type-definition.h"
#include "term/screen-processor.h"
#include "timed-effect/timed-effects.h"
#include "util/int-char-converter.h"
#include "view/display-messages.h"
#include <algorithm>
#include <fmt/format.h>
#include <tl/optional.hpp>

namespace {
/*!
 * @brief 委譲先の cast_learned_spell() が何もせず成功扱いにする、効果が実装されていない能力かを返す
 */
constexpr bool is_unsupported_spell(MonsterAbilityType spell)
{
    return (spell == MonsterAbilityType::SPECIAL) || (spell == MonsterAbilityType::FORGET);
}

/*!
 * @brief 魔法を一覧から記号で選ぶ画面
 */
class SnatcherSpellMenu {
public:
    SnatcherSpellMenu(PlayerType *player_ptr, const std::vector<MonsterAbilityType> &spells);
    SnatcherSpellMenu(const SnatcherSpellMenu &) = delete;
    SnatcherSpellMenu(SnatcherSpellMenu &&) = delete;
    SnatcherSpellMenu &operator=(const SnatcherSpellMenu &) = delete;
    SnatcherSpellMenu &operator=(SnatcherSpellMenu &&) = delete;

    tl::optional<MonsterAbilityType> select();

private:
    static constexpr auto PAGE_SIZE = 20;
    static constexpr TERM_LEN Y_BASE = 1;
    static constexpr TERM_LEN X_BASE = 14;

    PlayerType *player_ptr;
    const std::vector<MonsterAbilityType> &spells;
    int page = 0;
    bool is_list_shown = false;

    int get_max_page() const;
    int get_page_count() const;
    void show_list() const;
    void open_list();
    void close_list();
    void turn_page();
    tl::optional<char> read_choice() const;
    bool handle_list_key(char choice);
    tl::optional<MonsterAbilityType> choose(char choice) const;
};

SnatcherSpellMenu::SnatcherSpellMenu(PlayerType *player_ptr, const std::vector<MonsterAbilityType> &spells)
    : player_ptr(player_ptr)
    , spells(spells)
{
}

/*!
 * @brief 魔法の一覧の、頁の数を返す
 */
int SnatcherSpellMenu::get_max_page() const
{
    return (static_cast<int>(this->spells.size()) + PAGE_SIZE - 1) / PAGE_SIZE;
}

/*!
 * @brief 現在のページに表示する魔法の数を返す
 */
int SnatcherSpellMenu::get_page_count() const
{
    return std::min(PAGE_SIZE, static_cast<int>(this->spells.size()) - this->page * PAGE_SIZE);
}

/*!
 * @brief 現在のページの魔法一覧 (名前・レベル・消費MP・失敗率) を表示する
 */
void SnatcherSpellMenu::show_list() const
{
    for (TERM_LEN y = Y_BASE; y < Y_BASE + PAGE_SIZE + 2; ++y) {
        prt("", y, X_BASE);
    }

    put_str(_("名前", "Name"), Y_BASE, X_BASE + 5);
    put_str(_("Lv  MP 失率", "Lv  SP Fail"), Y_BASE, X_BASE + 32);
    const auto max_page = this->get_max_page();
    if (max_page > 1) {
        constexpr auto page_fmt = _("頁 {}/{}", "Page {}/{}");
        put_str(fmt::format(page_fmt, this->page + 1, max_page), Y_BASE, X_BASE + 50);
    }

    const auto begin = this->page * PAGE_SIZE;
    const auto end = begin + this->get_page_count();
    auto row = Y_BASE + 1;
    for (auto i = begin; i < end; ++i, ++row) {
        const auto &mp = monster_powers.at(this->spells[i]);
        const auto need_mana = SnatcherSpellCaster::calc_cost(this->player_ptr, this->spells[i], mp);
        const auto chance = SnatcherSpellCaster::calc_fail(this->player_ptr, mp, need_mana);
        prt(fmt::format("  {}) {:<26} {:2} {:3} {:3}%", I2A(i - begin), mp.name, mp.level, need_mana, chance), row, X_BASE);
    }
}

/*!
 * @brief 魔法の一覧を、先頭の頁から開く
 */
void SnatcherSpellMenu::open_list()
{
    this->is_list_shown = true;
    this->page = 0;
    screen_save();
    this->show_list();
}

/*!
 * @brief 魔法の一覧を閉じる
 */
void SnatcherSpellMenu::close_list()
{
    this->is_list_shown = false;
    screen_load();
}

/*!
 * @brief 魔法の一覧の頁を送る。最後の頁の次は、先頭の頁に戻る
 */
void SnatcherSpellMenu::turn_page()
{
    this->page = (this->page + 1 >= this->get_max_page()) ? 0 : this->page + 1;
    screen_load();
    screen_save();
    this->show_list();
}

/*!
 * @brief 入力された記号に対応する魔法を返す (大文字なら実行の確認をする)
 * @return 選んだ魔法。範囲外や確認でキャンセルされた場合は tl::nullopt
 */
tl::optional<MonsterAbilityType> SnatcherSpellMenu::choose(char choice) const
{
    const auto confirm = isupper(choice) != 0;
    const uint index = A2I(static_cast<char>(tolower(choice)));
    if (index >= static_cast<uint>(this->get_page_count())) {
        bell();
        return tl::nullopt;
    }

    const auto spell = this->spells[this->page * PAGE_SIZE + index];
    constexpr auto confirm_fmt = _("{}の呪文を唱えますか？", "Use {}? ");
    if (confirm && !input_check(fmt::format(confirm_fmt, monster_powers.at(spell).name))) {
        return tl::nullopt;
    }

    return spell;
}

/*!
 * @brief 呪文を選ぶ記号を、プロンプトを表示して入力する
 * @return 入力した記号。ESCで取りやめたときは tl::nullopt
 */
tl::optional<char> SnatcherSpellMenu::read_choice() const
{
    const auto first_label = I2A(0);
    const auto last_label = I2A(this->get_page_count() - 1);
    constexpr auto prompt_fmt = _("({}-{}, '*'で頁送り, ESC) どの呪文を唱えますか？", "({}-{}, *=Next page, ESC=exit) Use which spell? ");
    return input_spell_choice(fmt::format(prompt_fmt, first_label, last_label), { .first_label = first_label, .last_label = last_label, .list = this->is_list_shown });
}

/*!
 * @brief 一覧の開閉と頁送りのキーを処理する
 * @param choice 入力した記号
 * @return 一覧の開閉か頁送りのキーで、処理したら true
 */
bool SnatcherSpellMenu::handle_list_key(char choice)
{
    if (choice == '?') {
        this->is_list_shown ? this->close_list() : this->open_list();
        return true;
    }

    if ((choice == ' ') || (choice == '*')) {
        this->is_list_shown ? this->turn_page() : this->open_list();
        return true;
    }

    return false;
}

/*!
 * @brief 魔法を選ぶ
 * @return 選んだ魔法。ESCで取りやめたときは tl::nullopt
 * @details 一覧を常に表示する設定のときは、最初から一覧を開いておく
 */
tl::optional<MonsterAbilityType> SnatcherSpellMenu::select()
{
    if (always_show_list) {
        this->open_list();
    }

    tl::optional<MonsterAbilityType> selected_spell;
    while (!selected_spell) {
        const auto choice = this->read_choice();
        if (!choice) {
            break;
        }

        if (this->handle_list_key(*choice)) {
            continue;
        }

        selected_spell = this->choose(*choice);
    }

    if (this->is_list_shown) {
        screen_load();
    }

    return selected_spell;
}
}

SnatcherSpellCaster::SnatcherSpellCaster(PlayerType *player_ptr)
    : player_ptr(player_ptr)
{
}

/*!
 * @brief 魔法の失敗率を計算する
 * @details 青魔法の失敗率計算 (calculate_blue_magic_failure_probability) と同じ式だが、
 * XAngband に倣い、魔法ごとに定められた能力値 (use_stat) を使う。
 */
int SnatcherSpellCaster::calc_fail(PlayerType *player_ptr, const monster_power &mp, int need_mana)
{
    auto chance = mp.fail;
    if (player_ptr->lev > mp.level) {
        chance -= 3 * (player_ptr->lev - mp.level);
    } else {
        chance += (mp.level - player_ptr->lev);
    }

    const auto stat_index = player_ptr->stat_index[mp.use_stat];
    chance -= 3 * (adj_mag_stat[stat_index] - 1);
    chance = mod_spell_chance_1(player_ptr, chance);
    if (need_mana > player_ptr->csp) {
        chance += 5 * (need_mana - player_ptr->csp);
    }

    const PERCENTAGE minfail = adj_mag_fail[stat_index];
    if (chance < minfail) {
        chance = minfail;
    }

    chance += player_ptr->effects()->stun().get_magic_chance_penalty();
    if (chance > 95) {
        chance = 95;
    }

    return mod_spell_chance_2(player_ptr, chance);
}

/*!
 * @brief 魔法の消費MPを計算する
 * @details ブレス系は現在HPに応じて消費MPが変化する (XAngband の monster_cost の linear)。
 */
int SnatcherSpellCaster::calc_cost(PlayerType *player_ptr, MonsterAbilityType spell, const monster_power &mp)
{
    auto need_mana = mod_need_mana(player_ptr, mp.smana, 0, RealmType::NONE);
    if (RF_ABILITY_BREATH_MASK.has(spell)) {
        const auto frac = (player_ptr->chp < 500) ? (300 + player_ptr->chp) : 800;
        need_mana = need_mana * frac / 800;
    }

    return std::max(need_mana, 1);
}

/*!
 * @brief 魔法コマンド。憑依先の身体が持つモンスター魔法・ブレスを唱える
 * @return 行動を消費したら true、キャンセルした場合は false
 */
bool SnatcherSpellCaster::cast()
{
    if (!this->can_start()) {
        return false;
    }

    const auto spells = this->list_spells();
    if (spells.empty()) {
        msg_print(_("この身体では呪文が使えない！", "Can not cast any spell now!"));
        return false;
    }

    const auto selected_spell = SnatcherSpellMenu(this->player_ptr, spells).select();
    if (!selected_spell) {
        return false;
    }

    const auto &mp = monster_powers.at(*selected_spell);
    const auto need_mana = calc_cost(this->player_ptr, *selected_spell, mp);
    if (!this->confirms_lack_of_mana(need_mana) || !this->try_cast(*selected_spell, mp, need_mana)) {
        return false;
    }

    PlayerEnergy(this->player_ptr).set_player_turn_energy(100);
    this->consume_mana(need_mana);
    auto &dur = DeferredUpdateRequests::get_instance();
    dur.set_flag(MainWindowRedrawingFlag::MP);
    dur.set_flag(SubWindowRedrawingFlag::PLAYER);
    return true;
}

/*!
 * @brief 魔法を唱えられる状態かを調べ、できなければメッセージを表示する
 */
bool SnatcherSpellCaster::can_start() const
{
    const Snatcher snatcher(this->player_ptr);
    if (!snatcher.is_snatcher()) {
        return false;
    }

    if (!snatcher.get_body().has_spells()) {
        msg_print(_("この身体では呪文が使えない！", "Can not cast any spell now!"));
        return false;
    }

    return !cmd_limit_confused(this->player_ptr);
}

/*!
 * @brief 現在の身体で使える魔法の一覧を作る
 * @details 効果が実装されていない能力 (SPECIAL, FORGET) は、唱えてもターンとMPを消費するだけなので含めない
 */
std::vector<MonsterAbilityType> SnatcherSpellCaster::list_spells() const
{
    const auto body = Snatcher(this->player_ptr).get_body();
    const auto &monrace = body.get_monrace();
    std::vector<MonsterAbilityType> spells;
    for (const auto &[spell, power] : monster_powers) {
        if (is_unsupported_spell(spell)) {
            continue;
        }

        if (monrace.ability_flags.has(spell)) {
            spells.push_back(spell);
        }
    }

    return spells;
}

/*!
 * @brief MPが足りないとき、無理に唱えるかを確認する
 * @return 唱えてよいなら true (MPが足りていれば確認せずに true)
 */
bool SnatcherSpellCaster::confirms_lack_of_mana(int need_mana) const
{
    if (need_mana <= this->player_ptr->csp) {
        return true;
    }

    msg_print(_("ＭＰが足りません。", "You do not have enough mana to use this power."));
    return over_exert && input_check(_("それでも挑戦しますか? ", "Attempt it anyway? "));
}

/*!
 * @brief 失敗率を判定して、魔法を唱える
 * @return 行動を消費するなら true。魔法の実行がキャンセルされたら false
 */
bool SnatcherSpellCaster::try_cast(MonsterAbilityType spell, const monster_power &mp, int need_mana) const
{
    if (!evaluate_percent(calc_fail(this->player_ptr, mp, need_mana))) {
        sound(SoundKind::ZAP);
        return cast_learned_spell(this->player_ptr, spell, true);
    }

    if (flush_failure) {
        flush();
    }

    msg_print(_("精神の集中に失敗した！", "You failed to concentrate hard enough!"));
    sound(SoundKind::FAIL);
    if (RF_ABILITY_SUMMON_MASK.has(spell)) {
        cast_learned_spell(this->player_ptr, spell, false);
    }

    return true;
}

/*!
 * @brief 魔法の消費MPを精算する。足りない分は気絶と、体の損傷で支払う
 */
void SnatcherSpellCaster::consume_mana(int need_mana) const
{
    if (need_mana <= this->player_ptr->csp) {
        this->player_ptr->csp -= need_mana;
        return;
    }

    const auto oops = need_mana - this->player_ptr->csp;
    this->player_ptr->csp = 0;
    this->player_ptr->csp_frac = 0;
    msg_print(_("精神を集中しすぎて気を失ってしまった！", "You faint from the effort!"));
    (void)BadStatusSetter(this->player_ptr).mod_paralysis(static_cast<TIME_EFFECT>(randint1(5 * oops + 1)));
    if (!one_in_(2)) {
        return;
    }

    const auto perm = one_in_(4);
    msg_print(_("体を悪くしてしまった！", "You have damaged your health!"));
    (void)dec_stat(this->player_ptr, A_CON, 15 + randint1(10), perm);
}
