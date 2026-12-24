/*!
 * @file monrace-list.cpp
 * @brief モンスター種族の集合論的処理実装
 */

#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-configs.h"
#include "system/monrace/monrace-definition.h"
#include "system/monrace/monrace-populations.h"
#include "system/monrace/monrace-records.h"
#include "system/monrace/monrace-service.h"
#include "util/enum-converter.h"
#include "util/probability-table.h"
#include <algorithm>
#include <ranges>
#include <vector>

namespace {
const std::set<MonraceId> DARK_ELF_RACES = {
    MonraceId::D_ELF,
    MonraceId::D_ELF_MAGE,
    MonraceId::D_ELF_WARRIOR,
    MonraceId::D_ELF_PRIEST,
    MonraceId::D_ELF_LORD,
    MonraceId::D_ELF_WARLOCK,
    MonraceId::D_ELF_DRUID,
    MonraceId::NIGHTBLADE,
    MonraceId::D_ELF_SORC,
    MonraceId::D_ELF_SHADE,
};

const std::set<MonraceId> CHAPEL_RACES = {
    MonraceId::NOV_PRIEST,
    MonraceId::NOV_PALADIN,
    MonraceId::NOV_PRIEST_G,
    MonraceId::NOV_PALADIN_G,
    MonraceId::PRIEST,
    MonraceId::JADE_MONK,
    MonraceId::IVORY_MONK,
    MonraceId::ULTRA_PALADIN,
    MonraceId::EBONY_MONK,
    MonraceId::W_KNIGHT,
    MonraceId::KNI_TEMPLAR,
    MonraceId::PALADIN,
    MonraceId::TOPAZ_MONK,
};

//! 「Aシンボルだが天使ではない」モンスターのリスト.
const std::set<MonraceId> NON_ANGEL_RACES = {
    MonraceId::A_GOLD,
    MonraceId::A_SILVER,
};
}

const std::map<MonraceId, std::set<MonraceId>> MonraceList::unified_uniques = {
    { MonraceId::BANORLUPART, { MonraceId::BANOR, MonraceId::LUPART } },
};

MonraceList MonraceList::instance{};

bool MonraceList::is_valid(MonraceId monrace_id)
{
    return monrace_id != MonraceId::PLAYER;
}

const std::map<MonraceId, std::set<MonraceId>> &MonraceList::get_unified_uniques()
{
    return unified_uniques;
}

MonraceList &MonraceList::get_instance()
{
    return instance;
}

/*!
 * @brief どのモンスター種族でもない事を意味する MonraceId を返す
 * @details 実態は MonraceId::PLAYER だが、この値は実際にプレイヤーとしての意味として使われる場合
 * （召喚主がプレイヤーの場合やマップ上の表示属性情報等）とどのモンスターでもない意味として使われる場合があるので、
 * 後者ではこれを使用することでコード上の意図をわかりやすくする。
 *
 * @return (どのモンスター種族でもないという意味での) MonraceId::PLAYER を返す
 */
MonraceId MonraceList::empty_id()
{
    return MonraceId::PLAYER;
}

bool MonraceList::is_tsuchinoko(MonraceId monrace_id)
{
    return monrace_id == MonraceId::TSUCHINOKO;
}

bool MonraceList::is_dark_elf(MonraceId monrace_id)
{
    return DARK_ELF_RACES.contains(monrace_id);
}

bool MonraceList::is_chapel(MonraceId monrace_id)
{
    return CHAPEL_RACES.contains(monrace_id);
}

MonraceDefinition &MonraceList::emplace(MonraceId monrace_id)
{
    auto &monrace = this->monraces.emplace_hint(this->monraces.end(), monrace_id, std::make_shared<MonraceDefinition>())->second;
    this->add_to_index(monrace_id, monrace);
    MonraceConfigs::get_instance().ensure(monrace_id);
    MonracePopulations::get_instance().ensure(monrace_id);
    return *monrace;
}

/*!
 * @brief 種族IDから種族定義を索引で引く
 * @param monrace_id モンスター種族ID
 * @return 種族定義
 * @details 索引に無い種族IDは、従来どおり std::map::at() で std::out_of_range を投げる
 */
const std::shared_ptr<MonraceDefinition> &MonraceList::find(MonraceId monrace_id) const
{
    const auto index = static_cast<size_t>(enum2i(monrace_id));
    if ((index < this->monraces_by_id.size()) && this->monraces_by_id[index]) {
        return this->monraces_by_id[index];
    }

    return this->monraces.at(monrace_id);
}

