#pragma once
#include "Object3d.h"
#include "Transform.h"
#include "Vector3.h"

/// <summary>
/// 敵キャラクターの足サブパーツアニメーション（コンピュートシェーダー駆動）および本体の揺れを担当するコンポーネント
/// </summary>
class EnemyAnimator {
public:
    struct UpdateContext {
        F9Engine::Object3d* object = nullptr;
        float deltaTime = 0.0f;
        bool isGrounded = true;
        bool isMoving = false;
        bool isHovering = false;
        bool isKnockback = false;
        bool isDead = false;
        float moveSpeed = 6.0f;
        float velocityY = 0.0f;
    };

    void Update(const UpdateContext& ctx);
    void Reset();

    float GetBounceOffsetY() const { return bounceOffsetY_; }
    float GetPitchOffset() const { return pitchOffset_; }
    float GetRollOffset() const { return rollOffset_; }

    const F9Engine::EulerTransform& GetRightFootAnim() const { return rightFootAnim_; }
    const F9Engine::EulerTransform& GetLeftFootAnim() const { return leftFootAnim_; }

private:
    float animTimer_ = 0.0f;
    float bounceOffsetY_ = 0.0f;
    float pitchOffset_ = 0.0f;
    float rollOffset_ = 0.0f;

    F9Engine::EulerTransform rightFootAnim_ = {
        { 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }
    };
    F9Engine::EulerTransform leftFootAnim_ = {
        { 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }
    };
};
