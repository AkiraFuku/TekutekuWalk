/**
 * @file GaugeMain.cpp
 * @brief クラステンプレート課題（Gauge.h）の単体テスト用 Main
 *
 * ゲームエンジンやDirectX等に依存せず、標準C++20コンパイラで単体ビルド・実行が可能です。
 */

#include <cstdint>
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

#include "../engine/math/Gauge.h"

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    std::cout << std::boolalpha;

    std::cout << "=== 動作確認①：HPゲージ（int32_t） ===\n";
    Gauge<int32_t> hp{100};
    hp.Consume(30);
    std::cout << "HP: " << hp.GetCurrent() << " / " << hp.GetMax()
              << " (" << hp.GetRate() * 100.0f << "%)\n";

    hp.Consume(90);
    std::cout << "Damage -90 -> HP: " << hp.GetCurrent()
              << ", IsEmpty: " << hp.IsEmpty() << "\n";

    hp.Recover(120);
    std::cout << "Heal +120  -> HP: " << hp.GetCurrent()
              << ", IsFull: " << hp.IsFull() << "\n\n";

    std::cout << "=== 動作確認②：スタミナゲージ（float） ===\n";
    Gauge<float> stamina{100.0f};
    stamina.Consume(25.5f);
    std::cout << "Stamina: " << stamina.GetCurrent() << " / " << stamina.GetMax()
              << " (" << stamina.GetRate() * 100.0f << "%)\n";

    stamina.Recover(7.5f);
    std::cout << "Rest +7.5 -> Stamina: " << stamina.GetCurrent()
              << " (" << stamina.GetRate() * 100.0f << "%)\n\n";

    std::cout << "=== 動作確認③：チャレンジ課題 A / B ===\n";
    hp.Consume(30);
    std::cout << "GetPercentage (70/100): " << hp.GetPercentage() << "%\n";

    hp.SetRate(0.5f);
    std::cout << "SetRate(0.5f) -> HP: " << hp.GetCurrent()
              << " (" << hp.GetPercentage() << "%)\n";

    stamina.SetRate(1.5f);
    std::cout << "SetRate(1.5f) clamped -> Stamina: " << stamina.GetCurrent()
              << ", IsFull: " << stamina.IsFull() << "\n";

    stamina.SetRate(-0.2f);
    std::cout << "SetRate(-0.2f) clamped -> Stamina: " << stamina.GetCurrent()
              << ", IsEmpty: " << stamina.IsEmpty() << "\n";

    return 0;
}