/*!
 * @brief モンスター定義を種族IDから直接得る (非const版)
 * @param monrace_id モンスター種族ID
 * @return モンスター定義への参照
 * @details モンスター実体からモンスター定義を得るためには使用しないこと
 */
MonraceDefinition &MonraceList::get_monrace(MonraceId monrace_id)
{
    return *this->find(monrace_id);
}

/*!
 * @brief モンスター定義を種族IDから直接得る (const版)
 * @param monrace_id モンスター種族ID
 * @return モンスター定義への参照
 * @details モンスター実体からモンスター定義を得るためには使用しないこと
 */
const MonraceDefinition &MonraceList::get_monrace(MonraceId monrace_id) const
{
    return *this->find(monrace_id);
}

std::shared_ptr<MonraceDefinition> MonraceList::get_monrace_shared(MonraceId monrace_id)
{
    return this->find(monrace_id);
}

std::shared_ptr<const MonraceDefinition> MonraceList::get_monrace_shared(MonraceId monrace_id) const
{
    return this->find(monrace_id);
}

const std::vector<MonraceId> &MonraceList::get_valid_monrace_ids() const
{
    static std::vector<MonraceId> valid_monraces;
    if (!valid_monraces.empty()) {
        return valid_monraces;
    }

    std::transform(++this->monraces.begin(), this->monraces.end(), std::back_inserter(valid_monraces), [](auto &x) { return x.first; });
    return valid_monraces;
}

bool MonraceList::is_angel(MonraceId monrace_id) const
{
    const auto &monrace = this->get_monrace(monrace_id);
    auto is_angel = monrace.is_angel_superficially();
    is_angel &= !NON_ANGEL_RACES.contains(monrace_id);
    return is_angel;
}

/*!
 * @brief 合体/分離ユニーク判定
 * @param monrace_id 調査対象のモンスター種族ID
 * @return 合体/分離ユニークか否か
 * @details 合体/分離ユニークは、賞金首にもランダムクエスト討伐対象にもならない.
 */
bool MonraceList::can_unify_separate(MonraceId monrace_id) const
{
    if (unified_uniques.contains(monrace_id)) {
        return true;
    }

    return std::any_of(unified_uniques.begin(), unified_uniques.end(), [monrace_id](const auto &x) { return x.second.contains(monrace_id); });
}

/*!
 * @brief 合体ユニークの死亡処理
 * @details 分離/合体が A = B + C + D という図式の時、Aが死亡した場合BとCとDも死亡処理を行う。
 * B・C・Dのいずれかが死亡した場合、その死亡したユニークに加えてAの死亡処理も行う。
 * v3.0.0 α89現在は、分離後のユニーク数は2のみ。3以上は将来の拡張。
 * @param monrace_id 実際に死亡したモンスターの種族ID
 */
void MonraceList::kill_unified_unique(MonraceId monrace_id)
{
    const auto it_unique = unified_uniques.find(monrace_id);
    if (it_unique != unified_uniques.end()) {
        for (const auto separate : it_unique->second) {
            MonracePopulations::get_instance().get_population(separate).kill_unique();
        }

        return;
    }

    for (const auto &[unified_unique, separates] : unified_uniques) {
        if (separates.contains(monrace_id)) {
            MonracePopulations::get_instance().get_population(unified_unique).kill_unique();
            return;
        }
    }
}

/*!
 * @brief 合体ユニークの生成可能確認
 * @param monrace_id 生成しようとしているモンスターの種族ID
 * @return 合体後ユニークが生成可能か否か
 * @details 分離も合体もしないならば常にtrue
 * 分離ユニークもtrueだが、通常レアリティ255のためこのメソッドとは別処理で生成不能
 * 分離/合体が A = B + C + D という図式の時、B・C・Dのいずれか1体がフロア内に生成済の場合、Aの生成を抑制する
 */
bool MonraceList::is_selectable(MonraceId monrace_id) const
{
    const auto it = unified_uniques.find(monrace_id);
    if (it == unified_uniques.end()) {
        return true;
    }

    return std::all_of(it->second.begin(), it->second.end(), [](const auto x) { return !MonracePopulations::get_instance().get_population(x).has_entity(); });
}

bool MonraceList::is_unified(MonraceId monrace_id) const
{
    return unified_uniques.contains(monrace_id);
}

/*!
 * @brief 合体ユニークの各分離ユニークが全員フロアにいるかをチェックする
 * @param monrace_id 合体ユニークの種族ID
 * @return 全員が現在フロアに生成されているか
 */
