/*!
 * @file monrace-service.cpp
 * @brief モンスター種族定義と、プレイ中の記録・存在数を組み合わせる
 */

#include "system/monrace/monrace-service.h"
#include "monster-attack/monster-attack-table.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-populations.h"
#include "system/monrace/monrace-records.h"
#include "system/player/player-level.h"
#include "system/system-variables.h"
#include "util/string-processor.h"
#include <fmt/format.h>
#ifndef JP
#include "locale/english.h"
#endif

namespace {
constexpr auto MAX_MONSTER_NUM = 100; /*!< 1種類の非ユニークモンスターが1フロアに存在できる最大数 */

template <class T>
int count_lore_mflag_group(const EnumClassFlagGroup<T> &flags, const EnumClassFlagGroup<T> &r_flags)
{
    auto result_flags = flags;
    return result_flags.reset(r_flags).count();
}

/*!
 * @brief 種族IDから種族定義を得る
 * @param monrace_id 種族ID
 * @return 種族定義
 */
const MonraceDefinition &definition_of(MonraceId monrace_id)
{
    const auto &monraces = MonraceList::get_instance();
    return monraces.get_monrace(monrace_id);
}

MonracePopulation &population_of(MonraceId monrace_id)
{
    return MonracePopulations::get_instance().get_population(monrace_id);
}
}

/*!
 * @brief モンスターを引数で与えたフィルタ関数で検索する
 *
 * @param filter このフィルタ関数がtrueを返すモンスターを検索する
 * @param is_known_only trueならばプレイヤーが既知のモンスターのみを対象とする。falseならば全てのモンスターを対象とする。
 * @return std::vector<MonraceId> 検索結果のモンスター種族IDリスト
 */
std::vector<MonraceId> MonraceService::search(const std::function<bool(const MonraceDefinition &)> &filter, bool is_known_only)
{
    std::vector<MonraceId> result_ids;
    const auto &records = MonraceRecords::get_instance();
    for (const auto &[id, monrace] : MonraceList::get_instance()) {
        if (!monrace->is_valid()) {
            continue;
        }

        if (is_known_only && !records.has_been_seen(id)) {
            continue;
        }

        if (filter(*monrace)) {
            result_ids.push_back(id);
        }
    }

    return result_ids;
}

/*!
 * @brief モンスターを名前で検索する
 *
 * 引数で与えた名前を含む(部分一致)モンスターを検索する。
 *
 * @param name 検索するモンスターの名前
 * @param is_known_only trueならばプレイヤーが既知のモンスターのみを対象とする。falseならば全てのモンスターを対象とする。
 * @return std::vector<MonraceId> 検索結果のモンスター種族IDリスト
 */
std::vector<MonraceId> MonraceService::search_by_name(std::string_view name, bool is_known_only)
{
    std::vector<MonraceId> result_ids;
    const auto lowered_search_name = str_tolower(name);

    auto filter = [&](const MonraceDefinition &monrace) {
        const auto lowered_en_name = str_tolower(monrace.name.en_string());

#ifdef JP
        return str_find(lowered_en_name, lowered_search_name) || str_find(monrace.name.string(), lowered_search_name);
#else
        return str_find(lowered_en_name, lowered_search_name);
#endif
    };

    return search(std::move(filter), is_known_only);
}

/*!
 * @brief モンスターのシンボルで検索する
 *
 * @param symbol 検索するモンスターのシンボル
 * @param is_known_only trueならばプレイヤーが既知のモンスターのみを対象とする。falseならば全てのモンスターを対象とする。
 * @return std::vector<MonraceId> 検索結果のモンスター種族IDリスト
 */
std::vector<MonraceId> MonraceService::search_by_symbol(char symbol, bool is_known_only)
{
    auto filter = [&](const MonraceDefinition &monrace) {
        return monrace.symbol_char_is_any_of(std::string(1, symbol));
    };

    return search(std::move(filter), is_known_only);
}

/*!
 * @brief 調査で、この種族の思い出を埋める
 * @param monrace_id 調査する種族ID。定義とプレイ中の記録は、このIDでリストから取る
 * @return 新しく知ったことがあるときのメッセージ。既に全部知っているときは値なし
 */
