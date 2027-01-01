#include "Player.h"
#include "Enemy.h"
#include "GameScene.h"
#include "GpuParticleManager.h"
#include "MathFunction.h"
#include "Object3D.h"
#include "Physics.h"
#include "PlayerBehavior.h"
#include "PlayerCustomizeManager.h"
#include "PlayerState.h"
#include "PrimitiveDrawer.h"
#include "RailMover.h"
#include "RailPath.h"
#include "Scene.h"
#include "collider.h"
#include <algorithm>
#include <cmath>
#include <numbers>

using namespace F9Engine;

void Player::UpdateRailPath() {
  Vector3 railPos = railMover_->GetCurrentPosition();
  Vector3 railDir = railMover_->GetCurrentDirection();

  Vector3 finalPos = {
      railPos.x,
      worldY_ + animator_.GetSquashGroundedOffsetY() + animator_.GetBounceOffsetY(),
      railPos.z};
  finalPos = Add(finalPos, wallPushOffset_);
  object_->SetTranslate(finalPos);

  Enemy *lockedTarget = lockOn_.GetLockedTarget();
  const bool isActionLocked =
      isDashStepActive_ || animator_.IsAttackAnimActive() ||
      isDashAttackActive_ || isKnockback_;
  if (!isActionLocked && lockedTarget && !lockedTarget->IsDead()) {
    Vector3 toTarget = lockedTarget->GetWorldPosition() - finalPos;
    float dot = toTarget.x * railDir.x + toTarget.z * railDir.z;
    int lockDir = (dot >= 0.0f) ? 1 : -1;
    SetFacingDirection(lockDir);
  }

  if (!isKnockback_) {
    float currentFrameAngle = 0.0f;
    if (Length(railDir) > 0.001f) {
      currentFrameAngle = atan2f(railDir.x, railDir.z);
      if (railMover_->GetMoveDirection() ==
          RailMover::MoveDirection::Backward) {
        currentFrameAngle += std::numbers::pi_v<float>;
      }
    }
    currentAngle_ = currentFrameAngle;
  }

  const bool isLookLocked =
      isDashStepActive_ || animator_.IsAttackAnimActive() || isKnockback_;
  animator_.UpdateLookAngles(currentAngle_, finalPos, lockedTarget,
                             isLookLocked, deltaTime_);
  const float displayAngle = animator_.GetDisplayAngle();
  const float bodyYaw = displayAngle + animator_.GetTwistYaw();
  const float lockOnLookPitch = animator_.GetLockOnLookPitch();

  Vector3 displayForward = {std::sin(displayAngle), 0.0f, std::cos(displayAngle)};
  Vector3 visualPos = finalPos + displayForward * animator_.GetForwardOffsetZ();
  object_->SetTranslate(visualPos);
  object_->SetRotate({animator_.GetLeanPitch() + lockOnLookPitch, bodyYaw,
                      animator_.GetRollZ()});
  object_->Update();

  // 右手武器（アームキャノン）モデルの置き換え追従更新
  Vector3 forward = {std::sin(bodyYaw), 0.0f, std::cos(bodyYaw)};
  Vector3 rightVec = {std::cos(bodyYaw), 0.0f, -std::sin(bodyYaw)};
  std::function<Vector3(const Vector3 &)> rotateLocalOffset =
      [&](const Vector3 &local) -> Vector3 {
    return rightVec * local.x + Vector3{0.0f, local.y, 0.0f} + forward * local.z;
  };

  const EulerTransform &rightHandAnim = animator_.GetRightHandAnim();
  const EulerTransform &leftHandAnim = animator_.GetLeftHandAnim();
  const EulerTransform &rightFootAnim = animator_.GetRightFootAnim();
  const EulerTransform &leftFootAnim = animator_.GetLeftFootAnim();

  if (weaponObject_) {
    const MainWeaponSpec &wSpec =
        PlayerCustomizeManager::GetInstance()->GetCurrentMainWeapon();
    Vector3 rightHandPos = object_->GetSubPartWorldPosition("RightHand") +
                           rotateLocalOffset(rightHandAnim.translate);
    const Vector3 &offset =
        IsShootingStance() ? wSpec.handOffsetShooting : wSpec.handOffsetIdle;
    weaponObject_->SetTranslate(rightHandPos + rotateLocalOffset(offset));
    weaponObject_->SetRotate({rightHandAnim.rotate.x + lockOnLookPitch,
                              bodyYaw, rightHandAnim.rotate.z});
    weaponObject_->Update();
  }

  // 両足パーツの置き換え追従更新（カスタム足モデル使用時のみ）
  const LegPartSpec &legSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  if (legSpec.useCustomModel && rightFootArmorObj_ && leftFootArmorObj_) {
    Vector3 rFootPos = object_->GetSubPartWorldPosition("RightFoot") +
                       rotateLocalOffset(rightFootAnim.translate + legSpec.footOffset);
    rightFootArmorObj_->SetTranslate(rFootPos);
    rightFootArmorObj_->SetRotate(
        {rightFootAnim.rotate.x, displayAngle, rightFootAnim.rotate.z});
    rightFootArmorObj_->Update();

    Vector3 lFootPos = object_->GetSubPartWorldPosition("LeftFoot") +
                       rotateLocalOffset(leftFootAnim.translate + legSpec.footOffset);
    leftFootArmorObj_->SetTranslate(lFootPos);
    leftFootArmorObj_->SetRotate(
        {leftFootAnim.rotate.x, displayAngle, leftFootAnim.rotate.z});
    leftFootArmorObj_->Update();
  }

  // 左手・使い捨て武器＆投げ捨てモデルの追従更新
  disposableWeapon_.UpdateVisualTransform(object_.get(), leftHandAnim,
                                          displayAngle, lockOnLookPitch);

  // コライダーの回転（Quaternion）とワールド座標の同期
  if (Collider *col = GetCollider()) {
    col->SetRotation(EulerToQuaternion({0.0f, currentAngle_, 0.0f}));
    col->Update();
  }

  // 攻撃用AABBヒットボックスの回転・有効状態の同期
  if (attackCollider_) {
    attackCollider_->SetRotation(
        EulerToQuaternion({0.0f, currentAngle_, 0.0f}));
    attackCollider_->SetCollide(IsAttackHitboxActive());
    attackCollider_->Update();
  }
}