bool MonraceList::exists_separates(MonraceId monrace_id) const
{
    const auto &separates = unified_uniques.at(monrace_id);
    return std::all_of(separates.begin(), separates.end(), [](const auto x) { return MonracePopulations::get_instance().get_population(x).has_entity(); });
}

/*!
 * @brief 与えられたIDが分離ユニークのいずれかに一致するかをチェックする
 * @param monrace_id 調査対象のモンスター種族ID
 */
bool MonraceList::is_separated(MonraceId monrace_id) const
{
    if (unified_uniques.contains(monrace_id)) {
        return false;
    }

    return std::any_of(unified_uniques.begin(), unified_uniques.end(), [monrace_id](const auto &x) { return x.second.contains(monrace_id); });
}

/*!
 * @brief 合体ユニークが分離魔法を唱えられるかをチェックする
 * @param monrace_id 分離ユニークの種族ID
 * @param hp 分離ユニークの現在HP
 * @param maxhp 分離ユニークの最大HP (衰弱を含)
 */
bool MonraceList::can_select_separate(MonraceId monrace_id, const int hp, const int maxhp) const
{
    if (unified_uniques.contains(monrace_id)) {
        return false;
    }

    const auto end = unified_uniques.end();
    const auto it = std::find_if(unified_uniques.begin(), end, [monrace_id](const auto &x) { return x.second.contains(monrace_id); });
    if (it == end) {
        return false;
    }

    auto &found_separates = it->second;
    if (hp >= (maxhp / static_cast<int>(found_separates.size()))) {
        return false;
    }

    return std::all_of(found_separates.begin(), found_separates.end(), [](const auto x) {
        return !MonraceService::is_dead_unique(x);
    });
}

/*!
 * @brief 合体ユニークの分離先ユニークのいずれかをランダムで1つ選択する
 *
 * @param monrace_id 合体ユニークのモンスター種族ID
 * @return 分離先ユニークのモンスター種族ID。合体ユニークでない場合は monrace_id がそのまま返る
 */
MonraceId MonraceList::select_random_separated_unique_of(MonraceId monrace_id) const
{
    const auto it = unified_uniques.find(monrace_id);
    if (it != unified_uniques.end()) {
        return rand_choice(it->second);
    }

    return monrace_id;
}

bool MonraceList::order(MonraceId id1, MonraceId id2, bool is_detailed) const
{
    const auto &monrace1 = this->find(id1);
    const auto &monrace2 = this->find(id2);
    if (is_detailed) {
        const auto &records = MonraceRecords::get_instance();
        const auto pkills1 = records.get_record(id1).get_witnessed_kills_this_game();
        const auto pkills2 = records.get_record(id2).get_witnessed_kills_this_game();
        if (pkills1 < pkills2) {
            return true;
        }

        if (pkills1 > pkills2) {
            return false;
        }

        const auto tkills1 = records.get_record(id1).get_kills_all_games();
        const auto tkills2 = records.get_record(id2).get_kills_all_games();
        if (tkills1 < tkills2) {
            return true;
        }

        if (tkills1 > tkills2) {
            return false;
        }
    }

    const auto level1 = monrace1->level;
    const auto level2 = monrace2->level;
    if (level1 < level2) {
        return true;
    }

    if (level1 > level2) {
        return false;
    }

    const auto exp1 = monrace1->mexp;
    const auto exp2 = monrace2->mexp;
    if (exp1 < exp2) {
        return true;
    }

    if (exp1 > exp2) {
        return false;
    }

    return id1 < id2;
}

bool MonraceList::order_level(MonraceId id1, MonraceId id2) const
{
    const auto &monrace1 = this->get_monrace(id1);
    const auto &monrace2 = this->get_monrace(id2);
    return monrace1.order_level_strictly(monrace2);
}

bool MonraceList::order_level_unique(MonraceId id1, MonraceId id2) const
{
    const auto &monrace1 = this->get_monrace(id1);
    const auto &monrace2 = this->get_monrace(id2);
    const auto order_level = monrace2.order_level(monrace1);
    if (order_level) {
        return *order_level;
    }

    if (monrace1.kind_flags.has_not(MonsterKindType::UNIQUE) && monrace2.kind_flags.has(MonsterKindType::UNIQUE)) {
        return true;
    }

    if (monrace1.kind_flags.has(MonsterKindType::UNIQUE) && monrace2.kind_flags.has_not(MonsterKindType::UNIQUE)) {
        return false;
    }

    return id1 < id2;
}

/*!
 * @brief (MonraceId::PLAYERを除く)実在するすべてのモンスター種族IDから等確率で1つ選択する
 *
 * @param rng 乱数生成器
 * @return 選択したモンスター種族ID
 */
