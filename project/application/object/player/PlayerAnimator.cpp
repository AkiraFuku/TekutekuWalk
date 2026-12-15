#include "PlayerAnimator.h"
#include "Enemy.h"
#include "PlayerCustomizeManager.h"
#include <algorithm>
#include <cmath>
#include <numbers>

using namespace F9Engine;

namespace {
Vector3 LerpVec3(const Vector3 &a, const Vector3 &b, float t) {
  return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
          a.z + (b.z - a.z) * t};
}

EulerTransform LerpSubPartTransform(const EulerTransform &current,
                                    const EulerTransform &target, float t) {
  return {LerpVec3(current.scale, target.scale, t),
          LerpVec3(current.rotate, target.rotate, t),
          LerpVec3(current.translate, target.translate, t)};
}
} // namespace

void PlayerAnimator::TriggerSquashStretch(float intensityY, float duration) {
  squashStretch_.intensityY = intensityY;
  squashStretch_.duration = duration;
  squashStretch_.timer = 0.0f;
  squashStretch_.isActive = true;
}

void PlayerAnimator::UpdateSquashStretch(Object3d *object, bool isGrounded,
                                         float velocityY, float heightOffset,
                                         float deltaTime) {
  if (!object) {
    return;
  }

  float currentOffsetY = 0.0f;

  if (squashStretch_.isActive && squashStretch_.duration > 0.0f) {
    squashStretch_.timer += deltaTime;
    float progress = squashStretch_.timer / squashStretch_.duration;

    if (progress >= 1.0f) {
      squashStretch_.isActive = false;
      currentOffsetY = 0.0f;
    } else if (squashStretch_.intensityY < 0.0f) {
      if (progress < 0.22f) {
        float t = progress / 0.22f;
        currentOffsetY = squashStretch_.intensityY *
                         std::sin(t * std::numbers::pi_v<float> * 0.5f);
      } else {
        float t = (progress - 0.22f) / 0.78f;
        float easeOut = (1.0f - t) * (1.0f - t);
        currentOffsetY = squashStretch_.intensityY * easeOut;
      }
    } else {
      float damp = expf(-4.2f * progress);
      float wave = cosf(progress * std::numbers::pi_v<float> * 2.5f) * damp;
      currentOffsetY = squashStretch_.intensityY * wave;
    }
  } else if (!isGrounded && velocityY < -6.0f) {
    float fallFactor = std::clamp((-velocityY - 6.0f) / 15.0f, 0.0f, 1.0f);
    currentOffsetY = 0.10f * fallFactor;
  }

  currentOffsetY += animScaleOffsetY_;

  float targetScaleY = (std::max)(1.0f + currentOffsetY, 0.35f);
  float targetScaleXZ = (currentOffsetY < 0.0f)
                            ? (1.0f - currentOffsetY * 0.18f)
                            : sqrtf(1.0f / targetScaleY);

  Vector3 finalScale = {baseScale_.x * targetScaleXZ,
                        baseScale_.y * targetScaleY,
                        baseScale_.z * targetScaleXZ};
  object->SetScale(finalScale);

  if (isGrounded && currentOffsetY < 0.0f) {
    squashGroundedOffsetY_ = (finalScale.y - baseScale_.y) * heightOffset;
  } else {
    squashGroundedOffsetY_ = 0.0f;
  }
}

void PlayerAnimator::StartAttackAnimation() {
  isAttackAnimActive_ = true;
  attackAnimTimer_ = 0.0f;
}