tl::optional<std::string> MonraceService::probe_lore(MonraceId monrace_id)
{
    const auto &monraces = MonraceList::get_instance();
    const auto &monrace = monraces.get_monrace(monrace_id);
    auto &record = MonraceRecords::get_instance().get_record(monrace_id);
    auto learned = false;
    if (record.get_woken_count() != MAX_UCHAR) {
        learned = true;
    }

    if (record.get_unnoticed_count() != MAX_UCHAR) {
        learned = true;
    }

    record.set_woken_count(MAX_UCHAR);
    record.set_unnoticed_count(MAX_UCHAR);
    for (auto i = 0; i < std::ssize(monrace.blows); i++) {
        const auto &blow = monrace.blows[i];
        if ((blow.effect != RaceBlowEffectType::NONE) || (blow.method != RaceBlowMethodType::NONE)) {
            if (record.get_seen_blows_count(i) != MAX_UCHAR) {
                learned = true;
            }

            record.set_seen_blows_count(i, MAX_UCHAR);
        }
    }

    using Mdt = MonsterDropType;
    auto num_drops = (monrace.drop_flags.has(Mdt::DROP_4D2) ? 8 : 0);
    num_drops += (monrace.drop_flags.has(Mdt::DROP_3D2) ? 6 : 0);
    num_drops += (monrace.drop_flags.has(Mdt::DROP_2D2) ? 4 : 0);
    num_drops += (monrace.drop_flags.has(Mdt::DROP_1D2) ? 2 : 0);
    num_drops += (monrace.drop_flags.has(Mdt::DROP_90) ? 1 : 0);
    num_drops += (monrace.drop_flags.has(Mdt::DROP_60) ? 1 : 0);
    if (monrace.drop_flags.has_not(Mdt::ONLY_GOLD)) {
        if (record.get_most_items_dropped() != num_drops) {
            learned = true;
        }

        record.set_most_items_dropped(num_drops);
    }

    if (monrace.drop_flags.has_not(Mdt::ONLY_ITEM)) {
        if (record.get_most_gold_dropped() != num_drops) {
            learned = true;
        }

        record.set_most_gold_dropped(num_drops);
    }

    if (record.get_seen_spell_kinds_count() != MAX_UCHAR) {
        learned = true;
    }

    record.set_seen_spell_kinds_count(MAX_UCHAR);
    learned |= count_lore_mflag_group(monrace.resistance_flags, record.get_known_resistances()) > 0;
    learned |= count_lore_mflag_group(monrace.ability_flags, record.get_known_abilities()) > 0;
    learned |= count_lore_mflag_group(monrace.aura_flags, record.get_known_auras()) > 0;
    learned |= count_lore_mflag_group(monrace.behavior_flags, record.get_known_habits()) > 0;
    learned |= count_lore_mflag_group(monrace.drop_flags, record.get_known_drops()) > 0;
    learned |= count_lore_mflag_group(monrace.feature_flags, record.get_known_movements()) > 0;
    learned |= count_lore_mflag_group(monrace.special_flags, record.get_known_special_traits()) > 0;
    learned |= count_lore_mflag_group(monrace.misc_flags, record.get_known_other_traits()) > 0;

    record.set_known_resistances(monrace.resistance_flags);
    record.set_known_abilities(monrace.ability_flags);
    record.set_known_auras(monrace.aura_flags);
    record.set_known_habits(monrace.behavior_flags);
    record.set_known_drops(monrace.drop_flags);
    record.set_known_movements(monrace.feature_flags);
    record.set_known_special_traits(monrace.special_flags);
    record.set_known_other_traits(monrace.misc_flags);
    if (!record.knows_evolution()) {
        learned = true;
    }

    record.notice_evolution();
    if (!learned) {
        return tl::nullopt;
    }

#ifdef JP
    return fmt::format("{}についてさらに詳しくなった気がする。", monrace.name);
#else
    constexpr auto preamble = "You now know more about ";
    if (monrace.kind_flags.has(MonsterKindType::UNIQUE)) {
        return fmt::format("{}{}.", preamble, monrace.name);
    }
    const auto nm = pluralize(monrace.name);
    return fmt::format("{}{}.", preamble, nm);
#endif
}

/*!
 * @brief モンスターの打撃威力を知ることができるかどうかを返す
 * @param monrace_id 判定する種族ID
 * @param blow_index 確認したい攻撃手番
 * @return 敵のダメージダイスを知る条件が満たされているか否か
 * @details レベルの高いモンスターほど被打撃数が少なくても打撃威力が分かる
 */
bool MonraceService::is_blow_damage_known(MonraceId monrace_id, int blow_index)
{
    const auto &monraces = MonraceList::get_instance();
    const auto &monrace = monraces.get_monrace(monrace_id);
    const auto &record = MonraceRecords::get_instance().get_record(monrace_id);
    const auto seen_blows = record.get_seen_blows_count(blow_index);
    auto max_damage = monrace.blows[blow_index].damage_dice.maxroll();
    if (max_damage >= ((4 + monrace.level) * MAX_UCHAR) / 80) {
        max_damage = ((4 + monrace.level) * MAX_UCHAR - 1) / 80;
    }

    if ((4 + monrace.level) * seen_blows > 80 * max_damage) {
        return true;
    }

    if (monrace.kind_flags.has_not(MonsterKindType::UNIQUE)) {
        return false;
    }

    return (4 + monrace.level) * (2 * seen_blows) > 80 * max_damage;
}

/*!
 * @brief 撃破時に落ちた数の最大と、上質な品の有無を覚える
 * @param monrace_id 覚える種族ID
 * @param num_item 今回落としたアイテム数
 * @param num_gold 今回落とした財宝の数
 */