MonraceId MonraceList::pick_id_at_random(xso::rng32 &rng) const
{
    static ProbabilityTable<MonraceId> table;
    if (table.empty()) {
        for (const auto &[monrace_id, monrace] : this->monraces) {
            if (monrace->is_valid()) {
                table.entry_item(monrace_id, 1);
            }
        }
    }

    return table.pick_one_at_random(rng);
}

/*!
 * @brief ゲームの乱数生成器で、(MonraceId::PLAYERを除く)実在するすべてのモンスター種族IDから等確率で1つ選択する
 *
 * @return 選択したモンスター種族ID
 */
MonraceId MonraceList::pick_id_at_random() const
{
    return this->pick_id_at_random(get_game_rng());
}

const MonraceDefinition &MonraceList::pick_monrace_at_random(xso::rng32 &rng) const
{
    return *this->find(this->pick_id_at_random(rng));
}

const MonraceDefinition &MonraceList::pick_monrace_at_random() const
{
    return this->pick_monrace_at_random(get_game_rng());
}

int MonraceList::calc_defeat_count() const
{
    auto total = 0;
    const auto &records = MonraceRecords::get_instance();
    for (const auto &[monrace_id, monrace] : this->monraces) {
        if (!monrace->is_valid()) {
            continue;
        }

        if (monrace->kind_flags.has(MonsterKindType::UNIQUE)) {
            if (MonraceService::is_dead_unique(monrace_id)) {
                total++;
            }

            continue;
        }

        const auto witnessed_kills = records.get_record(monrace_id).get_witnessed_kills_this_game();
        if (witnessed_kills > 0) {
            total += witnessed_kills;
        }
    }

    return total;
}

MonraceId MonraceList::select_figurine(int max_level) const
{
    while (true) {
        const auto monrace_id = this->pick_id_at_random();
        const auto &monrace = this->get_monrace(monrace_id);
        if (!monrace.is_suitable_for_figurine() || (monrace_id == MonraceId::TSUCHINOKO)) {
            continue;
        }

        const auto check = (max_level < monrace.level) ? (monrace.level - max_level) : 0;
        if ((monrace.rarity > 100) || (randint0(check) > 0)) {
            continue;
        }

        return monrace_id;
    }
}

const LocalizedString &MonraceList::get_name(MonraceId monrace_id) const
{
    return this->get_monrace(monrace_id).name;
}

const std::vector<std::pair<MonraceId, LocalizedString>> &MonraceList::get_normal_monster_names() const
{
    static std::vector<std::pair<MonraceId, LocalizedString>> normal_monster_names;
    if (!normal_monster_names.empty()) {
        return normal_monster_names;
    }

    for (const auto &[id, monrace] : this->monraces | std::views::drop(1)) {
        if (monrace->kind_flags.has_not(MonsterKindType::UNIQUE) && monrace->population_flags.has_not(MonsterPopulationType::NAZGUL)) {
            normal_monster_names.emplace_back(id, monrace->name);
        }
    }

    return normal_monster_names;
}

const std::vector<std::pair<MonraceId, LocalizedString>> &MonraceList::get_unique_monster_names() const
{
    static std::vector<std::pair<MonraceId, LocalizedString>> unique_monster_names;
    if (!unique_monster_names.empty()) {
        return unique_monster_names;
    }

    for (const auto &[id, monrace] : this->monraces | std::views::drop(1)) {
        if (monrace->kind_flags.has(MonsterKindType::UNIQUE) || monrace->population_flags.has(MonsterPopulationType::NAZGUL)) {
            unique_monster_names.emplace_back(id, monrace->name);
        }
    }

    return unique_monster_names;
}

void MonraceList::reset_all_visuals()
{
    MonraceConfigs::get_instance().reset_from_definitions();
}

void MonraceList::add_to_index(MonraceId monrace_id, const std::shared_ptr<MonraceDefinition> &monrace)
{
    const auto index = static_cast<size_t>(enum2i(monrace_id));
    if (index >= this->monraces_by_id.size()) {
        this->monraces_by_id.resize(index + 1);
    }

    this->monraces_by_id[index] = monrace;
}

/*
 * @brief ユニークの死亡処理
 * @param monrace_id 死亡したユニークの種族番号
 */
void MonraceList::kill_unique_monster(MonraceId monrace_id)
{
    MonracePopulations::get_instance().get_population(monrace_id).kill_unique();
    if (this->can_unify_separate(monrace_id)) {
        this->kill_unified_unique(monrace_id);
    }
}
