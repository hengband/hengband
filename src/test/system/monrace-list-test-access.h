/*!
 * @file monrace-list-test-access.h
 * @brief テスト中にモンスター種族一覧と表示シンボルを退避して戻す
 */

#pragma once

#include "system/monrace/monrace-configs.h"
#include "system/monrace/monrace-list.h"
#include "test/definitions-reader/scoped-reader-state.h"

namespace test {
/*!
 * @brief テスト中の種族一覧と表示シンボルを、構築前の状態へ戻す
 */
class MonraceListTestAccess {
public:
    MonraceListTestAccess()
        : monraces(MonraceList::get_instance())
        , monrace_configs(MonraceConfigs::get_instance())
        , reader_state()
    {
        this->monraces.monraces.swap(this->saved_monraces);
        this->monraces.monraces_by_id.swap(this->saved_monraces_by_id);
        this->monrace_configs.configs.swap(this->saved_configs);
    }

    MonraceListTestAccess(const MonraceListTestAccess &) = delete;
    MonraceListTestAccess &operator=(const MonraceListTestAccess &) = delete;

    ~MonraceListTestAccess()
    {
        this->monraces.monraces.swap(this->saved_monraces);
        this->monraces.monraces_by_id.swap(this->saved_monraces_by_id);
        this->monrace_configs.configs.swap(this->saved_configs);
    }

private:
    MonraceList &monraces;
    MonraceList::Container saved_monraces;
    decltype(MonraceList::monraces_by_id) saved_monraces_by_id;
    MonraceConfigs &monrace_configs;
    MonraceConfigs::Container saved_configs;
    ScopedReaderState reader_state;
};
}
