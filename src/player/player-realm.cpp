/*!
 * @file player-realm.cpp
 * @brief プレイヤーの魔法領域を扱うクラスの実装
 */

#include "player/player-realm.h"
#include "birth/birth-explanations-table.h"
#include "locale/localized-string.h"
#include "object/tval-types.h"
#include "player-base/player-class.h"
#include "player-info/class-info.h"
#include "realm/realm-types.h"
#include "system/angband-exceptions.h"
#include "system/player-type-definition.h"
#include "system/spell-info-list.h"
#include "util/enum-converter.h"
#include <fmt/format.h>

namespace {

const std::map<RealmType, LocalizedString> realm_names = {
    { RealmType::NONE, { "魔法なし", "none" } },
    { RealmType::LIFE, { "生命", "Life" } },
    { RealmType::SORCERY, { "仙術", "Sorcery" } },
    { RealmType::NATURE, { "自然", "Nature" } },
    { RealmType::CHAOS, { "カオス", "Chaos" } },
    { RealmType::DEATH, { "暗黒", "Death" } },
    { RealmType::TRUMP, { "トランプ", "Trump" } },
    { RealmType::ARCANE, { "秘術", "Arcane" } },
    { RealmType::CRAFT, { "匠", "Craft" } },
    { RealmType::DAEMON, { "悪魔", "Daemon" } },
    { RealmType::CRUSADE, { "破邪", "Crusade" } },
    { RealmType::MUSIC, { "歌", "Music" } },
    { RealmType::HISSATSU, { "武芸", "Kendo" } },
    { RealmType::HEX, { "呪術", "Hex" } },
};

const std::map<RealmType, ItemKindType> realm_books = {
    { RealmType::NONE, ItemKindType::NONE },
    { RealmType::LIFE, ItemKindType::LIFE_BOOK },
    { RealmType::SORCERY, ItemKindType::SORCERY_BOOK },
    { RealmType::NATURE, ItemKindType::NATURE_BOOK },
    { RealmType::CHAOS, ItemKindType::CHAOS_BOOK },
    { RealmType::DEATH, ItemKindType::DEATH_BOOK },
    { RealmType::TRUMP, ItemKindType::TRUMP_BOOK },
    { RealmType::ARCANE, ItemKindType::ARCANE_BOOK },
    { RealmType::CRAFT, ItemKindType::CRAFT_BOOK },
    { RealmType::DAEMON, ItemKindType::DEMON_BOOK },
    { RealmType::CRUSADE, ItemKindType::CRUSADE_BOOK },
    { RealmType::MUSIC, ItemKindType::MUSIC_BOOK },
    { RealmType::HISSATSU, ItemKindType::HISSATSU_BOOK },
    { RealmType::HEX, ItemKindType::HEX_BOOK },
};

/*!
 * 職業毎に選択可能な第一領域魔法テーブル
 */
const std::map<PlayerClassType, RealmChoices> realm1_choices = {
    { PlayerClassType::MAGE, { RealmType::LIFE, RealmType::SORCERY, RealmType::NATURE, RealmType::CHAOS, RealmType::DEATH, RealmType::TRUMP, RealmType::ARCANE, RealmType::CRAFT, RealmType::DAEMON, RealmType::CRUSADE } },
    { PlayerClassType::PRIEST, { RealmType::LIFE, RealmType::DEATH, RealmType::DAEMON, RealmType::CRUSADE } },
    { PlayerClassType::ROGUE, { RealmType::SORCERY, RealmType::DEATH, RealmType::TRUMP, RealmType::ARCANE, RealmType::CRAFT } },
    { PlayerClassType::RANGER, { RealmType::NATURE } },
    { PlayerClassType::PALADIN, { RealmType::CRUSADE, RealmType::DEATH } },
    { PlayerClassType::WARRIOR_MAGE, { RealmType::ARCANE } },
    { PlayerClassType::CHAOS_WARRIOR, { RealmType::CHAOS, RealmType::DAEMON } },
    { PlayerClassType::MONK, { RealmType::LIFE, RealmType::NATURE, RealmType::DEATH, RealmType::CRAFT } },
    { PlayerClassType::HIGH_MAGE, { RealmType::LIFE, RealmType::SORCERY, RealmType::NATURE, RealmType::CHAOS, RealmType::DEATH, RealmType::TRUMP, RealmType::ARCANE, RealmType::CRAFT, RealmType::DAEMON, RealmType::CRUSADE, RealmType::HEX } },
    { PlayerClassType::TOURIST, { RealmType::ARCANE } },
    { PlayerClassType::BEASTMASTER, { RealmType::TRUMP } },
    { PlayerClassType::BARD, { RealmType::MUSIC } },
    { PlayerClassType::SAMURAI, { RealmType::HISSATSU } },
    { PlayerClassType::FORCETRAINER, { RealmType::LIFE, RealmType::NATURE, RealmType::DEATH, RealmType::CRAFT, RealmType::CRUSADE } },
};

/*!
 * 職業毎に選択可能な第二領域魔法テーブル
 */
const std::map<PlayerClassType, RealmChoices> realm2_choices = {
    { PlayerClassType::MAGE, { RealmType::LIFE, RealmType::SORCERY, RealmType::NATURE, RealmType::CHAOS, RealmType::DEATH, RealmType::TRUMP, RealmType::ARCANE, RealmType::CRAFT, RealmType::DAEMON, RealmType::CRUSADE } },
    { PlayerClassType::PRIEST, { RealmType::LIFE, RealmType::SORCERY, RealmType::NATURE, RealmType::CHAOS, RealmType::DEATH, RealmType::TRUMP, RealmType::ARCANE, RealmType::CRAFT, RealmType::DAEMON, RealmType::CRUSADE } },
    { PlayerClassType::RANGER, { RealmType::SORCERY, RealmType::CHAOS, RealmType::DEATH, RealmType::TRUMP, RealmType::ARCANE, RealmType::DAEMON } },
    { PlayerClassType::WARRIOR_MAGE, { RealmType::LIFE, RealmType::NATURE, RealmType::CHAOS, RealmType::DEATH, RealmType::TRUMP, RealmType::ARCANE, RealmType::SORCERY, RealmType::CRAFT, RealmType::DAEMON, RealmType::CRUSADE } },
};
}

