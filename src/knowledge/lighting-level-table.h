/*!
 * @file lighting-level-table.h
 * @brief 照明状態の表示名
 */

#pragma once

#include "system/terrain/terrain-definition.h"
#include <flat_map>

extern const std::flat_map<FeatureLighting, concptr> lighting_level_str;