void Player::CheckGroundCollision() {
  const CollisionRayInfo *floorRay = GetRayInfo("Floor");
  bool hitFloor = floorRay && floorRay->isColide;

  float playerBottomY = worldY_ - config_.collider.heightOffset;

  if (hitFloor) {
    // 急すぎる斜面（崖・壁）は地面として扱わない（登れる傾斜角の制限:
    // cos約49度以上で歩行可能）
    bool isWalkableSlope =
        (floorRay->hitNormal.y >= config_.movement.maxSlopeCos);
    rayHitParam_.groundY = floorRay->crossPoint.y;

    if (isWalkableSlope) {
      const float kGroundEpsilon = 0.05f;

      // 1. 通常の接地（足元が地面付近、またはめり込んでいる場合）
      if (playerBottomY <= rayHitParam_.groundY + kGroundEpsilon &&
          velocity_.y <= 0.0f) {
        isGrounded_ = true;
        isJumping_ = false;
      }
      // 2. 下り坂吸着（Ground Snapping）:
      // 直前に接地しており、現在ジャンプ中でなく、落下初速がない
      // かつ、直前フレームの地面からの高低差が段差制限（maxStepHeight）以内の緩やかなスロープでのみ吸着
      // （プレハブブロックや崖など急激に地面が落ちる場所では吸着させず自然落下に移行）
      else if (isGrounded_ && !isJumping_ && velocity_.y <= 0.0f &&
               (playerBottomY - rayHitParam_.groundY) <=
                   config_.movement.groundSnapDistance &&
               (lastGroundY_ - rayHitParam_.groundY) <=
                   config_.movement.maxStepHeight) {
        isGrounded_ = true;
      } else {
        isGrounded_ = false;
      }
    } else {
      // 急斜面のため歩行接地は不可
      isGrounded_ = false;
    }
  } else {
    isGrounded_ = false;
    rayHitParam_.groundY = -FLT_MAX;
  }

  // ─── 絶対的地面めり込み防止ガード ─────────────────────────
  // 窪みや急斜面、通常地面に関わらず、足元が地面ポリゴンの上面より下に潜っている場合は、
  // 重力落下による床抜けを絶対に防ぐため、即座にポリゴン上面の高さへ押し上げる！
  if (hitFloor && playerBottomY < floorRay->crossPoint.y) {
    worldY_ = floorRay->crossPoint.y + config_.collider.heightOffset;
    if (velocity_.y < 0.0f) {
      velocity_.y = 0.0f;
    }
    isGrounded_ = true;
    isJumping_ = false;
  }
  // めり込み補正・下り坂吸着補正（接地時に地面の高さに合わせる）
  else if (isGrounded_ && hitFloor) {
    worldY_ = rayHitParam_.groundY + config_.collider.heightOffset;
    velocity_.y = 0.0f;
  }

  // 落下死OFF時：セーフティ床で受け止めて接地させる
  // 落下死ON時：GameScene::CheckPlayerFall()（fallLimit_）へ到達させるため強制接地しない
  GameScene *gameScene = GetSceneAs<GameScene>();
  const bool isFallDeathEnabled =
      (gameScene == nullptr) || gameScene->IsFallDeathEnabled();
  if (!isFallDeathEnabled) {
    if (!hitFloor &&
        worldY_ <= rayHitParam_.minY + config_.collider.heightOffset) {
      worldY_ = rayHitParam_.minY + config_.collider.heightOffset;
      velocity_.y = 0.0f;
      isGrounded_ = true;
      isJumping_ = false;
    }
  } else {
    constexpr float kAbsoluteFallGuardY = -200.0f;
    if (!hitFloor && worldY_ < kAbsoluteFallGuardY) {
      worldY_ = kAbsoluteFallGuardY;
      velocity_.y = 0.0f;
    }
  }

  // 接地中の確定地面高さを記録（段差降り・崖落ちの判定に使用）
  if (isGrounded_ && hitFloor) {
    lastGroundY_ = rayHitParam_.groundY;
  }
}

