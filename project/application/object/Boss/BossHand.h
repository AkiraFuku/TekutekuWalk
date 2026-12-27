#pragma once
#include "Enemy.h"
#include "Vector3.h"
#include "Vector4.h"

class Boss;

/// <summary>
/// ボスの右手・左手パーツ（Enemy継承によりロックオン・攻撃判定・被弾リアクションを共有）
/// フェーズ1では円形ステージ上に静止配置し、当たり判定と被弾リアクションのみ提供する
/// </summary>
class BossHand : public Enemy {
public:
    enum class HandSide {
        Left,
        Right
    };

    BossHand();
    ~BossHand() override;

    /// <summary>
    /// ボス手パーツの初期化（静止位置・サイズ・コライダー半径を設定）
    /// </summary>
    void InitializeHand(Boss* owner, HandSide side, const F9Engine::Vector3& worldPos, float radius);

    void Update() override;
    void Draw() override;
    void OnCollision(GameObject* other) override;

    HandSide GetSide() const { return side_; }
    Boss* GetOwner() const { return owner_; }
    bool IsStunned() const { return isStunned_; }

private:
    void TriggerHitFeedback(int popupValue);

    Boss* owner_ = nullptr;
    HandSide side_ = HandSide::Left;
    F9Engine::Vector3 anchorPosition_ = { 0.0f, 1.5f, 0.0f };
    F9Engine::Vector4 baseColor_ = { 0.85f, 0.28f, 0.24f, 1.0f };
    float hitFlashTimer_ = 0.0f;
    bool isStunned_ = false;
};