PlayerRealm::PlayerRealm(PlayerType *player_ptr)
    : player_ptr(player_ptr)
    , realm1_(player_ptr->realm1, RealmPosition::FIRST)
    , realm2_(player_ptr->realm2, RealmPosition::SECOND)
{
}

const LocalizedString &PlayerRealm::get_name(RealmType realm)
{
    const auto it = realm_names.find(realm);
    if (it == realm_names.end()) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid realm: {}", enum2i(realm)));
    }
    return it->second;
}

std::string_view PlayerRealm::get_explanation(RealmType realm)
{
    if (is_magic(realm)) {
        return magic_explanations[enum2i(realm) - 1];
    }
    if (is_technic(realm)) {
        return technic_explanations[enum2i(realm) - MIN_TECHNIC];
    }

    THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid realm: {}", enum2i(realm)));
}

std::string_view PlayerRealm::get_subinfo(RealmType realm)
{
    if (is_magic(realm)) {
        return magic_subinfo[enum2i(realm) - 1];
    }
    if (is_technic(realm)) {
        return technic_subinfo[enum2i(realm) - MIN_TECHNIC];
    }

    THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid realm: {}", enum2i(realm)));
}

/*!
 * @brief 職業別の魔法の値を取得する
 * @param realm 領域
 * @param spell_id 呪文ID (0〜31)
 * @param position その領域を第一領域・第二領域のどちらとして選んでいるか (魔法領域だけ区別する)
 * @param pclass 職業。省略時はプレイヤーの職業 (mp_ptr)
 * @return 習得レベル・消費MP・難易度・初回経験値倍率
 */
const magic_type &PlayerRealm::get_spell_info(RealmType realm, int spell_id, RealmPosition position, tl::optional<PlayerClassType> pclass)
{
    if (spell_id < 0 || 32 <= spell_id) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid spell id: {}", spell_id));
    }

    if (!is_magic(realm) && !is_technic(realm)) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid realm: {}", enum2i(realm)));
    }

    // 技能領域は表が 1 つなので、位置によらず第一領域用の表を引く
    const auto table_position = is_magic(realm) ? position : RealmPosition::FIRST;
    if (pclass) {
        return class_magics_info.at(enum2i(*pclass)).spell_info(realm, spell_id, table_position);
    }
    return mp_ptr->spell_info(realm, spell_id, table_position);
}