void Player::UpdateGravity() {
  // 落下速度を着地直前判定用に記録
  landingFallSpeed_ = (velocity_.y < 0.0f) ? -velocity_.y : 0.0f;

  // 1.
  // 重力加速度と垂直速度の積分（先に移動してから床判定を行うことで1フレームの地面めり込みを防止）
  isWallSliding_ = false;
  if (!isGrounded_) {
    velocity_.y += (config_.movement.gravity * gravityScale_) * deltaTime_;

    // 壁ずり落ち（Wall Slide）：空中で壁に接触しながら落下中は落下速度を抑える
    // ※奈落へ落下中（直前の接地高さより1.5m以上下）は穴の壁に擦れても発動・エフェクト発生しない
    const bool isFallingIntoAbyss = (worldY_ < lastGroundY_ - 1.5f);
    if (isTouchingWall_ && !isFallingIntoAbyss && gravityScale_ > 0.0f &&
        velocity_.y < -config_.wallJump.wallSlideMaxFallSpeed) {
      velocity_.y = -config_.wallJump.wallSlideMaxFallSpeed;
      isWallSliding_ = true;

      wallSlideEffectTimer_ -= deltaTime_;
      if (wallSlideEffectTimer_ <= 0.0f) {
        wallSlideEffectTimer_ = 0.07f;
        Vector3 wallDirVec = GetDirection() * static_cast<float>(wallContactDir_);
        Vector3 emitPos = GetWorldPosition() +
                          wallDirVec * (config_.collider.modelRadius * 0.85f);
        GpuParticleManager::GetInstance()->Emit("PlayerDash", emitPos,
                                                {0.0f, 1.0f, 0.0f});
      }
    } else {
      wallSlideEffectTimer_ = 0.0f;
    }
  } else if (velocity_.y < 0.0f) {
    velocity_.y = 0.0f;
  }

  worldY_ += velocity_.y * deltaTime_;

  // 2. 地面との当たり判定・めり込み押し上げ・下り坂スナップ
  CheckGroundCollision();

  // 3.
  // 着地（空中から地面に触れた瞬間）を検知してスクワッシュ（縦潰れ）＆着地怯みを発動！
  if (!wasGrounded_ && isGrounded_) {
    const float minFallSpeed = config_.juice.landSquashMinFallSpeed;
    if (landingFallSpeed_ >= minFallSpeed) {
      // 落下速度が大きいほど潰れを強くする（最大1.0）
      const float squashDiv = (std::max)(0.001f, config_.juice.landSquashSpeedDivisor);
      float speedFactor =
          std::clamp((landingFallSpeed_ - minFallSpeed) / squashDiv, 0.35f, 1.0f);
      float squashIntensity =
          -config_.juice.landSquashIntensityMax * speedFactor;
      TriggerSquashStretch(squashIntensity, config_.juice.landSquashDuration);
    }

    // 重量級メカの着地怯み（硬直・ブレーキ・カメラ微振動）
    if (landingFallSpeed_ >= config_.movement.landingStaggerMinFallSpeed) {
      const float staggerDiv = (std::max)(0.001f, config_.juice.landStaggerSpeedDivisor);
      float staggerFactor = std::clamp(
          (landingFallSpeed_ - config_.movement.landingStaggerMinFallSpeed) /
              staggerDiv,
          0.6f, 1.25f);
      landingRecoveryTimer_ =
          config_.movement.landingStaggerDuration * staggerFactor;
      isDashing_ = false;
      if (scene_) {
        scene_->RequestCameraShake(
            config_.juice.landShakeDuration,
            config_.juice.landShakeIntensity * staggerFactor);
      }
    }
  }
  wasGrounded_ = isGrounded_;
}

void Player::InitializeRays() {
  rayList_.clear();

  CollisionRayInfo floorRay;
  floorRay.name = "Floor";
  // 実際のoriginやdiffは毎フレーム更新
  floorRay.ray.diff = {0.0f, -10.0f - rayHitParam_.rayOffset, 0.0f};
  rayList_.push_back(floorRay);

  float wallLength = config_.collider.radius + 0.2f;

  CollisionRayInfo frontRay;
  frontRay.name = "FrontWall";
  frontRay.ray.diff = {0.0f, 0.0f, wallLength};
  rayList_.push_back(frontRay);

  CollisionRayInfo backRay;
  backRay.name = "BackWall";
  backRay.ray.diff = {0.0f, 0.0f, -wallLength};
  rayList_.push_back(backRay);

  CollisionRayInfo leftRay;
  leftRay.name = "LeftWall";
  leftRay.ray.diff = {-wallLength, 0.0f, 0.0f};
  rayList_.push_back(leftRay);

  CollisionRayInfo rightRay;
  rightRay.name = "RightWall";
  rightRay.ray.diff = {wallLength, 0.0f, 0.0f};
  rayList_.push_back(rightRay);
}

