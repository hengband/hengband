/*!
 * @file monrace-configs.h
 * @brief プレイヤーが変えたモンスター種族の表示シンボル一覧
 */

#pragma once

#include "system/monrace/monrace-config.h"
#include "util/abstract-flat-map-wrapper.h"

enum class MonraceId : short;
namespace test {
class FixedMapMonraceTestAccess;
class MonraceListTestAccess;
}

class MonraceConfigs : public util::AbstractFlatMapWrapper<MonraceId, MonraceConfig> {
public:
    MonraceConfigs(const MonraceConfigs &) = delete;
    MonraceConfigs &operator=(const MonraceConfigs &) = delete;
    MonraceConfigs(MonraceConfigs &&) = delete;
    MonraceConfigs &operator=(MonraceConfigs &&) = delete;
    ~MonraceConfigs() override;

    static MonraceConfigs &get_instance();
    void initialize();
    void ensure(MonraceId monrace_id);
    const MonraceConfig &get_config(MonraceId monrace_id) const;
    MonraceConfig &get_config(MonraceId monrace_id);
    const DisplaySymbol &get_symbol(MonraceId monrace_id) const;
    DisplaySymbol &get_symbol(MonraceId monrace_id);
    void reset_from_definitions();

private:
    friend class test::FixedMapMonraceTestAccess;
    friend class test::MonraceListTestAccess;

    MonraceConfigs() = default;

    static MonraceConfigs instance;
    Container configs;

    void validate(MonraceId monrace_id) const;

    // 上書きした非const版が、基底の const 版を隠さないようにする。
    using AbstractFlatMapWrapper<MonraceId, MonraceConfig>::get_inner_container;
    Container &get_inner_container() override
    {
        return this->configs;
    }
};