/*!
 * @brief 職業の、領域の得意さの段階を取得する
 * @param realm 領域
 * @param position その領域を第一領域・第二領域のどちらとして選んでいるか
 * @param pclass 職業。省略時はプレイヤーの職業 (mp_ptr)
 * @return 得意さの段階 (正が得意、負が不得意)。職業が選べない魔法領域と技能領域は値なし
 * @details 魔法ごとの段階の上書きは含まない。
 */
tl::optional<int> PlayerRealm::get_aptitude(RealmType realm, RealmPosition position, tl::optional<PlayerClassType> pclass)
{
    if (is_technic(realm)) {
        return tl::nullopt;
    }
    if (!is_magic(realm)) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid realm: {}", enum2i(realm)));
    }

    const auto &magic = pclass ? class_magics_info.at(enum2i(*pclass)) : *mp_ptr;
    return magic.realm_aptitude(realm, position);
}

/*!
 * @brief 領域の魔法書のうち習得できる巻数を返す
 * @param realm 領域
 * @param pclass 職業 (省略時はプレイヤーの職業)
 * @return 習得できる巻数 (1〜4)。技能領域は職業によらず4
 */
int PlayerRealm::get_max_book(RealmType realm, tl::optional<PlayerClassType> pclass)
{
    if (is_technic(realm)) {
        return MAX_BOOKS_IN_REALM;
    }
    if (!is_magic(realm)) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid realm: {}", enum2i(realm)));
    }

    const auto &magic = pclass ? class_magics_info.at(enum2i(*pclass)) : *mp_ptr;
    return magic.max_book[enum2i(realm)];
}

/*!
 * @brief 習得できる巻数の制限のうえで、領域の魔法書のその巻を使えるか
 * @param realm 領域
 * @param sval 魔法書の巻の番号 (0 始まり)
 * @param pclass 職業 (省略時はプレイヤーの職業)
 * @return 習得できる巻数より前の巻なら true。巻数の制限の無い領域 (魔法領域でないもの) は常に true
 * @details 領域を選んでいるかどうかは見ない。習得できる巻数より後ろの魔法書は、読むことも学ぶことも唱えることもできない。
 */
bool PlayerRealm::can_use_book(RealmType realm, int sval, tl::optional<PlayerClassType> pclass)
{
    if (!is_magic(realm)) {
        return true;
    }

    return sval < get_max_book(realm, pclass);
}

const std::string &PlayerRealm::get_spell_name(RealmType realm, int spell_id)
{
    if (spell_id < 0 || 32 <= spell_id) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid spell id: {}", spell_id));
    }

    if (!is_magic(realm) && !is_technic(realm)) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid realm: {}", enum2i(realm)));
    }

    const auto &spell_info = SpellInfoList::get_instance().get_spell_info(realm, spell_id);
    return spell_info.name;
}

const std::string &PlayerRealm::get_spell_description(RealmType realm, int spell_id)
{
    if (spell_id < 0 || 32 <= spell_id) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid spell id: {}", spell_id));
    }

    if (!is_magic(realm) && !is_technic(realm)) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid realm: {}", enum2i(realm)));
    }

    const auto &spell_info = SpellInfoList::get_instance().get_spell_info(realm, spell_id);
    return spell_info.description;
}

ItemKindType PlayerRealm::get_book(RealmType realm)
{
    const auto it = realm_books.find(realm);
    if (it == realm_books.end()) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid realm: {}", enum2i(realm)));
    }
    return it->second;
}

RealmChoices PlayerRealm::get_realm1_choices(PlayerClassType pclass)
{
    const auto it = realm1_choices.find(pclass);
    if (it == realm1_choices.end()) {
        return {};
    }
    return it->second;
}

RealmChoices PlayerRealm::get_realm2_choices(PlayerClassType pclass)
{
    const auto it = realm2_choices.find(pclass);
    if (it == realm2_choices.end()) {
        return {};
    }
    return it->second;
}

RealmType PlayerRealm::get_realm_of_book(ItemKindType book)
{
    auto it = std::find_if(realm_books.begin(), realm_books.end(), [book](const auto &entry) { return entry.second == book; });
    return it == realm_books.end() ? RealmType::NONE : it->first;
}

bool PlayerRealm::is_magic(RealmType realm)
{
    return MAGIC_REALM_RANGE.contains(realm);
}

bool PlayerRealm::is_technic(RealmType realm)
{
    return TECHNIC_REALM_RANGE.contains(realm);
}