const CollisionRayInfo *Player::GetRayInfo(const std::string &name) const {
  for (const CollisionRayInfo &rayInfo : rayList_) {
    if (rayInfo.name == name) {
      return &rayInfo;
    }
  }
  return nullptr;
}

void Player::RayCastUpdate() { UpdateRayCollisions(); }

void Player::UpdateRayCollisions() {
  if (!scene_ || !railMover_)
    return;

  const std::vector<Triangle> &triangles = scene_->GetTriangle();

  // 1フレーム遅れの object_->GetTranslate() ではなく、現在のレール進捗と
  // worldY_ から最新中心座標を取得
  const RailPath *path = railMover_->GetRailPath();
  float currentDist = railMover_->GetCurrentDistance();

  // 壁レイの発射方向は坂道レールでも地面を撃たないよう水平面（XZ平面）に投影
  Vector3 railDir = railMover_->GetCurrentDirection();
  Vector3 horizDir = {railDir.x, 0.0f, railDir.z};
  Vector3 forwardDir = (Length(horizDir) > 0.001f) ? Normalize(horizDir)
                                                   : Vector3{0.0f, 0.0f, 1.0f};
  Vector3 rightDir = Normalize(Cross({0.0f, 1.0f, 0.0f}, forwardDir));

  // ─── Phase 0: 高速移動時の壁スイープ判定（トンネリング防止・3D斜め移動対応） ───
  if (hasPrevSafeDistance_ && path && !triangles.empty()) {
    float moveDelta = currentDist - prevSafeDistance_;
    float deltaY = worldY_ - prevSafeWorldY_;
    if (std::abs(moveDelta) > 0.0001f || std::abs(deltaY) > 0.0001f) {
      Vector3 prevPos = path->GetPosition(path->GetTFromDistance(prevSafeDistance_));
      Vector3 currPos = railMover_->GetCurrentPosition();
      Vector3 moveVec3 = {currPos.x - prevPos.x, deltaY, currPos.z - prevPos.z};
      float moveVecLen = Length(moveVec3);

      if (moveVecLen > 0.0001f) {
        Vector3 sweepDir3 = Multiply(1.0f / moveVecLen, moveVec3);
        float targetWallDist = config_.collider.modelRadius + 0.005f;
        float sweepLen = moveVecLen + targetWallDist;

        float checkOffsets[3] = {
            config_.collider.wallRayHeight,
            config_.collider.wallRayHeight + config_.collider.heightOffset * 0.65f,
            config_.collider.wallRayHeight - config_.collider.heightOffset * 0.65f};
        int checkCount = (!isGrounded_ || isDashAttackActive_) ? 3 : 2;
        float minAllowedRatio = 1.0f;
        bool hasSweepHit = false;

        for (int h = 0; h < checkCount; ++h) {
          Ray sweepRay;
          sweepRay.origin = {prevPos.x, prevSafeWorldY_ + checkOffsets[h],
                             prevPos.z};
          sweepRay.diff = Multiply(sweepLen, sweepDir3);
          std::vector<RaycastHit> sweepHits = Physics::RaycastAll(
              sweepRay, triangles, 1000.0f, CollisionLayer::All);
          for (const RaycastHit &hit : sweepHits) {
            if (hit.triangle.isOneway) {
              continue;
            }
            if (hit.normal.y >= config_.movement.maxSlopeCos) {
              continue;
            }
            if (hit.distance < sweepLen) {
              float allowed3D = (std::max)(0.0f, hit.distance - targetWallDist);
              float ratio = std::clamp(allowed3D / moveVecLen, 0.0f, 1.0f);
              minAllowedRatio = (std::min)(minAllowedRatio, ratio);
              hasSweepHit = true;
            }
            break;
          }
        }

        if (hasSweepHit) {
          float clampedDist = prevSafeDistance_ + moveDelta * minAllowedRatio;
          railMover_->SetProgress(path->GetTFromDistance(clampedDist));
          currentDist = railMover_->GetCurrentDistance();
          if (isDashAttackActive_) {
            worldY_ = prevSafeWorldY_ + deltaY * minAllowedRatio;
          }
        }
      }
    }
  }

  Vector3 railPos = railMover_->GetCurrentPosition();
  Vector3 center = {railPos.x, worldY_, railPos.z};

  float wallLength = 1.5f;

  // ノックバックやスライドも含めた今フレームの実移動方向（静止時は向いている方向）
  int moveDir = (frameMoveDir_ != 0) ? frameMoveDir_ : GetMoveDirection();

  float maxPushBackProgress = 0.0f;

  // ─── Phase 1: 壁レイ（FrontWall / BackWall / LeftWall / RightWall）の判定
  // ───
  for (CollisionRayInfo &rayInfo : rayList_) {
    if (rayInfo.name == "Floor")
      continue;

    rayInfo.isColide = false;
    rayInfo.distance = FLT_MAX;
    rayInfo.crossPoint = {};
    rayInfo.hitNormal = {};
    rayInfo.hitTriangle = {};

    rayInfo.ray.origin = center;
    rayInfo.ray.origin.y = center.y + config_.collider.wallRayHeight;

    if (rayInfo.name == "FrontWall") {
      rayInfo.ray.diff = Multiply(wallLength, forwardDir);
    } else if (rayInfo.name == "BackWall") {
      rayInfo.ray.diff = Multiply(-wallLength, forwardDir);
    } else if (rayInfo.name == "LeftWall") {
      rayInfo.ray.diff = Multiply(-wallLength, rightDir);
    } else if (rayInfo.name == "RightWall") {
      rayInfo.ray.diff = Multiply(wallLength, rightDir);
    }

    if (!triangles.empty()) {
      float checkOffsets[3] = {
          config_.collider.wallRayHeight,
          config_.collider.wallRayHeight + config_.collider.heightOffset * 0.65f,
          config_.collider.wallRayHeight - config_.collider.heightOffset * 0.65f};
      // 前後壁かつ空中/ダッシュ攻撃中は足元・中心・頭付近の3高さでプレハブめり込みを検知
      bool isFrontOrBack =
          (rayInfo.name == "FrontWall" || rayInfo.name == "BackWall");
      int checkCount =
          (isFrontOrBack && (!isGrounded_ || isDashAttackActive_)) ? 3 : 1;

      for (int h = 0; h < checkCount; ++h) {
        Ray multiRay = rayInfo.ray;
        multiRay.origin.y = center.y + checkOffsets[h];
        std::vector<RaycastHit> hits =
            Physics::RaycastAll(multiRay, triangles, 1000.0f,
                                CollisionLayer::All);
        for (const RaycastHit &hit : hits) {
          if (hit.triangle.isOneway) {
            continue; // 壁レイはすり抜け足場を無視
          }
          if (hit.normal.y >= config_.movement.maxSlopeCos) {
            continue; // 歩行可能な緩斜面は壁から除外
          }

          if (hit.distance < rayInfo.distance) {
            rayInfo.distance = hit.distance;
            rayInfo.crossPoint = hit.point;
            rayInfo.hitNormal = hit.normal;
            rayInfo.hitTriangle = hit.triangle;
            rayInfo.isColide = true;
          }
          break;
        }
      }
    }

    float drawLen = config_.collider.modelRadius + 0.05f;
    Vector3 dir = Normalize(rayInfo.ray.diff);
    Vector3 drawEnd = Add(rayInfo.ray.origin, Multiply(drawLen, dir));
    bool isWallNear = rayInfo.isColide && (rayInfo.distance <= drawLen);
    PrimitiveDrawer::GetInstance()->DrawLine(rayInfo.ray.origin, drawEnd,
                                             isWallNear ? Vector4{1, 0, 0, 1}
                                                        : Vector4{0, 1, 0, 1});

    if (rayInfo.isColide) {
      float targetWallDist = config_.collider.modelRadius + 0.005f;
      if (rayInfo.name == "FrontWall" && moveDir >= 0) {
        float penetration = targetWallDist - rayInfo.distance;
        if (penetration > 0.0f) {
          maxPushBackProgress = (std::max)(maxPushBackProgress, penetration);
        }
      } else if (rayInfo.name == "BackWall" && moveDir < 0) {
        float penetration = targetWallDist - rayInfo.distance;
        if (penetration > 0.0f) {
          maxPushBackProgress = (std::min)(maxPushBackProgress, -penetration);
        }
      }

      if (rayInfo.distance <= (config_.collider.modelRadius + 0.05f)) {
        PrimitiveDrawer::GetInstance()->DrawSphere(
            {rayInfo.crossPoint, 0.05f, {}}, {0, 0, 1, 1});
      }
    }
  }

  // ─── Phase 2: 段差ステップアップ（Step-up）判定 ───
  // FrontWallに当たっていても、maxStepHeight
  // 以下の上面があり、かつその上の胸高さに壁がなければ段差として登る
  if (isGrounded_ && !isJumping_ && !triangles.empty() && moveDir != 0) {
    bool isSideWallBlocked = false;
    const CollisionRayInfo *lw = GetRayInfo("LeftWall");
    const CollisionRayInfo *rw = GetRayInfo("RightWall");
    if ((lw && lw->isColide &&
         lw->distance <= (config_.collider.modelRadius + 0.08f)) ||
        (rw && rw->isColide &&
         rw->distance <= (config_.collider.modelRadius + 0.08f))) {
      isSideWallBlocked = true;
    }

    if (!isSideWallBlocked) {
      Vector3 stepForward =
          (moveDir > 0) ? forwardDir : Multiply(-1.0f, forwardDir);
      float stepCheckDist = config_.collider.modelRadius + 0.08f;
      float playerBottomY = worldY_ - config_.collider.heightOffset;

      // 段差より上の高さ（maxStepHeight + 0.25m）に高い壁がないか確認
      Ray upperWallRay;
      upperWallRay.origin = {
          center.x, playerBottomY + config_.movement.maxStepHeight + 0.25f,
          center.z};
      upperWallRay.diff = Multiply(stepCheckDist + 0.05f, stepForward);
      RaycastHit upperWallHit;
      bool hasUpperWall =
          Physics::Raycast(upperWallRay, triangles, &upperWallHit,
                           stepCheckDist + 0.05f, CollisionLayer::All) &&
          !upperWallHit.triangle.isOneway &&
          (upperWallHit.normal.y < config_.movement.maxSlopeCos);

      if (!hasUpperWall) {
        Ray stepRay;
        stepRay.origin = Add(center, Multiply(stepCheckDist, stepForward));
        stepRay.origin.y =
            playerBottomY + config_.movement.maxStepHeight + 0.05f;
        stepRay.diff = {0.0f, -(config_.movement.maxStepHeight + 0.2f), 0.0f};

        RaycastHit stepHit;
        bool hitStep = Physics::Raycast(
            stepRay, triangles, &stepHit, config_.movement.maxStepHeight + 0.2f,
            CollisionLayer::Ground | CollisionLayer::OneWay);
        if (hitStep && stepHit.normal.y >= config_.movement.maxSlopeCos) {
          float stepHeight = stepHit.point.y - playerBottomY;
          if (stepHeight > 0.02f &&
              stepHeight <= config_.movement.maxStepHeight) {
            worldY_ = stepHit.point.y + config_.collider.heightOffset;
            center.y = worldY_;
            maxPushBackProgress = 0.0f; // 段差を登れた場合は壁押し戻しを解除
          }
        }
      }
    }
  }

  // ─── Phase 3:
  // 壁によるレール押し戻しを先に適用（壁の上面をFloorレイが誤検知してワープするのを防ぐ）
  // ───
  if (std::abs(maxPushBackProgress) > 0.0001f) {
    float curDist = railMover_->GetCurrentDistance();
    float targetDist = curDist - maxPushBackProgress;
    if (path) {
      float targetT = path->GetTFromDistance(targetDist);
      railMover_->SetProgress(targetT);
      railPos = railMover_->GetCurrentPosition();
      center = {railPos.x, worldY_, railPos.z};
    }
  }

  prevSafeDistance_ = railMover_->GetCurrentDistance();
  hasPrevSafeDistance_ = true;

  wallPushOffset_ = {0.0f, 0.0f, 0.0f};

  // 壁けり用：空中での壁接触判定（FrontWall / BackWall）
  isTouchingWall_ = false;
  wallContactDir_ = 0;
  if (!isGrounded_) {
    const float wallCheckDist =
        config_.collider.modelRadius + config_.wallJump.wallCheckMargin;
    const CollisionRayInfo *fw = GetRayInfo("FrontWall");
    const CollisionRayInfo *bw = GetRayInfo("BackWall");
    bool hitFront = fw && fw->isColide && fw->distance <= wallCheckDist;
    bool hitBack = bw && bw->isColide && bw->distance <= wallCheckDist;
    if (hitFront && hitBack) {
      wallContactDir_ = (fw->distance <= bw->distance) ? 1 : -1;
      isTouchingWall_ = true;
    } else if (hitFront) {
      wallContactDir_ = 1;
      isTouchingWall_ = true;
    } else if (hitBack) {
      wallContactDir_ = -1;
      isTouchingWall_ = true;
    }
  }

  // ─── Phase 4: 押し戻し後の確定XZ座標で Floor レイを判定 ───
  float playerBottomY = worldY_ - config_.collider.heightOffset;
  float floorOriginOffsetY =
      config_.movement.maxStepHeight +
      0.35f; // 頭上の天井や高い壁の上面を拾わない安全な高さ

  for (CollisionRayInfo &rayInfo : rayList_) {
    if (rayInfo.name != "Floor")
      continue;

    rayInfo.isColide = false;
    rayInfo.distance = FLT_MAX;
    rayInfo.crossPoint = {};
    rayInfo.hitNormal = {};
    rayInfo.hitTriangle = {};

    rayInfo.ray.origin = {center.x, playerBottomY + floorOriginOffsetY,
                          center.z};
    rayInfo.ray.diff = {0.0f, -15.0f, 0.0f};

    if (!triangles.empty()) {
      std::vector<RaycastHit> hits =
          Physics::RaycastAll(rayInfo.ray, triangles, 1000.0f,
                              CollisionLayer::All);
      for (const RaycastHit &hit : hits) {
        if (hit.normal.y <= 0.0f) {
          continue;
        }
        if (hit.triangle.isOneway) {
          if (dropThroughTimer_ > 0.0f || velocity_.y > 0.0f) {
            continue;
          }
          if (playerBottomY < hit.point.y - 0.8f) {
            continue;
          }
        }
        // 足元より maxStepHeight + 0.1m
        // 以上高い面は天井/壁上面として除外（壁上ワープ防止）
        if (hit.point.y >
            playerBottomY + config_.movement.maxStepHeight + 0.10f) {
          continue;
        }

        rayInfo.distance = hit.distance;
        rayInfo.crossPoint = hit.point;
        rayInfo.hitNormal = hit.normal;
        rayInfo.hitTriangle = hit.triangle;
        rayInfo.isColide = true;
        break;
      }
    }

    Vector3 drawEnd = Add(rayInfo.ray.origin, rayInfo.ray.diff);
    PrimitiveDrawer::GetInstance()->DrawLine(
        rayInfo.ray.origin, drawEnd,
        rayInfo.isColide ? Vector4{1, 0, 0, 1} : Vector4{0, 1, 0, 1});
  }

  // 急斜面への前進阻止
  const CollisionRayInfo *floorRayCheck = GetRayInfo("Floor");
  if (floorRayCheck && floorRayCheck->isColide &&
      floorRayCheck->hitNormal.y < config_.movement.maxSlopeCos &&
      floorRayCheck->hitNormal.y > 0.0f) {
    float dotDir = Dot(floorRayCheck->hitNormal, forwardDir) * float(moveDir);
    if (dotDir < -0.05f) {
      float currentDist = railMover_->GetCurrentDistance();
      float push = (moveDir >= 0) ? 0.05f : -0.05f;
      if (const RailPath *path = railMover_->GetRailPath()) {
        railMover_->SetProgress(path->GetTFromDistance(currentDist - push));
      }
    }
  }

  // 地面判定の更新
  const CollisionRayInfo *floorRay = GetRayInfo("Floor");
  if (floorRay) {
    SetRayHit(floorRay->isColide);
    SetRayHitDistance(floorRay->distance);
    SetRayHitPoint(floorRay->crossPoint);
    SetRayHitTriangle(floorRay->hitTriangle);
    SetRayCollisionResult(RayTriangleCollisionResult::FrontFace);
    isCurrentGroundOneway_ =
        (floorRay->isColide && floorRay->hitTriangle.isOneway);
  } else {
    isCurrentGroundOneway_ = false;
  }
}

