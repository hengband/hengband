/*!
 * @file terrain-service.h
 * @brief 地形の表示シンボルの明暗を作る
 * @details サービスクラスはステートレスなので、メソッドはすべて static である。
 */

#pragma once

#include "system/terrain/terrain-definition.h"

class TerrainService {
public:
    TerrainService() = delete;

    static void apply_lighting(TerrainSymbols &symbols);
};
