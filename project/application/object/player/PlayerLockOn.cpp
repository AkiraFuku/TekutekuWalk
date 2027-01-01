#include "PlayerLockOn.h"
#include "Camera.h"
#include "Enemy.h"
#include "GameScene.h"
#include "WinApp.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <numbers>

using namespace F9Engine;

void PlayerLockOn::Initialize() {
  for (int i = 0; i < 4; ++i) {
    lockOnCursorBrackets_[i] = std::make_unique<Sprite>();
    lockOnCursorBrackets_[i]->Initialize("resources/textures/common/white.png");
    lockOnCursorBrackets_[i]->SetAnchorPoint({0.5f, 0.5f});
    lockOnCursorBrackets_[i]->SetSize({18.0f, 3.5f});
    lockOnCursorBrackets_[i]->SetColor({0.2f, 0.95f, 1.0f, 0.95f});
  }

  for (int i = 0; i < 4; ++i) {
    lockOnMouseParts_[i] = std::make_unique<Sprite>();
    lockOnMouseParts_[i]->Initialize("resources/textures/common/white.png");
    lockOnMouseParts_[i]->SetAnchorPoint({0.5f, 0.5f});
  }
}

bool PlayerLockOn::IsWorldPosInCamera(const Camera *camera,
                                      const Vector3 &worldPos,
                                      float ndcMargin) const {
  if (!camera) {
    return false;
  }
  const Matrix4x4 &mat = camera->GetViewProtectionMatrix();
  float x = worldPos.x * mat.m[0][0] + worldPos.y * mat.m[1][0] +
            worldPos.z * mat.m[2][0] + mat.m[3][0];
  float y = worldPos.x * mat.m[0][1] + worldPos.y * mat.m[1][1] +
            worldPos.z * mat.m[2][1] + mat.m[3][1];
  float w = worldPos.x * mat.m[0][3] + worldPos.y * mat.m[1][3] +
            worldPos.z * mat.m[2][3] + mat.m[3][3];
  if (w <= 0.001f) {
    return false;
  }
  float ndcX = x / w;
  float ndcY = y / w;
  return (std::abs(ndcX) <= ndcMargin) && (std::abs(ndcY) <= ndcMargin);
}

void PlayerLockOn::ToggleManual(bool isDashAttackActive) {
  isManualLockOnEnabled_ = !isManualLockOnEnabled_;
  if (!isManualLockOnEnabled_ && autoLockOnTimer_ <= 0.0f &&
      !isDashAttackActive) {
    lockedTarget_ = nullptr;
  }
}

void PlayerLockOn::Cancel() {
  lockedTarget_ = nullptr;
  autoLockOnTimer_ = 0.0f;
  isManualLockOnEnabled_ = false;
}

void PlayerLockOn::TriggerAuto(float duration) {
  autoLockOnTimer_ = (std::max)(autoLockOnTimer_, duration);
}

