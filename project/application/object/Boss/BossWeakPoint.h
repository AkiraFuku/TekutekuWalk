#pragma once
#include "Enemy.h"
#include "Vector3.h"
#include "Vector4.h"

class Boss;

/// <summary>
/// ボス本体の弱点パーツ（Enemy継承によりロックオン・ロケットパンチ3Dホーミング・近接判定を共有）
/// 布カバーがめくれている間（isExposed_ == true）のみロックオン・被弾が可能
/// </summary>
class BossWeakPoint : public Enemy {
public:
    BossWeakPoint();
    ~BossWeakPoint() override;

    void InitializeWeakPoint(Boss* owner, const F9Engine::Vector3& initPos, float radius);

    void Update() override;
    void Draw() override;
    void OnCollision(GameObject* other) override;

    // カバーがめくれて露出している間のみロックオン可能（露出中は最優先で狙いやすくする）
    bool IsLockable() const override {
        return isExposed_ && !IsDead();
    }
    float GetLockOnScoreMultiplier() const override {
        return 0.30f;
    }
    // 弱点に触れてもプレイヤーはダメージを受けない
    bool CanDamagePlayer() const override {
        return false;
    }

    void SetAnchorPosition(const F9Engine::Vector3& worldPos) { anchorPosition_ = worldPos; }
    void SetExposed(bool exposed);
    bool IsExposed() const { return isExposed_; }
    void SetVisible(bool visible);

private:
    Boss* owner_ = nullptr;
    F9Engine::Vector3 anchorPosition_ = { 0.0f, 3.2f, 3.2f };
    bool isExposed_ = false;
    bool isVisible_ = true;
    float pulseTimer_ = 0.0f;
    float hitFlashTimer_ = 0.0f;
    float hitCooldownTimer_ = 0.0f;
};
