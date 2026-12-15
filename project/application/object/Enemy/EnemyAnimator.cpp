#include "EnemyAnimator.h"
#include <algorithm>
#include <cmath>

using namespace F9Engine;

namespace {
Vector3 LerpVec3(const Vector3& a, const Vector3& b, float t) {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t
    };
}

EulerTransform LerpTransform(const EulerTransform& current, const EulerTransform& target, float t) {
    return {
        LerpVec3(current.scale, target.scale, t),
        LerpVec3(current.rotate, target.rotate, t),
        LerpVec3(current.translate, target.translate, t)
    };
}
} // namespace

void EnemyAnimator::Reset() {
    const EulerTransform kNeutral = {
        { 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }
    };
    animTimer_ = 0.0f;
    bounceOffsetY_ = 0.0f;
    pitchOffset_ = 0.0f;
    rollOffset_ = 0.0f;
    rightFootAnim_ = kNeutral;
    leftFootAnim_ = kNeutral;
}

void EnemyAnimator::Update(const UpdateContext& ctx) {
    if (!ctx.object) {
        return;
    }

    const EulerTransform kNeutral = {
        { 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }
    };
    EulerTransform targetRightFoot = kNeutral;
    EulerTransform targetLeftFoot = kNeutral;

    float targetBounceY = 0.0f;
    float targetPitchX = 0.0f;
    float targetRollZ = 0.0f;
    float blendSpeed = 16.0f;

    if (ctx.isDead || ctx.isKnockback) {
        // やられ・ノックバック中：足を速くバタバタさせる
        blendSpeed = 24.0f;
        animTimer_ += ctx.deltaTime * 22.0f;
        const float s = std::sin(animTimer_);

        targetRightFoot.translate = { 0.0f, std::abs(s) * 0.10f, -s * 0.22f };
        targetRightFoot.rotate = { s * 0.85f, 0.0f, 0.15f };

        targetLeftFoot.translate = { 0.0f, std::abs(s) * 0.10f, s * 0.22f };
        targetLeftFoot.rotate = { -s * 0.85f, 0.0f, -0.15f };
    } else if (ctx.isHovering) {
        // ホバー敵：空中で足をゆったりぶらぶら揺らす
        blendSpeed = 12.0f;
        animTimer_ += ctx.deltaTime * 5.0f;
        const float s = std::sin(animTimer_);

        targetRightFoot.translate = { 0.0f, -0.04f, -0.06f + s * 0.06f };
        targetRightFoot.rotate = { 0.25f + s * 0.25f, 0.0f, 0.04f };

        targetLeftFoot.translate = { 0.0f, -0.04f, -0.06f - s * 0.06f };
        targetLeftFoot.rotate = { 0.25f - s * 0.25f, 0.0f, -0.04f };
    } else if (!ctx.isGrounded) {
        // バウンド・ジャンプ中：上昇時は足を縮め、落下時は足を広げる
        blendSpeed = 18.0f;
        const float jumpPose = std::clamp(ctx.velocityY * 0.05f, -0.55f, 0.55f);

        targetRightFoot.translate = { 0.03f, 0.08f, -jumpPose * 0.18f };
        targetRightFoot.rotate = { -jumpPose, 0.0f, 0.12f };

        targetLeftFoot.translate = { -0.03f, 0.08f, -jumpPose * 0.18f };
        targetLeftFoot.rotate = { -jumpPose, 0.0f, -0.12f };
    } else if (ctx.isMoving) {
        // 地上歩行・追跡：移動速度に応じた足の交互振り＋体の軽いバウンス・ロール
        const float speedFactor = std::clamp(ctx.moveSpeed / 6.0f, 0.55f, 2.2f);
        animTimer_ += ctx.deltaTime * (9.5f * speedFactor);
        const float s = std::sin(animTimer_);
        const float bounce = std::abs(s);

        const float footSwingZ = 0.26f;
        const float footSwingRotX = 0.72f;
        const float footLiftY = 0.16f;

        targetBounceY = bounce * 0.055f;
        targetRollZ = s * 0.06f;
        targetPitchX = 0.05f * speedFactor;

        targetRightFoot.translate = { 0.0f, (std::max)(0.0f, -s) * footLiftY, -s * footSwingZ };
        targetRightFoot.rotate = { s * footSwingRotX, 0.0f, 0.0f };

        targetLeftFoot.translate = { 0.0f, (std::max)(0.0f, s) * footLiftY, s * footSwingZ };
        targetLeftFoot.rotate = { -s * footSwingRotX, 0.0f, 0.0f };
    } else {
        // 待機中：ニュートラル姿勢へ滑らかに戻る
        blendSpeed = 12.0f;
    }

    const float t = 1.0f - std::exp(-blendSpeed * ctx.deltaTime);
    rightFootAnim_ = LerpTransform(rightFootAnim_, targetRightFoot, t);
    leftFootAnim_ = LerpTransform(leftFootAnim_, targetLeftFoot, t);
    bounceOffsetY_ += (targetBounceY - bounceOffsetY_) * t;
    pitchOffset_ += (targetPitchX - pitchOffset_) * t;
    rollOffset_ += (targetRollZ - rollOffset_) * t;

    ctx.object->SetSubPartTransform("RightFoot", rightFootAnim_);
    ctx.object->SetSubPartTransform("LeftFoot", leftFootAnim_);
}
