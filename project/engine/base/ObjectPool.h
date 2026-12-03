#pragma once
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace F9Engine {


/// <summary>
/// オブジェクトを事前確保して貸出・返却（再利用）を行う汎用オブジェクトプール
/// </summary>
template <typename T>
class ObjectPool {
public:
    explicit ObjectPool(size_t initialCapacity = 0) {
        Reserve(initialCapacity);
    }

    /// <summary>
    /// 指定数まで事前にスロットを確保する
    /// </summary>
    void Reserve(size_t count) {
        slots_.reserve(count);
        while (slots_.size() < count) {
            slots_.push_back(Slot{std::make_unique<T>(), false});
        }
    }

    /// <summary>
    /// 未使用のスロットを1つ貸し出す（空きがなければ新規生成して拡張する）
    /// </summary>
    T* Acquire() {
        for (auto& slot : slots_) {
            if (!slot.active) {
                slot.active = true;
                return slot.object.get();
            }
        }
        slots_.push_back(Slot{std::make_unique<T>(), true});
        return slots_.back().object.get();
    }

    /// <summary>
    /// 使い終わったオブジェクトをプールへ返却する
    /// </summary>
    void Release(const T* obj) {
        for (auto& slot : slots_) {
            if (slot.object.get() == obj) {
                slot.active = false;
                return;
            }
        }
    }

    /// <summary>
    /// 条件を満たすアクティブなオブジェクトを一括返却する
    /// </summary>
    template <typename Predicate>
    void ReleaseIf(Predicate&& pred) {
        for (auto& slot : slots_) {
            if (slot.active && pred(*slot.object)) {
                slot.active = false;
            }
        }
    }

    /// <summary>
    /// アクティブな全オブジェクトに対して処理を実行する
    /// </summary>
    template <typename Func>
    void ForEachActive(Func&& func) {
        for (auto& slot : slots_) {
            if (slot.active) {
                func(*slot.object);
            }
        }
    }

    /// <summary>
    /// アクティブな全オブジェクトに対して読み取り専用処理を実行する
    /// </summary>
    template <typename Func>
    void ForEachActive(Func&& func) const {
        for (const auto& slot : slots_) {
            if (slot.active) {
                func(*slot.object);
            }
        }
    }

    /// <summary>
    /// 全スロットを非アクティブに戻す
    /// </summary>
    void ReleaseAll() {
        for (auto& slot : slots_) {
            slot.active = false;
        }
    }

    /// <summary>
    /// 現在貸出中のオブジェクト数を返す
    /// </summary>
    size_t GetActiveCount() const {
        size_t count = 0;
        for (const auto& slot : slots_) {
            if (slot.active) {
                ++count;
            }
        }
        return count;
    }

    /// <summary>
    /// 確保済みの総スロット数を返す
    /// </summary>
    size_t GetCapacity() const {
        return slots_.size();
    }

private:
    struct Slot {
        std::unique_ptr<T> object;
        bool active = false;
    };

    std::vector<Slot> slots_;
};

} // namespace F9Engine