void PlayerLockOn::UpdateTarget(GameScene *gameScene, const Camera *camera,
                                const PlayerConfig::LockOn &config,
                                const Vector3 &playerPos,
                                const Vector3 &railDirection, int moveDirection,
                                bool isAlive, bool isDashAttackActive,
                                bool isLockOnRushing, float deltaTime) {
  if (autoLockOnTimer_ > 0.0f) {
    autoLockOnTimer_ = (std::max)(0.0f, autoLockOnTimer_ - deltaTime);
  }

  if (isLockOnRushing && lockedTarget_ &&
      (lockedTarget_->IsDead() || !lockedTarget_->IsLockable())) {
    lockedTarget_ = nullptr;
  }

  if (lockedTarget_ &&
      (lockedTarget_->IsDead() || !lockedTarget_->IsLockable())) {
    lockedTarget_ = nullptr;
    isManualLockOnEnabled_ = false;
  }

  if (isDashAttackActive && lockedTarget_) {
    return;
  }

  if (!IsActive(isDashAttackActive, isLockOnRushing)) {
    lockedTarget_ = nullptr;
    return;
  }

  Enemy *prevTarget = lockedTarget_;
  lockedTarget_ = nullptr;

  if (!gameScene || !isAlive || !camera) {
    return;
  }

  Vector3 facing = railDirection * static_cast<float>(moveDirection);
  float fLen = std::sqrt(facing.x * facing.x + facing.y * facing.y +
                         facing.z * facing.z);
  if (fLen > 1e-4f) {
    facing = facing / fLen;
  } else {
    facing = {0.0f, 0.0f, 1.0f};
  }

  const float maxRangeSq = config.maxRange * config.maxRange;
  float bestScore = FLT_MAX;

  for (const std::unique_ptr<Enemy> &enemyPtr : gameScene->GetEnemies()) {
    Enemy *enemy = enemyPtr.get();
    if (!enemy || enemy->IsDead() || !enemy->IsLockable()) {
      continue;
    }

    Vector3 enemyPos = enemy->GetWorldPosition();
    if (!IsWorldPosInCamera(camera, enemyPos, config.cameraNdcMargin)) {
      continue;
    }

    Vector3 diff = enemyPos - playerPos;
    float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
    if (distSq > maxRangeSq) {
      continue;
    }

    float dist = std::sqrt(distSq);
    float dot = 0.0f;
    if (dist > 1e-4f) {
      dot = (diff.x * facing.x + diff.y * facing.y + diff.z * facing.z) / dist;
    }

    float score = dist * (dot >= 0.0f ? 0.85f : 1.45f) * enemy->GetLockOnScoreMultiplier();
    if (score < bestScore) {
      bestScore = score;
      lockedTarget_ = enemy;
    }
  }

  if (lockedTarget_ && lockedTarget_ != prevTarget) {
    lockOnAcquireAnimTimer_ = 0.22f;
  }
}

