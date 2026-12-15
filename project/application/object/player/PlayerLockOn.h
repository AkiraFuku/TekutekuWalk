#pragma once
#include "PlayerConfig.h"
#include "Sprite.h"
#include "Vector3.h"
#include <memory>

class Enemy;
class GameScene;
namespace F9Engine { class Camera; }

/// <summary>
/// プレイヤーのロックオン索敵・状態管理・カーソルUI描画を担当するコンポーネント
/// </summary>
class PlayerLockOn {
public:
  void Initialize();

  Enemy *GetLockedTarget() const { return lockedTarget_; }
  void SetLockedTarget(Enemy *target) { lockedTarget_ = target; }

  bool IsWorldPosInCamera(const F9Engine::Camera *camera,
                          const F9Engine::Vector3 &worldPos,
                          float ndcMargin) const;

  void ToggleManual(bool isDashAttackActive);
  void Cancel();
  void TriggerAuto(float duration = 1.2f);
  void TriggerAcquireAnim() { lockOnAcquireAnimTimer_ = 0.22f; }

  bool IsActive(bool isDashAttackActive, bool isLockOnRushing) const {
    return isManualLockOnEnabled_ || (autoLockOnTimer_ > 0.0f) ||
           isDashAttackActive || isLockOnRushing;
  }
  bool IsManualEnabled() const { return isManualLockOnEnabled_; }

  void UpdateTarget(GameScene *gameScene, const F9Engine::Camera *camera,
                    const PlayerConfig::LockOn &config,
                    const F9Engine::Vector3 &playerPos,
                    const F9Engine::Vector3 &railDirection, int moveDirection,
                    bool isAlive, bool isDashAttackActive,
                    bool isLockOnRushing, float deltaTime);

  void UpdateCursor(const F9Engine::Camera *camera,
                    const PlayerConfig::LockOn &config, bool isAlive,
                    bool isDashing, bool isDashAttackActive, float deltaTime);

  void DrawUI();

private:
  Enemy *lockedTarget_ = nullptr;
  bool isManualLockOnEnabled_ = false;
  float autoLockOnTimer_ = 0.0f;
  float lockOnAcquireAnimTimer_ = 0.0f;
  float lockOnPulseTimer_ = 0.0f;
  std::unique_ptr<F9Engine::Sprite> lockOnCursorBrackets_[4];
  std::unique_ptr<F9Engine::Sprite> lockOnMouseParts_[4];
  bool isLockOnTargetVisible_ = false;
  bool isLockOnMouseIconVisible_ = false;
};