void Player::MoveTowardWorldY(float targetY, float speed, float dt) {
  float diffY = targetY - worldY_;
  float maxStep = speed * dt;
  float deltaY = (std::abs(diffY) <= maxStep)
                     ? diffY
                     : ((diffY > 0.0f ? 1.0f : -1.0f) * maxStep);

  if (std::abs(deltaY) > 1e-5f && scene_ && railMover_) {
    const std::vector<Triangle> &triangles = scene_->GetTriangle();
    if (!triangles.empty()) {
      Vector3 railPos = railMover_->GetCurrentPosition();
      Ray verticalRay;
      verticalRay.origin = {railPos.x, worldY_, railPos.z};
      float checkDist = config_.collider.heightOffset + std::abs(deltaY) + 0.02f;
      verticalRay.diff = {0.0f, (deltaY > 0.0f ? checkDist : -checkDist), 0.0f};

      std::vector<RaycastHit> hits =
          Physics::RaycastAll(verticalRay, triangles, 1000.0f,
                              CollisionLayer::All);
      for (const RaycastHit &hit : hits) {
        if (hit.triangle.isOneway) {
          continue;
        }
        if (deltaY > 0.0f && hit.normal.y < -0.3f) {
          float maxY = hit.point.y - config_.collider.heightOffset - 0.01f;
          worldY_ = (std::min)(worldY_ + deltaY, maxY);
          return;
        }
        if (deltaY < 0.0f && hit.normal.y > 0.3f) {
          float minY = hit.point.y + config_.collider.heightOffset;
          worldY_ = (std::max)(worldY_ + deltaY, minY);
          return;
        }
      }
    }
  }

  worldY_ += deltaY;
}

