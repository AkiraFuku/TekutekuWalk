#pragma once
#include <cmath>
#include <concepts>
#include <cstdint>

#include "GameMath.h"

namespace F9Engine {


/// <summary>
/// 数値型（整数型または浮動小数点数型）のみを許可するコンセプト
/// </summary>
template <typename T>
concept Number = std::integral<T> || std::floating_point<T>;

/// <summary>
/// HP やスタミナなど、現在値と最大値を一括管理する汎用ゲージクラステンプレート
/// </summary>
template <Number T>
class Gauge {
public:
    /// <summary>
    /// 最大値を指定して初期化する（現在値＝最大値）
    /// </summary>
    explicit Gauge(T maxVal)
        : current_(maxVal > static_cast<T>(0) ? maxVal : static_cast<T>(0)),
          max_(maxVal > static_cast<T>(0) ? maxVal : static_cast<T>(0)) {}

    /// <summary>
    /// 指定量を消費する（下限 0 で止まる）
    /// </summary>
    void Consume(T amount) {
        current_ = Clamp(current_ - amount, static_cast<T>(0), max_);
    }

    /// <summary>
    /// 指定量を回復する（上限 max_ で止まる）
    /// </summary>
    void Recover(T amount) {
        current_ = Clamp(current_ + amount, static_cast<T>(0), max_);
    }

    /// <summary>
    /// 現在の割合を 0.0f ～ 1.0f で返す
    /// </summary>
    float GetRate() const {
        if (max_ <= static_cast<T>(0)) {
            return 0.0f;
        }
        return static_cast<float>(current_) / static_cast<float>(max_);
    }

    /// <summary>
    /// ゲージが満タンかどうかを返す
    /// </summary>
    bool IsFull() const {
        return current_ >= max_;
    }

    /// <summary>
    /// ゲージが空（0以下）かどうかを返す
    /// </summary>
    bool IsEmpty() const {
        return current_ <= static_cast<T>(0);
    }

    /// <summary>
    /// 現在値を返す
    /// </summary>
    T GetCurrent() const {
        return current_;
    }

    /// <summary>
    /// 最大値を返す
    /// </summary>
    T GetMax() const {
        return max_;
    }

    /// <summary>
    /// チャレンジ課題A：現在の割合を 0 ～ 100 の整数パーセントで返す
    /// </summary>
    int32_t GetPercentage() const {
        return static_cast<int32_t>(std::lround(GetRate() * 100.0f));
    }

    /// <summary>
    /// チャレンジ課題B：指定割合（0.0f ～ 1.0f）で現在値を直接更新する
    /// </summary>
    void SetRate(float rate) {
        float clamped = Clamp(rate, 0.0f, 1.0f);
        if constexpr (std::integral<T>) {
            current_ = static_cast<T>(std::lround(static_cast<float>(max_) * clamped));
        } else {
            current_ = static_cast<T>(static_cast<float>(max_) * clamped);
        }
    }

private:
    T current_;
    T max_;
};

} // namespace F9Engine