const PlayerRealm::Realm &PlayerRealm::realm1() const
{
    return this->realm1_;
}

const PlayerRealm::Realm &PlayerRealm::realm2() const
{
    return this->realm2_;
}

bool PlayerRealm::is_realm_hex() const
{
    return this->realm1_.equals(RealmType::HEX);
}

void PlayerRealm::reset()
{
    this->set_(RealmType::NONE, RealmType::NONE);
}

void PlayerRealm::set(RealmType realm1, RealmType realm2)
{
    if (!is_magic(realm1) && !is_technic(realm1)) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid realm1: {}", enum2i(realm1)));
    }
    if (realm2 != RealmType::NONE && !is_magic(realm2) && !is_technic(realm2)) {
        THROW_EXCEPTION(std::invalid_argument, fmt::format("Invalid realm2: {}", enum2i(realm2)));
    }

    this->set_(realm1, realm2);
}

void PlayerRealm::set_(RealmType realm1, RealmType realm2)
{
    this->player_ptr->realm1 = realm1;
    this->player_ptr->realm2 = realm2;
    this->realm1_ = Realm(realm1, RealmPosition::FIRST);
    this->realm2_ = Realm(realm2, RealmPosition::SECOND);
}

/*!
 * @brief 指定した領域を第一領域・第二領域のどちらとして扱うかを返す
 * @param realm 領域
 * @return 第二領域として選んでいるか、まだ選んでいないが第二領域に選べる領域なら SECOND。
 * 第一領域、全領域職の詠唱、第二領域に選べない領域、技能領域は FIRST
 * @details 選んでいない領域の魔法書を読むとき (第二領域を変える前の下見) は、選んだ後に使う第二領域用の表を見せる。
 * 第一領域は選び直せないので、選んでいない領域を第一領域として使うことはない。
 */
RealmPosition PlayerRealm::position_of(RealmType realm) const
{
    if (realm == RealmType::NONE) {
        return RealmPosition::FIRST;
    }
    if (this->realm2_.equals(realm)) {
        return RealmPosition::SECOND;
    }
    if (this->realm1_.equals(realm)) {
        return RealmPosition::FIRST;
    }

    const auto pclass = this->player_ptr->pclass;
    if (PlayerClass::is_every_magic(pclass)) {
        return RealmPosition::FIRST;
    }
    return get_realm2_choices(pclass).has(realm) ? RealmPosition::SECOND : RealmPosition::FIRST;
}

PlayerRealm::Realm::Realm(RealmType realm, RealmPosition position)
    : realm_(realm)
    , position_(position)
{
}

/*!
 * @brief この領域を第一領域・第二領域のどちらとして選んでいるかを返す
 * @return 領域の位置
 */
RealmPosition PlayerRealm::Realm::position() const
{
    return this->position_;
}

const LocalizedString &PlayerRealm::Realm::get_name() const
{
    return PlayerRealm::get_name(this->realm_);
}

std::string_view PlayerRealm::Realm::get_explanation() const
{
    return PlayerRealm::get_explanation(this->realm_);
}

std::string_view PlayerRealm::Realm::get_subinfo() const
{
    return PlayerRealm::get_subinfo(this->realm_);
}

const magic_type &PlayerRealm::Realm::get_spell_info(int spell_id) const
{
    return PlayerRealm::get_spell_info(this->realm_, spell_id, this->position_);
}

const std::string &PlayerRealm::Realm::get_spell_name(int spell_id) const
{
    return PlayerRealm::get_spell_name(this->realm_, spell_id);
}

const std::string &PlayerRealm::Realm::get_spell_description(int spell_id) const
{
    return PlayerRealm::get_spell_description(this->realm_, spell_id);
}

ItemKindType PlayerRealm::Realm::get_book() const
{
    return PlayerRealm::get_book(this->realm_);
}

bool PlayerRealm::Realm::is_available() const
{
    return this->realm_ != RealmType::NONE;
}

bool PlayerRealm::Realm::is_good_attribute() const
{
    return this->realm_ == RealmType::LIFE || this->realm_ == RealmType::CRUSADE;
}

bool PlayerRealm::Realm::equals(RealmType realm) const
{
    return this->realm_ == realm;
}

RealmType PlayerRealm::Realm::to_enum() const
{
    return this->realm_;
}
