/*!
 * @file monrace-populations.h
 * @brief モンスター種族の現在の存在数と所在階の一覧
 */

#pragma once

#include "system/monrace/monrace-population.h"
#include "util/abstract-flat-map-wrapper.h"

enum class MonraceId : short;
namespace test {
class MonraceListTestAccess;
class FixedMapMonraceTestAccess;
}

class MonracePopulations : public util::AbstractFlatMapWrapper<MonraceId, MonracePopulation> {
public:
    MonracePopulations(const MonracePopulations &) = delete;
    MonracePopulations &operator=(const MonracePopulations &) = delete;
    MonracePopulations(MonracePopulations &&) = delete;
    MonracePopulations &operator=(MonracePopulations &&) = delete;
    ~MonracePopulations() override;

    static MonracePopulations &get_instance();
    void initialize();
    void ensure(MonraceId monrace_id);
    const MonracePopulation &get_population(MonraceId monrace_id) const;
    MonracePopulation &get_population(MonraceId monrace_id);
    void reset_current_numbers();

private:
    friend class test::MonraceListTestAccess;
    friend class test::FixedMapMonraceTestAccess;

    MonracePopulations() = default;

    static MonracePopulations instance;
    Container populations;

    void validate(MonraceId monrace_id) const;

    // 上書きした非const版が、基底の const 版を隠さないようにする。
    using AbstractFlatMapWrapper<MonraceId, MonracePopulation>::get_inner_container;
    Container &get_inner_container() override
    {
        return this->populations;
    }
};
