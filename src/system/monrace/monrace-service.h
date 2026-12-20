/*!
 * @file monrace-service.h
 * @brief モンスター種族定義とプレイ中の記録を組み合わせる
 */

#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <tl/optional.hpp>
#include <vector>

enum class MonraceId : short;
class MonraceDefinition;
class MonraceService {
public:
    MonraceService() = delete;

    static std::vector<MonraceId> search(const std::function<bool(const MonraceDefinition &)> &filter, bool is_known_only = false);
    static std::vector<MonraceId> search_by_name(std::string_view name, bool is_known_only = false);
    static std::vector<MonraceId> search_by_symbol(char symbol, bool is_known_only);
    static tl::optional<std::string> probe_lore(MonraceId monrace_id);
    static bool is_details_known(MonraceId monrace_id);
    static bool is_blow_damage_known(MonraceId monrace_id, int blow_index);
    static void make_lore_treasure(MonraceId monrace_id, int num_item, int num_gold);
};