void MonraceService::make_lore_treasure(MonraceId monrace_id, int num_item, int num_gold)
{
    const auto &monraces = MonraceList::get_instance();
    const auto &monrace = monraces.get_monrace(monrace_id);
    auto &record = MonraceRecords::get_instance().get_record(monrace_id);
    record.raise_most_items_dropped(num_item);
    record.raise_most_gold_dropped(num_gold);
    if (monrace.drop_flags.has(MonsterDropType::DROP_GOOD)) {
        record.learn_drop(MonsterDropType::DROP_GOOD);
    }

    if (monrace.drop_flags.has(MonsterDropType::DROP_GREAT)) {
        record.learn_drop(MonsterDropType::DROP_GREAT);
    }
}

/*!
 * @brief 詳細情報(HP,AC,スキルダメージの量)を得ることができるかを返す
 * @param monrace_id 判定する種族ID。定義とプレイ中の記録は、このIDでリストから取る
 * @return モンスターの詳細情報を得る条件が満たされているか否か
 * @details 高レベルモンスターほど撃破数は少なくても詳細を知ることができる
 */
bool MonraceService::is_details_known(MonraceId monrace_id)
{
    const auto &monraces = MonraceList::get_instance();
    const auto &monrace = monraces.get_monrace(monrace_id);
    const auto &record = MonraceRecords::get_instance().get_record(monrace_id);
    const auto kills_all_games = record.get_kills_all_games();
    if ((record.get_seen_spell_kinds_count() == MAX_UCHAR) || (kills_all_games > 304 / (4 + monrace.level))) {
        return true;
    }

    if (monrace.kind_flags.has_not(MonsterKindType::UNIQUE)) {
        return false;
    }

    return kills_all_games > 304 / (38 + (5 * monrace.level) / 4);
}

/*!
 * @brief 種族の出現規則から、残せる数の初期値を入れる
 * @param monrace_id 出現規則を持つ種族
 */
void MonraceService::reset_max_number(MonraceId monrace_id)
{
    const auto &monrace = definition_of(monrace_id);
    auto &population = population_of(monrace_id);
    if (monrace.kind_flags.has(MonsterKindType::UNIQUE) || monrace.population_flags.has(MonsterPopulationType::ONLY_ONE)) {
        population.set_max_number(MAX_UNIQUE_NUM);
        return;
    }

    if (monrace.population_flags.has(MonsterPopulationType::NAZGUL)) {
        population.set_max_number(MAX_NAZGUL_NUM);
        return;
    }

    if (monrace.population_flags.has(MonsterPopulationType::BUNBUN_STRIKER)) {
        population.set_max_number(MAX_BUNBUN_NUM);
        return;
    }

    population.set_max_number(MAX_MONSTER_NUM);
}

/*!
 * @brief ユニークが撃破済みかを返す
 * @param monrace_id 種別を持つ種族
 * @return ユニークかつ残せる数が 0 ならば true
 */
bool MonraceService::is_dead_unique(MonraceId monrace_id)
{
    return definition_of(monrace_id).kind_flags.has(MonsterKindType::UNIQUE) && (population_of(monrace_id).get_max_number() == 0);
}

/*!
 * @brief 生きているか死んでいるユニークだけを、表示対象として残す
 * @param monrace_id 表示する種族
 * @param is_alive 生きているユニークのリストならば true、撃破したユニークのリストならば false
 * @return is_alive の条件に見合うユニークならば true
 * @details 闘技場のモンスターとは再戦できないので、生きているなら表示から外す。
 */
bool MonraceService::should_display(MonraceId monrace_id, bool is_alive)
{
    const auto &monrace = definition_of(monrace_id);
    if (monrace.kind_flags.has_not(MonsterKindType::UNIQUE)) {
        return false;
    }

    const auto is_except_arena = is_alive ? (monrace.rarity > 100) && (monrace.misc_flags.has_not(MonsterMiscType::QUESTOR)) : false;
    if (is_except_arena) {
        return false;
    }

    const auto max_num = population_of(monrace_id).get_max_number();
    if (is_alive) {
        return max_num > 0;
    }

    return max_num == 0;
}

/*!
 * @brief この種族を今の階に生成できるかを返す
 * @param monrace_id 生成する種族
 * @return 生成できるならば true
 * @details ユニークとナズグルは、今いる数が残せる数より少ないときだけ生成できる。
 */
bool MonraceService::can_generate(MonraceId monrace_id)
{
    const auto &monrace = definition_of(monrace_id);
    const auto &population = population_of(monrace_id);
    auto allows_generation = monrace.kind_flags.has_not(MonsterKindType::UNIQUE) && monrace.population_flags.has_not(MonsterPopulationType::NAZGUL);
    allows_generation |= population.get_current_number() < population.get_max_number();
    return allows_generation;
}

/*!
 * @brief 悪夢に出現してよいかを返す
 * @param monrace_id 判定する種族ID
 * @return エルドリッチホラーであり、階が今のレベルより高いならば true
 */
bool MonraceService::is_suitable_for_nightmare(MonraceId monrace_id)
{
    const auto &monrace = definition_of(monrace_id);
    const auto player_level = PlayerLevel::get_instance().current();
    return monrace.misc_flags.has(MonsterMiscType::ELDRITCH_HORROR) && (monrace.level > player_level);
}
