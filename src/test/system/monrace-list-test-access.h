/*!
 * @file monrace-list-test-access.h
 * @brief テスト中にモンスター種族一覧、表示シンボル、存在数を退避して戻す
 */

#pragma once

#include "system/monrace/monrace-configs.h"
#include "system/monrace/monrace-list.h"
#include "system/monrace/monrace-populations.h"
#include "test/definitions-reader/scoped-reader-state.h"

namespace test {
/*!
 * @brief テスト中の種族一覧、表示シンボル、存在数を、構築前の状態へ戻す
 */
class MonraceListTestAccess {
public:
    MonraceListTestAccess()
        : monraces(MonraceList::get_instance())
        , monrace_configs(MonraceConfigs::get_instance())
        , monrace_populations(MonracePopulations::get_instance())
        , reader_state()
    {
        this->monraces.monraces.swap(this->saved_monraces);
        this->monraces.monraces_by_id.swap(this->saved_monraces_by_id);
        this->monrace_configs.configs.swap(this->saved_configs);
        this->monrace_populations.populations.swap(this->saved_populations);
    }

    MonraceListTestAccess(const MonraceListTestAccess &) = delete;
    MonraceListTestAccess &operator=(const MonraceListTestAccess &) = delete;

    ~MonraceListTestAccess()
    {
        this->monraces.monraces.swap(this->saved_monraces);
        this->monraces.monraces_by_id.swap(this->saved_monraces_by_id);
        this->monrace_configs.configs.swap(this->saved_configs);
        this->monrace_populations.populations.swap(this->saved_populations);
    }

private:
    MonraceList &monraces;
    MonraceList::Container saved_monraces;
    decltype(MonraceList::monraces_by_id) saved_monraces_by_id;
    MonraceConfigs &monrace_configs;
    MonraceConfigs::Container saved_configs;
    MonracePopulations &monrace_populations;
    MonracePopulations::Container saved_populations;
    ScopedReaderState reader_state;
};
}