void PlayerAnimator::UpdateSubPartAnimation(const SubPartUpdateContext &ctx) {
  if (!ctx.object || !ctx.attackConfig) {
    return;
  }

  const EulerTransform kNeutral = {
      {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
  EulerTransform targetRightHand = kNeutral;
  EulerTransform targetLeftHand = kNeutral;
  EulerTransform targetRightFoot = kNeutral;
  EulerTransform targetLeftFoot = kNeutral;

  float targetBounceY = 0.0f;
  float targetLeanPitch = 0.0f;
  float targetRollZ = 0.0f;
  float targetScaleY = 0.0f;

  if (ctx.isDashStepActive) {
    targetLeanPitch = 0.22f;
    targetRightHand.translate = {0.04f, 0.05f, -0.22f};
    targetRightHand.rotate = {0.85f, 0.0f, -0.15f};
    targetLeftHand.translate = {-0.04f, 0.05f, -0.22f};
    targetLeftHand.rotate = {0.85f, 0.0f, 0.15f};
    targetRightFoot.translate = {0.0f, 0.04f, -0.18f};
    targetRightFoot.rotate = {0.65f, 0.0f, 0.0f};
    targetLeftFoot.translate = {0.0f, 0.06f, 0.18f};
    targetLeftFoot.rotate = {-0.65f, 0.0f, 0.0f};
  } else if (ctx.isGrounded && (ctx.isWalking || ctx.isDashing)) {
    const bool dashing = ctx.isDashing;
    const float freq = dashing ? 16.0f : 10.5f;
    const float handSwingZ = dashing ? 0.24f : 0.16f;
    const float handSwingRotX = dashing ? 0.78f : 0.52f;
    const float footSwingZ = dashing ? 0.22f : 0.15f;
    const float footSwingRotX = dashing ? 0.72f : 0.50f;
    const float footLiftY = dashing ? 0.08f : 0.05f;

    walkAnimTimer_ += ctx.deltaTime * freq;
    const float s = std::sin(walkAnimTimer_);
    const float bounce = std::abs(s);

    targetBounceY = bounce * (dashing ? 0.08f : 0.045f);
    targetLeanPitch = dashing ? 0.16f : 0.07f;
    targetRollZ = s * 0.035f;
    targetScaleY = (bounce - 0.5f) * 0.06f;

    targetRightHand.translate = {0.02f, bounce * 0.025f, s * handSwingZ};
    targetRightHand.rotate = {-s * handSwingRotX, 0.0f, -0.10f};

    targetLeftHand.translate = {-0.02f, bounce * 0.025f, -s * handSwingZ};
    targetLeftHand.rotate = {s * handSwingRotX, 0.0f, 0.10f};

    targetRightFoot.translate = {0.0f, (std::max)(0.0f, -s) * footLiftY,
                                 -s * footSwingZ};
    targetRightFoot.rotate = {s * footSwingRotX, 0.0f, 0.0f};

    targetLeftFoot.translate = {0.0f, (std::max)(0.0f, s) * footLiftY,
                                s * footSwingZ};
    targetLeftFoot.rotate = {-s * footSwingRotX, 0.0f, 0.0f};
  } else if (ctx.isGrounded && ctx.isIdle && !isAttackAnimActive_ &&
             !ctx.isShootingStance) {
    idleAnimTimer_ += ctx.deltaTime * 2.8f;
    float breath = std::sin(idleAnimTimer_);
    targetBounceY = breath * 0.012f;
    targetScaleY = breath * 0.02f;

    targetRightHand.translate = {0.0f, breath * 0.02f, 0.02f};
    targetRightHand.rotate = {0.08f, 0.0f, -0.08f};
    targetLeftHand.translate = {0.0f, breath * 0.02f, -0.02f};
    targetLeftHand.rotate = {-0.08f, 0.0f, 0.08f};
  } else if (!ctx.isGrounded) {
    targetRightHand.translate = {0.04f, 0.08f, -0.05f};
    targetRightHand.rotate = {0.25f, 0.0f, -0.20f};
    targetLeftHand.translate = {-0.04f, 0.08f, 0.05f};
    targetLeftHand.rotate = {-0.25f, 0.0f, 0.20f};
    targetRightFoot.translate = {0.0f, 0.03f, -0.08f};
    targetRightFoot.rotate = {0.25f, 0.0f, 0.0f};
    targetLeftFoot.translate = {0.0f, 0.05f, 0.08f};
    targetLeftFoot.rotate = {-0.25f, 0.0f, 0.0f};
  } else {
    walkAnimTimer_ = 0.0f;
  }

  float leftArmBlendSpeed = 16.0f;
  float rightArmBlendSpeed = 16.0f;
  const bool shooting = ctx.isShootingStance;

  if (isAttackAnimActive_) {
    leftArmBlendSpeed = 35.0f;
    if (!shooting) {
      rightArmBlendSpeed = 30.0f;
    }
    attackAnimTimer_ += ctx.deltaTime;

    const PlayerConfig::AttackAction &atk = *ctx.attackConfig;
    const float windupEnd = atk.windupDuration;
    const float strikeEnd = windupEnd + atk.rushDuration;

    const Vector3 kWindupLeftTrans = {-0.05f, 0.04f, -0.22f};
    const Vector3 kWindupLeftRot = {0.65f, 0.0f, 0.15f};
    const Vector3 kWindupRightTrans = {0.0f, 0.02f, 0.12f};
    const Vector3 kWindupRightRot = {-0.35f, 0.0f, 0.0f};

    const Vector3 kStrikeLeftTrans = {0.06f, 0.04f, 0.48f};
    const Vector3 kStrikeLeftRot = {-1.35f, 0.0f, -0.10f};
    const Vector3 kStrikeLeftScale = {1.12f, 1.12f, 1.25f};
    const Vector3 kStrikeRightTrans = {0.04f, -0.02f, -0.18f};
    const Vector3 kStrikeRightRot = {0.55f, 0.0f, 0.0f};

    if (attackAnimTimer_ < windupEnd) {
      float p = std::clamp(attackAnimTimer_ / (std::max)(windupEnd, 0.001f),
                           0.0f, 1.0f);
      targetLeftHand.translate =
          LerpVec3(kNeutral.translate, kWindupLeftTrans, p);
      targetLeftHand.rotate = LerpVec3(kNeutral.rotate, kWindupLeftRot, p);
      if (!shooting) {
        targetRightHand.translate =
            LerpVec3(kNeutral.translate, kWindupRightTrans, p);
        targetRightHand.rotate = LerpVec3(kNeutral.rotate, kWindupRightRot, p);
      }
    } else if (attackAnimTimer_ < strikeEnd) {
      float p = std::clamp(
          (attackAnimTimer_ - windupEnd) / (std::max)(atk.rushDuration, 0.001f),
          0.0f, 1.0f);
      float punch =
          1.0f - std::pow(1.0f - std::clamp(p * 2.2f, 0.0f, 1.0f), 3.0f);
      targetLeftHand.translate =
          LerpVec3(kWindupLeftTrans, kStrikeLeftTrans, punch);
      targetLeftHand.rotate = LerpVec3(kWindupLeftRot, kStrikeLeftRot, punch);
      targetLeftHand.scale = LerpVec3(kNeutral.scale, kStrikeLeftScale, punch);
      if (!shooting) {
        targetRightHand.translate =
            LerpVec3(kWindupRightTrans, kStrikeRightTrans, punch);
        targetRightHand.rotate =
            LerpVec3(kWindupRightRot, kStrikeRightRot, punch);
      }
    } else {
      float p = std::clamp((attackAnimTimer_ - strikeEnd) /
                               (std::max)(atk.recoveryDuration, 0.001f),
                           0.0f, 1.0f);
      targetLeftHand.translate =
          LerpVec3(kStrikeLeftTrans, kNeutral.translate, p);
      targetLeftHand.rotate = LerpVec3(kStrikeLeftRot, kNeutral.rotate, p);
      targetLeftHand.scale = LerpVec3(kStrikeLeftScale, kNeutral.scale, p);
      if (!shooting) {
        targetRightHand.translate =
            LerpVec3(kStrikeRightTrans, kNeutral.translate, p);
        targetRightHand.rotate = LerpVec3(kStrikeRightRot, kNeutral.rotate, p);
      }
    }

    if (ctx.isGrounded && ctx.isIdle) {
      targetRightFoot.translate = {0.04f, 0.0f, 0.12f};
      targetRightFoot.rotate = {-0.25f, 0.0f, 0.0f};
      targetLeftFoot.translate = {-0.04f, 0.0f, -0.10f};
      targetLeftFoot.rotate = {0.25f, 0.0f, 0.0f};
    }
  }

  if (shooting) {
    rightArmBlendSpeed = 35.0f;
    float recoil = std::clamp(ctx.shootRecoilTimer / 0.08f, 0.0f, 1.0f);
    targetRightHand.translate = {0.0f, 0.01f, 0.22f - 0.09f * recoil};
    targetRightHand.rotate = {-0.06f * recoil, 0.0f, 0.0f};
  }

  if (!isAttackAnimActive_) {
    if (ctx.discardAnimTimer > 0.0f) {
      leftArmBlendSpeed = 30.0f;
      float p = 1.0f - std::clamp(ctx.discardAnimTimer / 0.28f, 0.0f, 1.0f);
      targetLeftHand.translate = {-0.08f - 0.08f * p, 0.06f + 0.14f * p,
                                  0.14f - 0.34f * p};
      targetLeftHand.rotate = {-0.9f + 1.85f * p, 0.0f, -0.35f - 0.55f * p};
    } else if (ctx.hasDisposableWeapon) {
      bool firingDisp = (ctx.disposableRecoilTimer > 0.0f);
      leftArmBlendSpeed = firingDisp ? 35.0f : 18.0f;
      float recoil = std::clamp(ctx.disposableRecoilTimer / 0.08f, 0.0f, 1.0f);
      targetLeftHand.translate = {0.04f, 0.05f + 0.02f * recoil,
                                  0.20f - 0.07f * recoil};
      targetLeftHand.rotate = {-1.25f - 0.25f * recoil, 0.0f, 0.0f};
    }
  }

  const float bodyT = 1.0f - std::exp(-14.0f * ctx.deltaTime);
  animBounceOffsetY_ += (targetBounceY - animBounceOffsetY_) * bodyT;
  animLeanPitch_ += (targetLeanPitch - animLeanPitch_) * bodyT;
  animRollZ_ += (targetRollZ - animRollZ_) * bodyT;
  animScaleOffsetY_ += (targetScaleY - animScaleOffsetY_) * bodyT;

  const float rightArmT = 1.0f - std::exp(-rightArmBlendSpeed * ctx.deltaTime);
  const float leftArmT = 1.0f - std::exp(-leftArmBlendSpeed * ctx.deltaTime);
  const float footT = 1.0f - std::exp(-16.0f * ctx.deltaTime);

  rightHandAnim_ =
      LerpSubPartTransform(rightHandAnim_, targetRightHand, rightArmT);
  leftHandAnim_ = LerpSubPartTransform(leftHandAnim_, targetLeftHand, leftArmT);
  rightFootAnim_ = LerpSubPartTransform(rightFootAnim_, targetRightFoot, footT);
  leftFootAnim_ = LerpSubPartTransform(leftFootAnim_, targetLeftFoot, footT);

  const LegPartSpec &legSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  EulerTransform hiddenRightHand = rightHandAnim_;
  hiddenRightHand.scale = {0.0f, 0.0f, 0.0f};
  EulerTransform appliedRightFoot = rightFootAnim_;
  EulerTransform appliedLeftFoot = leftFootAnim_;
  if (legSpec.useCustomModel) {
    appliedRightFoot.scale = {0.0f, 0.0f, 0.0f};
    appliedLeftFoot.scale = {0.0f, 0.0f, 0.0f};
  }

  ctx.object->SetSubPartTransform("RightHand", hiddenRightHand);
  ctx.object->SetSubPartTransform("LeftHand", leftHandAnim_);
  ctx.object->SetSubPartTransform("RightFoot", appliedRightFoot);
  ctx.object->SetSubPartTransform("LeftFoot", appliedLeftFoot);
}

void PlayerAnimator::UpdateLookAngles(float currentAngle,
                                      const Vector3 &finalPos,
                                      const Enemy *lockedTarget,
                                      bool isActionLocked, float deltaTime) {
  if (!isDisplayAngleInitialized_) {
    displayAngle_ = currentAngle;
    isDisplayAngleInitialized_ = true;
  }

  float targetYaw = currentAngle;
  float targetPitch = 0.0f;
  if (!isActionLocked && lockedTarget && !lockedTarget->IsDead()) {
    Vector3 toTarget = lockedTarget->GetWorldPosition() - finalPos;
    float horizDist =
        std::sqrt(toTarget.x * toTarget.x + toTarget.z * toTarget.z);
    if (horizDist > 0.001f) {
      targetYaw = std::atan2(toTarget.x, toTarget.z);
      targetPitch =
          std::clamp(std::atan2(-toTarget.y, horizDist) * 0.5f, -0.35f, 0.35f);
    }
  }

  const float twoPi = 2.0f * std::numbers::pi_v<float>;
  float angleDiff = std::fmod(targetYaw - displayAngle_, twoPi);
  if (angleDiff > std::numbers::pi_v<float>) {
    angleDiff -= twoPi;
  } else if (angleDiff < -std::numbers::pi_v<float>) {
    angleDiff += twoPi;
  }
  const float lookT = 1.0f - std::exp(-14.0f * deltaTime);
  displayAngle_ += angleDiff * lookT;
  lockOnLookPitch_ += (targetPitch - lockOnLookPitch_) * lookT;
}

void PlayerAnimator::BindDefaultSubParts(Object3d *obj) {
  if (!obj) {
    return;
  }
  obj->AutoDetectSubParts();
  obj->BindSubPartByNearestPos("RightHand", {0.505f, -0.162f, -0.024f});
  obj->BindSubPartByNearestPos("LeftHand", {-0.505f, -0.162f, -0.024f});
  obj->BindSubPartByNearestPos("RightFoot", {0.175f, -0.351f, 0.0f});
  obj->BindSubPartByNearestPos("LeftFoot", {-0.175f, -0.351f, 0.0f});
  obj->ResetSubParts();
}

void PlayerAnimator::ApplySubPartWalkAnimation(Object3d *obj,
                                               const Vector3 &basePos,
                                               const Vector3 &baseRotate,
                                               float &animTimer,
                                               float deltaTime, bool isDashing,
                                               bool isIdle) {
  if (!obj) {
    return;
  }

  const EulerTransform kNeutral = {
      {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
  EulerTransform rightHand = kNeutral;
  EulerTransform leftHand = kNeutral;
  EulerTransform rightFoot = kNeutral;
  EulerTransform leftFoot = kNeutral;

  if (isIdle) {
    animTimer += deltaTime * 2.8f;
    float breath = std::sin(animTimer);
    obj->SetTranslate({basePos.x, basePos.y + breath * 0.015f, basePos.z});
    obj->SetRotate(baseRotate);
    obj->SetScale({1.0f - breath * 0.015f, 1.0f + breath * 0.02f,
                   1.0f - breath * 0.015f});

    rightHand.translate = {0.0f, breath * 0.02f, 0.02f};
    leftHand.translate = {0.0f, breath * 0.02f, -0.02f};
    rightHand.rotate = {0.08f, 0.0f, -0.08f};
    leftHand.rotate = {-0.08f, 0.0f, 0.08f};
  } else {
    const float freq = isDashing ? 16.0f : 10.5f;
    const float handSwingZ = isDashing ? 0.24f : 0.16f;
    const float handSwingRotX = isDashing ? 0.78f : 0.52f;
    const float footSwingZ = isDashing ? 0.22f : 0.15f;
    const float footSwingRotX = isDashing ? 0.72f : 0.50f;
    const float footLiftY = isDashing ? 0.08f : 0.05f;

    animTimer += deltaTime * freq;
    const float s = std::sin(animTimer);
    const float bounce = std::abs(s);

    const float bounceHeight = isDashing ? 0.10f : 0.06f;
    const float leanPitch = isDashing ? 0.18f : 0.08f;
    const float stretchY = 1.0f + (bounce - 0.5f) * 0.08f;
    const float squashXZ = 1.0f - (bounce - 0.5f) * 0.04f;

    obj->SetTranslate(
        {basePos.x, basePos.y + bounce * bounceHeight, basePos.z});
    obj->SetRotate(
        {baseRotate.x + leanPitch, baseRotate.y, baseRotate.z + s * 0.04f});
    obj->SetScale({squashXZ, stretchY, squashXZ});

    rightHand.translate = {0.02f, bounce * 0.025f, s * handSwingZ};
    rightHand.rotate = {-s * handSwingRotX, 0.0f, -0.10f};

    leftHand.translate = {-0.02f, bounce * 0.025f, -s * handSwingZ};
    leftHand.rotate = {s * handSwingRotX, 0.0f, 0.10f};

    rightFoot.translate = {0.0f, (std::max)(0.0f, -s) * footLiftY,
                           -s * footSwingZ};
    rightFoot.rotate = {s * footSwingRotX, 0.0f, 0.0f};

    leftFoot.translate = {0.0f, (std::max)(0.0f, s) * footLiftY,
                          s * footSwingZ};
    leftFoot.rotate = {-s * footSwingRotX, 0.0f, 0.0f};
  }

  obj->SetSubPartTransform("RightHand", rightHand);
  obj->SetSubPartTransform("LeftHand", leftHand);
  obj->SetSubPartTransform("RightFoot", rightFoot);
  obj->SetSubPartTransform("LeftFoot", leftFoot);
}

void PlayerAnimator::ApplySubPartDownPose(Object3d *obj) {
  if (!obj) {
    return;
  }

  EulerTransform rightHand = {
      {1.0f, 1.0f, 1.0f}, {0.35f, 0.0f, -0.20f}, {0.0f, -0.06f, 0.04f}};
  EulerTransform leftHand = {
      {1.0f, 1.0f, 1.0f}, {0.35f, 0.0f, 0.20f}, {0.0f, -0.06f, 0.04f}};
  EulerTransform rightFoot = {
      {1.0f, 1.0f, 1.0f}, {-0.25f, 0.0f, 0.0f}, {0.03f, 0.02f, -0.10f}};
  EulerTransform leftFoot = {
      {1.0f, 1.0f, 1.0f}, {0.20f, 0.0f, 0.0f}, {-0.03f, 0.02f, 0.08f}};

  obj->SetSubPartTransform("RightHand", rightHand);
  obj->SetSubPartTransform("LeftHand", leftHand);
  obj->SetSubPartTransform("RightFoot", rightFoot);
  obj->SetSubPartTransform("LeftFoot", leftFoot);
}
