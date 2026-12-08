#pragma once
#include <cstddef>
#include <cstdint>

#include "FixedSlot.h"

namespace F9Engine {

/// <summary>
/// 1つの管理インスタンスからメンバ関数テンプレートで任意の型を生成し、総生成数を記録するスポナークラス
/// </summary>
class StageSpawner {
public:
    /// <summary>
    /// 指定した型 T のデフォルト初期化値を生成し、総生成数を加算する
    /// </summary>
    template <typename T>
    T CreateDefault() {
        ++totalSpawned_;
        return T{};
    }

    /// <summary>
    /// ステージ全体の総生成数を返す
    /// </summary>
    std::int32_t GetTotalSpawned() const {
        return totalSpawned_;
    }

    /// <summary>
    /// 総生成数カウンタをリセットする
    /// </summary>
    void ResetCount() {
        totalSpawned_ = 0;
    }

    /// <summary>
    /// 自力実装課題：CreateDefault<T>() で生成した値を slot.Add(...) に登録し、その枠番号を返す
    /// </summary>
    template <typename T, std::size_t N>
    std::int32_t SpawnInto(FixedSlot<T, N>& slot) {
        T value = CreateDefault<T>();
        return slot.Add(value);
    }

private:
    std::int32_t totalSpawned_ = 0;
};

} // namespace F9Engine