void PlayerLockOn::UpdateCursor(const Camera *camera,
                                const PlayerConfig::LockOn &config,
                                bool isAlive, bool isDashing,
                                bool isDashAttackActive, float deltaTime) {
  isLockOnTargetVisible_ = false;
  isLockOnMouseIconVisible_ = false;
  if (!lockedTarget_ || lockedTarget_->IsDead() || !camera || !isAlive) {
    return;
  }

  Vector3 targetPos = lockedTarget_->GetWorldPosition();
  const Matrix4x4 &mat = camera->GetViewProtectionMatrix();
  float x = targetPos.x * mat.m[0][0] + targetPos.y * mat.m[1][0] +
            targetPos.z * mat.m[2][0] + mat.m[3][0];
  float y = targetPos.x * mat.m[0][1] + targetPos.y * mat.m[1][1] +
            targetPos.z * mat.m[2][1] + mat.m[3][1];
  float w = targetPos.x * mat.m[0][3] + targetPos.y * mat.m[1][3] +
            targetPos.z * mat.m[2][3] + mat.m[3][3];

  if (w <= 0.001f) {
    return;
  }

  float ndcX = x / w;
  float ndcY = y / w;
  float sx = (ndcX + 1.0f) * 0.5f * static_cast<float>(WinApp::kClientWidth);
  float sy = (1.0f - ndcY) * 0.5f * static_cast<float>(WinApp::kClientHeight);

  isLockOnTargetVisible_ = true;

  lockOnPulseTimer_ += deltaTime;
  if (lockOnAcquireAnimTimer_ > 0.0f) {
    lockOnAcquireAnimTimer_ =
        (std::max)(0.0f, lockOnAcquireAnimTimer_ - deltaTime);
  }

  float acquireRatio = lockOnAcquireAnimTimer_ / 0.22f;
  float acquireScale = 1.0f + acquireRatio * 1.4f;
  float pulse = 1.0f + 0.12f * std::sin(lockOnPulseTimer_ * 8.0f);
  float radius = config.cursorBaseSize * 0.5f * acquireScale * pulse;
  float baseRot = lockOnPulseTimer_ * 2.2f + acquireRatio * 1.8f;

  Vector4 cursorColor = (isDashing || isDashAttackActive)
                            ? Vector4{1.0f, 0.35f, 0.12f, 0.98f}
                            : Vector4{0.2f, 0.95f, 1.0f, 0.92f};
  float barLength = (isDashing || isDashAttackActive) ? 22.0f : 18.0f;

  const float halfPi = std::numbers::pi_v<float> * 0.5f;
  for (int i = 0; i < 4; ++i) {
    if (!lockOnCursorBrackets_[i]) {
      continue;
    }
    float angle = baseRot + static_cast<float>(i) * halfPi;
    float bx = sx + std::cos(angle) * radius;
    float by = sy + std::sin(angle) * radius;
    lockOnCursorBrackets_[i]->SetPosition({bx, by});
    lockOnCursorBrackets_[i]->SetSize({barLength, 3.5f});
    lockOnCursorBrackets_[i]->SetRotation(angle + halfPi);
    lockOnCursorBrackets_[i]->SetColor(cursorColor);
    lockOnCursorBrackets_[i]->Update();
  }

  if (isDashing && !isDashAttackActive) {
    isLockOnMouseIconVisible_ = true;
    float bounceY = std::sin(lockOnPulseTimer_ * 10.0f) * 3.0f;
    float mx = sx;
    float my = sy - (config.cursorBaseSize * 0.65f + 22.0f) + bounceY;
    float blink = 0.5f + 0.5f * std::sin(lockOnPulseTimer_ * 14.0f);
    Vector4 leftBtnColor = {1.0f, 0.35f + 0.55f * blink, 0.10f + 0.25f * blink,
                            1.0f};

    if (lockOnMouseParts_[0]) {
      lockOnMouseParts_[0]->SetPosition({mx, my});
      lockOnMouseParts_[0]->SetSize({24.0f, 32.0f});
      lockOnMouseParts_[0]->SetColor({0.08f, 0.08f, 0.10f, 0.85f});
      lockOnMouseParts_[0]->Update();
    }
    if (lockOnMouseParts_[1]) {
      lockOnMouseParts_[1]->SetPosition({mx, my + 7.0f});
      lockOnMouseParts_[1]->SetSize({20.0f, 14.0f});
      lockOnMouseParts_[1]->SetColor({0.88f, 0.90f, 0.95f, 0.95f});
      lockOnMouseParts_[1]->Update();
    }
    if (lockOnMouseParts_[2]) {
      lockOnMouseParts_[2]->SetPosition({mx - 5.2f, my - 7.0f});
      lockOnMouseParts_[2]->SetSize({9.2f, 12.0f});
      lockOnMouseParts_[2]->SetColor(leftBtnColor);
      lockOnMouseParts_[2]->Update();
    }
    if (lockOnMouseParts_[3]) {
      lockOnMouseParts_[3]->SetPosition({mx + 5.2f, my - 7.0f});
      lockOnMouseParts_[3]->SetSize({9.2f, 12.0f});
      lockOnMouseParts_[3]->SetColor({0.35f, 0.38f, 0.44f, 0.92f});
      lockOnMouseParts_[3]->Update();
    }
  }
}

void PlayerLockOn::DrawUI() {
  if (!isLockOnTargetVisible_) {
    return;
  }
  for (int i = 0; i < 4; ++i) {
    if (lockOnCursorBrackets_[i]) {
      lockOnCursorBrackets_[i]->Draw();
    }
  }
  if (isLockOnMouseIconVisible_) {
    for (int i = 0; i < 4; ++i) {
      if (lockOnMouseParts_[i]) {
        lockOnMouseParts_[i]->Draw();
      }
    }
  }
}