void Player::ResolveTrianglePenetration() {
  if (!scene_ || !railMover_) {
    return;
  }
  const std::vector<Triangle> &triangles = scene_->GetTriangle();
  if (triangles.empty()) {
    return;
  }

  Vector3 railDir = railMover_->GetCurrentDirection();
  Vector3 horizDir = {railDir.x, 0.0f, railDir.z};
  Vector3 forwardDir = (Length(horizDir) > 0.001f) ? Normalize(horizDir)
                                                   : Vector3{0.0f, 0.0f, 1.0f};

  // モデル半径の球体でプレハブとのめり込みを反復解消（角や斜め突進対策）
  const float r = (std::max)(0.1f, config_.collider.modelRadius * 0.96f);
  const int kMaxIterations = 3;

  for (int iter = 0; iter < kMaxIterations; ++iter) {
    bool resolvedAny = false;
    Vector3 railPos = railMover_->GetCurrentPosition();
    Vector3 center = {railPos.x, worldY_, railPos.z};

    for (const Triangle &tri : triangles) {
      if (tri.isOneway) {
        continue;
      }

      // 簡易AABBカリングで無関係な三角形を高速スキップ
      float minX = (std::min)({tri.vertices[0].x, tri.vertices[1].x, tri.vertices[2].x});
      float maxX = (std::max)({tri.vertices[0].x, tri.vertices[1].x, tri.vertices[2].x});
      if (center.x + r < minX || center.x - r > maxX) continue;

      float minY = (std::min)({tri.vertices[0].y, tri.vertices[1].y, tri.vertices[2].y});
      float maxY = (std::max)({tri.vertices[0].y, tri.vertices[1].y, tri.vertices[2].y});
      if (center.y + r < minY || center.y - r > maxY) continue;

      float minZ = (std::min)({tri.vertices[0].z, tri.vertices[1].z, tri.vertices[2].z});
      float maxZ = (std::max)({tri.vertices[0].z, tri.vertices[1].z, tri.vertices[2].z});
      if (center.z + r < minZ || center.z - r > maxZ) continue;

      Vector3 closest = Physics::ClosestPointOnTriangle(center, tri);
      Vector3 diff = center - closest;
      float distSq = Dot(diff, diff);
      if (distSq >= r * r) {
        continue;
      }

      Vector3 pushDir = {0.0f, 1.0f, 0.0f};
      float penetration = r;
      if (distSq > 1e-8f) {
        float dist = std::sqrt(distSq);
        pushDir = diff / dist;
        penetration = r - dist;
      } else {
        Vector3 v01 = tri.vertices[1] - tri.vertices[0];
        Vector3 v12 = tri.vertices[2] - tri.vertices[1];
        Vector3 triN = Cross(v01, v12);
        if (Length(triN) > 1e-5f) {
          pushDir = Normalize(triN);
        }
      }

      // 接地中の足元床面との微小な接触は無視（ガタつき防止）
      if (isGrounded_ && pushDir.y >= config_.movement.maxSlopeCos &&
          penetration < 0.03f) {
        continue;
      }

      // 1. 垂直方向（床・天井）の押し出し
      if (std::abs(pushDir.y) > 0.35f) {
        worldY_ += pushDir.y * penetration;
        if (pushDir.y < -0.35f && velocity_.y > 0.0f) {
          velocity_.y = 0.0f;
        }
        center.y = worldY_;
        resolvedAny = true;
      }

      // 2. 水平方向（プレハブ側面・角）のレール方向への押し出し
      Vector3 horizPush = {pushDir.x * penetration, 0.0f, pushDir.z * penetration};
      float railPush = Dot(horizPush, forwardDir);
      if (std::abs(railPush) > 1e-5f) {
        railMover_->Advance(railPush);
        railPos = railMover_->GetCurrentPosition();
        center.x = railPos.x;
        center.z = railPos.z;
        resolvedAny = true;
      }
    }

    if (!resolvedAny) {
      break;
    }
  }
}

