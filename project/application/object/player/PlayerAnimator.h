#pragma once
#include "Object3d.h"
#include "PlayerConfig.h"
#include "Transform.h"
#include "Vector3.h"

class Enemy;

/// <summary>
/// プレイヤーのスクワッシュ＆ストレッチ・手足サブパーツアニメーション・視線追従補間を担当するコンポーネント
/// </summary>
class PlayerAnimator {
public:
  struct SubPartUpdateContext {
    F9Engine::Object3d *object = nullptr;
    const PlayerConfig::AttackAction *attackConfig = nullptr;
    float deltaTime = 0.0f;
    bool isGrounded = true;
    bool isWalking = false;
    bool isDashing = false;
    bool isIdle = true;
    bool isDashStepActive = false;
    bool isShootingStance = false;
    float shootRecoilTimer = 0.0f;
    bool hasDisposableWeapon = false;
    float disposableRecoilTimer = 0.0f;
    float discardAnimTimer = 0.0f;
    float acquireAnimTimer = 0.0f;
  };

  void TriggerSquashStretch(float intensityY, float duration);
  void UpdateSquashStretch(F9Engine::Object3d *object, bool isGrounded,
                           float velocityY, float heightOffset,
                           float deltaTime);

  void StartAttackAnimation();
  void StopAttackAnimation() { isAttackAnimActive_ = false; }
  bool IsAttackAnimActive() const { return isAttackAnimActive_; }
  float GetAttackAnimTimer() const { return attackAnimTimer_; }

  void UpdateSubPartAnimation(const SubPartUpdateContext &ctx);

  void UpdateLookAngles(float currentAngle, const F9Engine::Vector3 &finalPos,
                        const Enemy *lockedTarget, bool isActionLocked,
                        float deltaTime);

  float GetSquashGroundedOffsetY() const { return squashGroundedOffsetY_; }
  float GetBounceOffsetY() const { return animBounceOffsetY_; }
  float GetLeanPitch() const { return animLeanPitch_; }
  float GetRollZ() const { return animRollZ_; }
  float GetTwistYaw() const { return animTwistYaw_; }
  float GetForwardOffsetZ() const { return animForwardOffsetZ_; }
  float GetDisplayAngle() const { return displayAngle_; }
  float GetLockOnLookPitch() const { return lockOnLookPitch_; }

  const F9Engine::EulerTransform &GetRightHandAnim() const { return rightHandAnim_; }
  const F9Engine::EulerTransform &GetLeftHandAnim() const { return leftHandAnim_; }
  const F9Engine::EulerTransform &GetRightFootAnim() const { return rightFootAnim_; }
  const F9Engine::EulerTransform &GetLeftFootAnim() const { return leftFootAnim_; }

  static void BindDefaultSubParts(F9Engine::Object3d *obj);
  static void ApplySubPartWalkAnimation(F9Engine::Object3d *obj,
                                        const F9Engine::Vector3 &basePos,
                                        const F9Engine::Vector3 &baseRotate,
                                        float &animTimer, float deltaTime,
                                        bool isDashing, bool isIdle = false);
  static void ApplySubPartDownPose(F9Engine::Object3d *obj);

private:
  struct SquashStretchState {
    float timer = 0.0f;
    float duration = 0.0f;
    float intensityY = 0.0f;
    bool isActive = false;
  };

  SquashStretchState squashStretch_;
  F9Engine::Vector3 baseScale_ = {1.0f, 1.0f, 1.0f};
  float squashGroundedOffsetY_ = 0.0f;

  float walkAnimTimer_ = 0.0f;
  float idleAnimTimer_ = 0.0f;
  float animBounceOffsetY_ = 0.0f;
  float animLeanPitch_ = 0.0f;
  float animRollZ_ = 0.0f;
  float animTwistYaw_ = 0.0f;
  float animForwardOffsetZ_ = 0.0f;
  float animScaleOffsetY_ = 0.0f;

  float displayAngle_ = 0.0f;
  float lockOnLookPitch_ = 0.0f;
  bool isDisplayAngleInitialized_ = false;

  bool isAttackAnimActive_ = false;
  float attackAnimTimer_ = 0.0f;

  F9Engine::EulerTransform rightHandAnim_ = {
      {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
  F9Engine::EulerTransform leftHandAnim_ = {
      {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
  F9Engine::EulerTransform rightFootAnim_ = {
      {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
  F9Engine::EulerTransform leftFootAnim_ = {
      {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
};
