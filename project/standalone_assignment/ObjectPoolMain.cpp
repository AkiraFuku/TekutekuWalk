/**
 * @file ObjectPoolMain.cpp
 * @brief 汎用オブジェクトプール（ObjectPool.h）の単体テスト用 Main
 */

#include <cstdint>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

#include "../engine/base/ObjectPool.h"

struct Bullet {
    int32_t id = 0;
    float x = 0.0f;
    bool active = false;
};

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    ObjectPool<Bullet> pool(3);
    std::cout << "Initial capacity: " << pool.GetCapacity()
              << ", active: " << pool.GetActiveCount() << "\n";

    Bullet* b1 = pool.Acquire();
    b1->id = 1;
    b1->x = 10.0f;
    b1->active = true;

    Bullet* b2 = pool.Acquire();
    b2->id = 2;
    b2->x = 20.0f;
    b2->active = false; // 寿命切れを模擬

    std::cout << "After Acquire x2 -> active: " << pool.GetActiveCount() << "\n";

    pool.ReleaseIf([](const Bullet& b) { return !b.active; });
    std::cout << "After ReleaseIf -> active: " << pool.GetActiveCount() << "\n";

    pool.ForEachActive([](Bullet& b) {
        std::cout << "Active Bullet id=" << b.id << ", x=" << b.x << "\n";
    });

    Bullet* b3 = pool.Acquire();
    std::cout << "Reused slot same address as b2: " << std::boolalpha << (b3 == b2)
              << ", capacity: " << pool.GetCapacity() << "\n";

    return 0;
}
