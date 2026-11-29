#include "status/element-resistance.h"
#include "player-base/player-class.h"
#include "player-base/player-race.h"
#include "player-info/race-info.h"
#include "player-info/samurai-data-type.h"
#include "player/special-defense-types.h"
#include "realm/realm-song-numbers.h"
#include "spell-realm/spells-song.h"
#include "status/timed-effect-setter.h"
#include "system/player-type-definition.h"

namespace {
/*!
 * @brief 元素の一時耐性が切れたことを伝えるか
 * @param player_ptr プレイヤーへの参照ポインタ
 * @return 歌や無想の型で耐性が残らないなら true
 */
bool can_notice_oppose_end(PlayerType *player_ptr)
{
    return !music_singing(player_ptr, MUSIC_RESIST) && !PlayerClass(player_ptr).samurai_stance_is(SamuraiStanceType::MUSOU);
}

/*!
 * @brief 元素の一時耐性の性質を作る
 * @param start_message 耐性がついたときのメッセージ
 * @param end_message 耐性が切れたときのメッセージ
 * @param can_notice_start 耐性がついたことを伝えるか
 * @return 効果の性質
 * @details 一時耐性の描き直しは始まり・終わりを伝えたときだけ求め、再計算は求めない。
 */
constexpr TimedEffectSetting make_oppose_setting(std::string_view start_message, std::string_view end_message, bool (*can_notice_start)(PlayerType *))
{
    return {
        .start_message = start_message,
        .end_message = end_message,
        .can_notice_start = can_notice_start,
        .can_notice_end = can_notice_oppose_end,
        .redraw = TimedEffectRedraw::ON_NOTICE,
        .recalculation = {},
    };
}
}

/*!
 * @brief 一時的酸耐性の継続時間をセットする / Set "oppose_acid", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_oppose_acid(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    static constexpr auto setting = make_oppose_setting(
        _("酸への耐性がついた気がする！", "You feel resistant to acid!"),
        _("酸への耐性が薄れた気がする。", "You feel less resistant to acid."),
        [](PlayerType *player) { return !is_oppose_acid(player); });
    return set_timed_effect(player_ptr, player_ptr->oppose_acid, v, do_dec, setting);
}

/*!
 * @brief 一時的電撃耐性の継続時間をセットする / Set "oppose_elec", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_oppose_elec(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    static constexpr auto setting = make_oppose_setting(
        _("電撃への耐性がついた気がする！", "You feel resistant to electricity!"),
        _("電撃への耐性が薄れた気がする。", "You feel less resistant to electricity."),
        [](PlayerType *player) { return !is_oppose_elec(player); });
    return set_timed_effect(player_ptr, player_ptr->oppose_elec, v, do_dec, setting);
}

/*!
 * @brief 一時的火炎耐性の継続時間をセットする / Set "oppose_fire", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_oppose_fire(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    if ((PlayerRace(player_ptr).equals(PlayerRaceType::BALROG) && (player_ptr->lev > 44)) || (player_ptr->mimic_form == MimicKindType::DEMON)) {
        v = 1;
    }

    static constexpr auto setting = make_oppose_setting(
        _("火への耐性がついた気がする！", "You feel resistant to fire!"),
        _("火への耐性が薄れた気がする。", "You feel less resistant to fire."),
        [](PlayerType *player) { return !is_oppose_fire(player); });
    return set_timed_effect(player_ptr, player_ptr->oppose_fire, v, do_dec, setting);
}

/*!
 * @brief 一時的冷気耐性の継続時間をセットする / Set "oppose_cold", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_oppose_cold(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    static constexpr auto setting = make_oppose_setting(
        _("冷気への耐性がついた気がする！", "You feel resistant to cold!"),
        _("冷気への耐性が薄れた気がする。", "You feel less resistant to cold."),
        [](PlayerType *player) { return !is_oppose_cold(player); });
    return set_timed_effect(player_ptr, player_ptr->oppose_cold, v, do_dec, setting);
}

/*!
 * @brief 一時的毒耐性の継続時間をセットする / Set "oppose_pois", notice observable changes
 * @param v 継続時間
 * @param do_dec 現在の継続時間より長い値のみ上書きする
 * @return ステータスに影響を及ぼす変化があった場合TRUEを返す。
 */
bool set_oppose_pois(PlayerType *player_ptr, TIME_EFFECT v, bool do_dec)
{
    if (PlayerClass(player_ptr).has_poison_resistance()) {
        v = 1;
    }

    static constexpr auto setting = make_oppose_setting(
        _("毒への耐性がついた気がする！", "You feel resistant to poison!"),
        _("毒への耐性が薄れた気がする。", "You feel less resistant to poison."),
        [](PlayerType *player) { return !is_oppose_pois(player); });
    return set_timed_effect(player_ptr, player_ptr->oppose_pois, v, do_dec, setting);
}

bool is_oppose_acid(PlayerType *player_ptr)
{
    auto can_oppose_acid = player_ptr->oppose_acid != 0;
    can_oppose_acid |= music_singing(player_ptr, MUSIC_RESIST);
    can_oppose_acid |= PlayerClass(player_ptr).samurai_stance_is(SamuraiStanceType::MUSOU);
    return can_oppose_acid;
}

bool is_oppose_elec(PlayerType *player_ptr)
{
    auto can_oppose_elec = player_ptr->oppose_elec != 0;
    can_oppose_elec |= music_singing(player_ptr, MUSIC_RESIST);
    can_oppose_elec |= PlayerClass(player_ptr).samurai_stance_is(SamuraiStanceType::MUSOU);
    return can_oppose_elec;
}

bool is_oppose_fire(PlayerType *player_ptr)
{
    auto can_oppose_fire = player_ptr->oppose_fire != 0;
    can_oppose_fire |= music_singing(player_ptr, MUSIC_RESIST);
    can_oppose_fire |= PlayerClass(player_ptr).samurai_stance_is(SamuraiStanceType::MUSOU);
    can_oppose_fire |= player_ptr->mimic_form == MimicKindType::DEMON;
    can_oppose_fire |= (PlayerRace(player_ptr).equals(PlayerRaceType::BALROG) && player_ptr->lev > 44);
    return can_oppose_fire;
}

bool is_oppose_cold(PlayerType *player_ptr)
{
    auto can_oppose_cold = player_ptr->oppose_cold != 0;
    can_oppose_cold |= music_singing(player_ptr, MUSIC_RESIST);
    can_oppose_cold |= PlayerClass(player_ptr).samurai_stance_is(SamuraiStanceType::MUSOU);
    return can_oppose_cold;
}

bool is_oppose_pois(PlayerType *player_ptr)
{
    PlayerClass pc(player_ptr);
    auto can_oppose_pois = player_ptr->oppose_pois != 0;
    can_oppose_pois |= music_singing(player_ptr, MUSIC_RESIST);
    can_oppose_pois |= pc.samurai_stance_is(SamuraiStanceType::MUSOU);
    can_oppose_pois |= pc.has_poison_resistance();
    return can_oppose_pois;
}
