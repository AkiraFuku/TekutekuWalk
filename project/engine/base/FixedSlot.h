#pragma once
#include <cassert>
#include <cstddef>
#include <cstdint>

namespace F9Engine {

/// <summary>
/// 型 T と上限数 N をコンパイル時に指定して固定枠でデータを管理するクラステンプレート
/// </summary>
template <typename T, std::size_t N>
class FixedSlot {
public:
    /// <summary>
    /// 先頭から未使用の空き枠を探して要素を格納し、その枠番号を返す（満杯なら -1）
    /// </summary>
    std::int32_t Add(const T& item) {
        for (std::size_t index = 0; index < N; ++index) {
            if (!used_[index]) {
                slots_[index] = item;
                used_[index] = true;
                return static_cast<std::int32_t>(index);
            }
        }
        return -1; // 空き枠なし
    }

    /// <summary>
    /// 指定した枠を未使用状態に戻し、次の Add で再利用できるようにする
    /// </summary>
    void Remove(std::size_t index) {
        if (index < N) {
            used_[index] = false;
        }
    }

    /// <summary>
    /// 指定した番号が範囲内かつ使用中なら true を返す
    /// </summary>
    bool IsUsed(std::size_t index) const {
        return index < N && used_[index];
    }

    /// <summary>
    /// 指定した枠のデータへの const 参照を返す
    /// </summary>
    const T& Get(std::size_t index) const {
        assert(index < N && "FixedSlot::Get index out of range");
        return slots_[index];
    }

    /// <summary>
    /// 指定した枠のデータへの参照を返す
    /// </summary>
    T& Get(std::size_t index) {
        assert(index < N && "FixedSlot::Get index out of range");
        return slots_[index];
    }

    /// <summary>
    /// 枠の上限数 N を返す
    /// </summary>
    std::size_t GetCapacity() const {
        return N;
    }

    /// <summary>
    /// 自力実装課題：現在使用中（used_[index] が true）の枠数を数えて返す
    /// </summary>
    std::size_t GetUsedCount() const {
        std::size_t count = 0;
        for (std::size_t index = 0; index < N; ++index) {
            if (used_[index]) {
                ++count;
            }
        }
        return count;
    }

    /// <summary>
    /// 自力実装課題：すべての枠が使用中なら true を返す
    /// </summary>
    bool IsFull() const {
        return GetUsedCount() == N;
    }

private:
    T slots_[N]{};
    bool used_[N]{};
};

} // namespace F9Engine
