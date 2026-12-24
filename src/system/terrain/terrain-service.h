/*!
 * @file terrain-service.h
 * @brief 地形定義と表示設定の明暗を、それぞれのリポジトリ経由で作る
 * @details サービスクラスはステートレスなので、メソッドはすべて static である。
 */

#pragma once

class TerrainService {
public:
    TerrainService() = delete;

    static void apply_defined_lighting(short terrain_id);
    static void apply_configured_lighting(short terrain_id);
};
