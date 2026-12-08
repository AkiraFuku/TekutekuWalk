/**
 * @file FixedSlotSpawnerMain.cpp
 * @brief 非型テンプレート引数（FixedSlot.h）とメンバ関数テンプレート（StageSpawner.h）の単体テスト用 Main
 *
 * ゲームエンジンやDirectX等に依存せず、標準C++20コンパイラで単体ビルド・実行が可能です。
 */

#include <cstdint>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

#include "../engine/base/FixedSlot.h"
#include "../engine/base/StageSpawner.h"

using namespace F9Engine;

struct Item {
    std::string name{"Potion"};
    std::int32_t heal = 50;
};

struct Enemy {
    std::int32_t hp = 100;
};

struct Bullet {
    float x = 0.0f;
    float y = 0.0f;
};

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    std::cout << std::boolalpha;

    // チェック①：型と容量
    std::cout << "=== チェック①：型と容量 ===\n";
    FixedSlot<std::int32_t, 4> capItemSlot{};
    FixedSlot<float, 8> capBulletSlot{};
    std::cout << "itemSlot Capacity: " << capItemSlot.GetCapacity() << "\n";
    std::cout << "bulletSlot Capacity: " << capBulletSlot.GetCapacity() << "\n\n";

    // チェック②：枠の追加と再利用
    std::cout << "=== チェック②：枠の追加と再利用 ===\n";
    FixedSlot<std::int32_t, 3> reuseSlot{};
    reuseSlot.Add(10);
    reuseSlot.Add(20);
    reuseSlot.Add(30);
    std::cout << "Full Add Result: " << reuseSlot.Add(99) << "\n";
    reuseSlot.Remove(1);
    std::cout << "Reused Slot Index: " << reuseSlot.Add(40) << "\n";
    for (std::size_t i = 0; i < reuseSlot.GetCapacity(); ++i) {
        if (reuseSlot.IsUsed(i)) {
            std::cout << "[" << i << "] " << reuseSlot.Get(i);
            if (i + 1 < reuseSlot.GetCapacity()) {
                std::cout << ", ";
            }
        }
    }
    std::cout << "\n\n";

    // チェック③：関数の型指定
    std::cout << "=== チェック③：関数の型指定 ===\n";
    StageSpawner spawner{};
    Enemy e = spawner.CreateDefault<Enemy>();
    Bullet b = spawner.CreateDefault<Bullet>();
    std::cout << "Enemy HP: " << e.hp << "\n";
    std::cout << "Total: " << spawner.GetTotalSpawned() << "\n\n";

    // 演習確認①：基本機能
    std::cout << "=== 演習確認①：基本機能 ===\n";
    FixedSlot<Item, 4> itemSlot{};
    std::cout << itemSlot.Add(Item{"Potion", 50}) << "\n";
    std::cout << itemSlot.Add(Item{"Key", 0}) << "\n";
    itemSlot.Remove(0);
    std::cout << itemSlot.Add(Item{"Bomb", 100}) << "\n";
    std::cout << itemSlot.Get(0).heal << ", " << b.x << "\n";
    std::cout << "Spawned: " << spawner.GetTotalSpawned() << "\n\n";

    // ステップ2（自力実装課題）：GetUsedCount / IsFull / SpawnInto
    std::cout << "=== ステップ2：自力実装課題 ===\n";
    StageSpawner stageSpawner{};
    FixedSlot<Item, 4> itemPool{};
    FixedSlot<Bullet, 4> bulletPool{};

    std::cout << "SpawnInto item[0]: " << stageSpawner.SpawnInto(itemPool) << "\n";
    std::cout << "SpawnInto item[1]: " << stageSpawner.SpawnInto(itemPool) << "\n";
    std::cout << "itemPool Used: " << itemPool.GetUsedCount() << " / " << itemPool.GetCapacity()
              << ", IsFull: " << itemPool.IsFull() << "\n";

    for (int i = 0; i < 4; ++i) {
        stageSpawner.SpawnInto(bulletPool);
    }
    std::cout << "bulletPool Used: " << bulletPool.GetUsedCount() << " / " << bulletPool.GetCapacity()
              << ", IsFull: " << bulletPool.IsFull() << "\n";
    std::cout << "Total Spawned: " << stageSpawner.GetTotalSpawned() << "\n";

    return 0;
}