void Player::EscapeFromStageBurial() {
  if (!scene_ || !railMover_) {
    return;
  }
  const std::vector<Triangle> &triangles = scene_->GetTriangle();
  if (triangles.empty()) {
    return;
  }

  Vector3 railPos = railMover_->GetCurrentPosition();
  float footProbeY = worldY_ - config_.collider.heightOffset + 0.05f;

  // 足元の少し上から真上へレイを飛ばし、ブロック内部に埋まっているか判定する
  Ray upRay;
  upRay.origin = {railPos.x, footProbeY, railPos.z};
  upRay.diff = {0.0f, 1.0f, 0.0f};

  const float maxEscapeHeight = config_.collider.heightOffset + 2.5f;
  std::vector<RaycastHit> hits =
      Physics::RaycastAll(upRay, triangles, maxEscapeHeight, CollisionLayer::All);
  if (hits.empty()) {
    return;
  }

  std::sort(hits.begin(), hits.end(),
            [](const RaycastHit &a, const RaycastHit &b) {
              return a.distance < b.distance;
            });

  for (const RaycastHit &hit : hits) {
    if (hit.triangle.isOneway) {
      continue;
    }

    // 最初に表側(FrontFace)に当たった場合は通常の天井の下にいるため埋まりではない
    if (hit.faceResult == RayTriangleCollisionResult::FrontFace) {
      break;
    }

    // 裏側(BackFace)に当たり、三角形本来の幾何法線が上向き（床・ブロック上面）なら
    // ブロック内部に埋まっていると確定 → 上面へ自動で押し上げる
    if (hit.faceResult == RayTriangleCollisionResult::BackFace) {
      Vector3 v01 = Subtract(hit.triangle.vertices[1], hit.triangle.vertices[0]);
      Vector3 v12 = Subtract(hit.triangle.vertices[2], hit.triangle.vertices[1]);
      Vector3 crossN = Cross(v01, v12);
      if (Length(crossN) > 1e-5f) {
        Vector3 geoNormal = Normalize(crossN);
        if (geoNormal.y >= config_.movement.maxSlopeCos) {
          worldY_ = hit.point.y + config_.collider.heightOffset;
          if (velocity_.y < 0.0f) {
            velocity_.y = 0.0f;
          }
          isGrounded_ = true;
          isJumping_ = false;
          break;
        }
      }
    }
  }
}
