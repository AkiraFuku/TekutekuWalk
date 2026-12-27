#pragma once
#include "Animation.h"
#include "Audio.h"
#include "Behavior/PlayerState.h"
#include "GameObject.h"
#include "Gauge.h"
#include "Object3d.h"
#include "PlayerAnimator.h"
#include "PlayerConfig.h"
#include "PlayerDisposableWeapon.h"
#include "PlayerLockOn.h"
#include "RailMover.h"
#include "Transform.h"
#include <memory>
#include <string>

using namespace F9Engine;

class InputHandler;
namespace F9Engine { class Input; }
namespace F9Engine { class Camera; }
class RailMover;
class RailPath;
class IPlayerBehavior;
class Robot;
class Enemy;
namespace F9Engine { class Scene; }
namespace F9Engine { class Sprite; }

class Player : public GameObject {
public:
  Player();
  ~Player();

  void OnCollision(GameObject *other) override;

  Vector3 GetWorldPosition() const override { return object_->GetTranslate(); }

  Vector3 GetCenterPosition() const {
    if (object_) {
      return object_->GetTranslate(); // 1m立方体の原点はモデル中心
    }
    return {0.0f, 0.0f, 0.0f};
  }

  CollisionCategory GetCategory() const override {

    return CollisionCategory::kPlayer;
  }

  void Initialize();
  void Update();
  void UpdateTransform();
  void UpdateRailPath();
  void Draw();

  void SetCamera(Camera *camera) {
    camera_ = camera;
    if (object_) {
      object_->SetCamera(camera);
    }
    if (weaponObject_) {
      weaponObject_->SetCamera(camera);
    }
    if (rightFootArmorObj_) {
      rightFootArmorObj_->SetCamera(camera);
    }
    if (leftFootArmorObj_) {
      leftFootArmorObj_->SetCamera(camera);
    }
    disposableWeapon_.SetCamera(camera);
  }
  void SetRailPosition(const Vector2 &position);

  void SetPosition(const Vector3 &position) {
    if (object_) {
      object_->SetTranslate(position);
    }
  }
  void AddPosition(const Vector3 &delta) override {
    if (object_) {
      object_->SetTranslate(object_->GetTranslate() + delta);
    }
  }
  void SetTransform(const EulerTransform &transform) {
    if (object_) {
      object_->SetScale(transform.scale);
      object_->SetRotate(transform.rotate);
      object_->SetTranslate(transform.translate);
    }
  }
  EulerTransform GetTransform() const {
    if (object_) {
      return {object_->GetScale(), object_->GetRotate(),
              object_->GetTranslate()};
    }
    return {};
  }
  Vector3 GetVelocity() const { return velocity_; }
  void SetVelocity(const Vector3 &velocity) { velocity_ = velocity; }

  IPlayerBehavior *GetBehavior() const {
    return stateHolder_ ? stateHolder_.Get()->GetBehavior() : nullptr;
  }
  IPlayerState *GetState() const { return stateHolder_.Get(); }

  void SetAngle(float angle) { playerAngle_ = angle; }
  void AddVelocity(Vector3 v);

  void SetRail(RailPath *rail);
  void ChangeState(std::unique_ptr<IPlayerState> newState);
  void ChangeBehavior(std::unique_ptr<IPlayerBehavior> newBehavior);
  bool TransitionBehavior(BehaviorType type);

  void Move(float ratio);
  void MoveAtSpeed(float speedMetersPerSec);
  void PushOutAlongRail(float deltaMeters); // めり込み解消用のレール沿い押し戻し
  void Jump();
  bool TryExecuteBufferedJump();

  // 壁けり（Wall Jump / Wall Slide）制御
  bool IsTouchingWall() const { return isTouchingWall_; }
  int GetWallContactDir() const { return wallContactDir_; }
  bool IsWallSliding() const { return isWallSliding_; }
  bool TryExecuteWallJump();

  // ロックオン＆カーソルUI制御（PlayerLockOn へ委譲）
  Enemy *GetLockedTarget() const { return lockOn_.GetLockedTarget(); }
  bool IsWorldPosInCamera(const Vector3 &worldPos, float ndcMargin) const;
  void UpdateLockOnTarget();
  void UpdateLockOnCursor();
  void ToggleManualLockOn();
  void CancelLockOn();
  void TriggerAutoLockOn(float duration = 1.2f);
  bool IsLockOnActive() const {
    return lockOn_.IsActive(isDashAttackActive_, isLockOnRushing_);
  }
  bool IsManualLockOnEnabled() const { return lockOn_.IsManualEnabled(); }
  void SetLockOnRushing(bool rushing) {
    isLockOnRushing_ = rushing;
    if (!rushing) {
      touchedEnemyDuringRush_ = nullptr;
    }
  }
  bool IsLockOnRushing() const { return isLockOnRushing_; }
  Enemy *ConsumeRushTouchedEnemy() {
    Enemy *e = touchedEnemyDuringRush_;
    touchedEnemyDuringRush_ = nullptr;
    return e;
  }
  void TryTriggerNearEnemyDodgeSlow();
  void DrawUI();
  void MoveTowardWorldY(float targetY, float speed, float dt);

  // 使い捨て武器システム（PlayerDisposableWeapon へ委譲）
  using DisposableWeaponType = PlayerDisposableWeaponType;

  void AcquireDisposableWeapon(DisposableWeaponType type, int ammo = 30);
  void DiscardDisposableWeapon();
  void UseDisposableWeapon();
  void UpdateDisposableWeapon();
  bool HasDisposableWeapon() const { return disposableWeapon_.HasWeapon(); }
  DisposableWeaponType GetDisposableWeaponType() const {
    return disposableWeapon_.GetType();
  }
  int GetDisposableWeaponAmmo() const { return disposableWeapon_.GetAmmo(); }
  int GetDisposableWeaponMaxAmmo() const {
    return disposableWeapon_.GetMaxAmmo();
  }
  void DrawDisposableWeaponDebugUI();

  // スクワッシュ＆ストレッチ（伸縮演出）のトリガーと更新
  void TriggerSquashStretch(float intensityY, float duration);
  void UpdateSquashStretch();

  // サブパーツ（手足）アニメーション制御
  void StartAttackAnimation();
  void StopAttackAnimation();
  void SetDashStepActive(bool active) {
    isDashStepActive_ = active;
    if (!active) {
      dashStepProgress_ = 0.0f;
    }
  }
  bool IsDashStepActive() const { return isDashStepActive_; }
  void SetDashStepProgress(float progress) {
    dashStepProgress_ = std::clamp(progress, 0.0f, 1.0f);
  }
  float GetDashStepRecoveryRatio() const {
    return isDashStepActive_ ? dashStepProgress_ : 1.0f;
  }
  void ApplyCustomEquipment();
  void SetMainWeaponVisible(bool visible) { isMainWeaponVisible_ = visible; }
  bool IsMainWeaponVisible() const { return isMainWeaponVisible_; }
  Vector3 GetMainWeaponMuzzleWorldPosition() const;

  void UpdateSubPartAnimation();

  /// <summary>
  /// プレイヤーモデル(player.obj)のデフォルト手足サブパーツを自動検出＆バインドする
  /// </summary>
  static void BindDefaultSubParts(Object3d *obj);

  /// <summary>
  /// 他シーンのプレイヤー表示用：GameSceneと同等の歩行・ダッシュ・待機アニメーションをObject3dへ適用する
  /// </summary>
  static void ApplySubPartWalkAnimation(Object3d *obj, const Vector3 &basePos,
                                        const Vector3 &baseRotate,
                                        float &animTimer, float deltaTime,
                                        bool isDashing, bool isIdle = false);

  /// <summary>
  /// GameOverScene等用：うなだれ・脱力ポーズをObject3dへ適用する
  /// </summary>
  static void ApplySubPartDownPose(Object3d *obj);

  void Attack();

  bool CanShoot() const {
    return shootCooldownTimer_ <= 0.0f && !isShootOverheated_;
  }
  void ResetShootCooldown();
  float GetShootEnergyRatio() const {
    if (config_.rapidFire.maxHeat <= 0.0f) {
      return 1.0f;
    }
    return std::clamp(1.0f - (shootHeat_ / config_.rapidFire.maxHeat), 0.0f, 1.0f);
  }
  bool IsShootOverheated() const { return isShootOverheated_; }
  bool IsLandingStaggered() const { return landingRecoveryTimer_ > 0.0f; }
  void CancelLandingStagger() { landingRecoveryTimer_ = 0.0f; }
  float GetLandingRecoveryTimer() const { return landingRecoveryTimer_; }
  bool IsShootingStance() const { return shootSlowdownTimer_ > 0.0f; }

  // ホバージャンプ制御＆UI連携
  float GetJumpStartY() const { return jumpStartY_; }
  void SetJumpStartY(float y) { jumpStartY_ = y; }
  void SetHovering(bool hovering) { isHovering_ = hovering; }
  bool IsHovering() const { return isHovering_; }
  void ConsumeHoverEnergy(float deltaTime);
  void ResetHoverEnergy() { hoverEnergy_.Recover(hoverEnergy_.GetMax()); }
  float GetHoverEnergyRatio() const { return hoverEnergy_.GetRate(); }
  bool IsHoverConditionMet() const;
  bool IsHoverIconActive() const {
    return isHovering_ || IsHoverConditionMet();
  }

  // ダッシュ攻撃制御
  void SetDashAttackActive(bool active) { isDashAttackActive_ = active; }
  bool IsDashAttackActive() const { return isDashAttackActive_; }

  float GetRailProgress() const;
  float GetCurrentDistance() const;
  const RailPath *GetRailPath() const;

  const RailMover *GetRailMover() const { return railMover_.get(); }
  bool IsGround() const { return isGrounded_; }

  enum class MoveState {
    Idle, // 待機
    Walk, // 歩き
    Dash  // 走り（ダッシュ）
  };

  MoveState GetMoveState() const { return moveState_; }
  bool IsDashing() const { return isDashing_; }
  void SetDashing(bool dashing) { isDashing_ = dashing; }
  bool IsMoving() const { return isMoving_; }
  float GetWalkSpeed() const { return config_.movement.walkSpeed; }
  float GetDashSpeed() const { return config_.movement.dashSpeed; }

  // JSON設定の読み込み・保存・コライダー適用
  void LoadConfig(const std::string &filePath = "resources/config/player.json");
  void SaveConfig(const std::string &filePath = "resources/config/player.json");
  void ApplyColliderConfig();

  const PlayerConfig &GetConfig() const { return config_; }
  PlayerConfig &GetConfig() { return config_; }

  Vector3 GetDirection() const;
  int GetMoveDirection() const;
  void SetFacingDirection(int dir);
  void CheckGroundCollision();
  void UpdateGravity();
  void ResolveTrianglePenetration();
  void EscapeFromStageBurial();
  void
  RayCastUpdate() override; // 互換性のため残し、中でUpdateRayCollisionsを呼ぶ
  const CollisionRayInfo *GetRayInfo(const std::string &name) const;

  Collider *GetAttackCollider() const { return attackCollider_.get(); }
  void SetAttackHitboxActive(bool active);
  bool IsAttackHitboxActive() const;
  bool IsAttacking() const;
  float GetMeleeRecoveryRatio() const {
    if (!IsAttacking()) {
      return 1.0f;
    }
    const float totalDuration =
        isDashAttackActive_
            ? (config_.dashAttack.windupDuration +
               config_.dashAttack.rushDuration +
               config_.dashAttack.recoveryDuration)
            : (config_.attackAction.windupDuration +
               config_.attackAction.rushDuration +
               config_.attackAction.recoveryDuration);
    if (totalDuration <= 0.0f) {
      return 1.0f;
    }
    return std::clamp(animator_.GetAttackAnimTimer() / totalDuration, 0.0f, 1.0f);
  }
  void OnAttackHit(GameObject *target);
  void ResetMeleeHit() { hasHitCurrentMeleeAttack_ = false; }
  bool TryConsumeMeleeHit(Enemy *candidate);

  bool IsHit() const { return isDamaged_; }
  float GetHitVisualTimer() const { return hitInvincibilityTimer_; }
  void SetInvincible(bool invincible) { isInvincible_ = invincible; }
  bool IsInvincible() const {
    return isInvincible_ || (hitInvincibilityTimer_ > 0.0f) ||
           (actionInvincibilityTimer_ > 0.0f);
  }
  void TriggerInvincibility(float duration) {
    actionInvincibilityTimer_ = (std::max)(actionInvincibilityTimer_, duration);
  }
  void ResetHitInvincibility() {
    hitInvincibilityTimer_ = 0.0f;
    actionInvincibilityTimer_ = 0.0f;
  }

  InputHandler *GetInputHandler() const { return inputHandler_.get(); }
  const char *GetStateName() const;
  const char *GetBehaviorName() const;

  void SetScene(Scene *scene);
  Scene *GetScene() const { return scene_; }

  template <typename TScene> TScene *GetSceneAs() const {
    return dynamic_cast<TScene *>(scene_);
  }

  float GetWorldY() const { return worldY_; }

  bool IsAlive() const { return isAlive_; }
  bool IsDead() const { return !isAlive_; }
  void SetAlive(bool alive) { isAlive_ = alive; }
  void Die() { isAlive_ = false; }

  bool IsActive() const { return isActive_; }
  bool SetActive(bool active) {
    isActive_ = active;
    return isActive_;
  }
  bool IsGrounded() const { return isGrounded_; }
  bool HasGroundBelow() const { return rayHitParam_.groundY > -1e30f; }
  float GetGroundBelowY() const { return rayHitParam_.groundY; }
  bool IsRayHit() const { return GameObject::IsRayHit(); }

  const Triangle &GetRayHitTriangle() const {
    return GameObject::GetRayHitTriangle();
  }
  int GetHitPoints() const { return hitPoints_.GetCurrent(); }
  int GetMaxHitPoints() const { return hitPoints_.GetMax(); }

  void SetDeltaTime(float deltaTime = DXCommon::kDeltaTime) {
    deltaTime_ = deltaTime;
  }
  float GetDeltaTime() const { return deltaTime_; }

  void SetGravityScale(float scale) { gravityScale_ = scale; }

  void TakeDamage(int knockbackDirection = -1);
  bool TryReceiveEnemyAttack(int knockbackDirection = -1);
  bool IsKnockback() const { return isKnockback_; }
  void SetTutorialInvincible(bool invincible) { isTutorialInvincible_ = invincible; }
  bool IsTutorialInvincible() const { return isTutorialInvincible_; }
  int GetMeleeHitCount() const { return meleeHitCount_; }

  void PlayHitSE() {
    playHundle_ = Audio::GetInstance()->PlayAudio(hitSE_, false, 1.0f);
  }
  void PlayPickupSE() {
    if (pickupSE_ != 0) {
      playHundle_ = Audio::GetInstance()->PlayAudio(pickupSE_, false, 0.85f);
    }
  }

  Object3d *GetObject3d() const { return object_.get(); }
  void ImGuiDrawDebugInfo();

private:
  float deltaTime_ = DXCommon::kDeltaTime;

  StateHolder<Player, IPlayerState> stateHolder_;
  Scene *scene_ = nullptr;
  std::unique_ptr<InputHandler> inputHandler_;
  std::unique_ptr<Object3d> object_;
  std::unique_ptr<Object3d> weaponObject_;
  std::unique_ptr<Object3d> rightFootArmorObj_;
  std::unique_ptr<Object3d> leftFootArmorObj_;
  std::unique_ptr<Animation> animation;

  PlayerConfig config_;
  PlayerLockOn lockOn_;
  PlayerDisposableWeapon disposableWeapon_;
  PlayerAnimator animator_;

  const float kWalkSpeed_ = 7.0f;  // 通常歩き速度 (m/s) ★演出速度と完全一致
  const float kDashSpeed_ = 13.0f; // ダッシュ走り速度 (m/s)
  const float kMoveSpeed_ = 12.0f; // 互換用

  MoveState moveState_ = MoveState::Idle;
  bool isDashing_ = false;
  bool isMoving_ = false;
  int frameMoveDir_ = 0; // 現フレームの実移動方向（1: 前進, -1: 後退, 0: 静止）

  bool wasGrounded_ = true;       // 前フレームの接地フラグ（着地瞬間検知用）
  float landingFallSpeed_ = 0.0f; // 着地直前の落下速度

  // コヨーテタイム & 先行入力用タイマー
  float coyoteTimer_ = 0.0f;
  float jumpBufferTimer_ = 0.0f;
  int airJumpCount_ = 0;
  float jumpStartY_ = 0.0f;           // ジャンプ開始時のY座標（ホバー高度上限計算用）
  Gauge<float> hoverEnergy_{1.0f};    // ホバーゲージ残量 (0.0～1.0)
  bool isHovering_ = false;           // ホバージャンプ中フラグ
  bool isDashAttackActive_ = false;
  bool hasHitCurrentMeleeAttack_ = false;
  bool isLockOnRushing_ = false;
  Enemy *touchedEnemyDuringRush_ = nullptr;
  bool wasDashing_ = false;
  float dashEffectTimer_ = 0.0f;      // ダッシュエフェクト発生間隔タイマー
  float shootCooldownTimer_ = 0.0f;   // 連射クールダウンタイマー
  float shootSlowdownTimer_ = 0.0f;   // 連射反動中の腰だめ歩行タイマー
  float shootRecoilTimer_ = 0.0f;     // 発砲1発ごとのリコイル振動タイマー
  float shootHeat_ = 0.0f;            // マシンガン熱量 (0.0～maxHeat)
  bool isShootOverheated_ = false;    // オーバーヒート中フラグ
  float landingRecoveryTimer_ = 0.0f; // 着地時の怯み（硬直）タイマー

  void HandleInput();
  void HandleDamage();
  void HandleKnockback();
  void HandleAlive();

  void InitializeRays();
  void UpdateRayCollisions();

  Camera *camera_ = nullptr;

  Vector3 velocity_ = {0.0f, 0.0f, 0.0f};
  Vector3 wallPushOffset_ = {0.0f, 0.0f, 0.0f}; // 壁からの押し返し用オフセット
  float worldY_ = 0.0f;

  float gravityScale_ = 1.0f;
  bool isGrounded_ = true;
  bool isJumping_ = false;             // ジャンプ中フラグ（吸着解除用）
  float dropThroughTimer_ = 0.0f;      // すり抜け足場（OneWay）下層降下タイマー
  bool isCurrentGroundOneway_ = false; // 現在乗っている床がすり抜け足場かどうか
  float lastGroundY_ = 0.0f;           // 直前フレームの確定接地高さ（段差落下判定用）
  float prevSafeDistance_ = 0.0f;      // 前フレームの確定レール距離（壁スイープ判定用）
  float prevSafeWorldY_ = 0.0f;        // 前フレームの確定Y座標（斜めスイープ判定用）
  bool hasPrevSafeDistance_ = false;   // 前フレーム距離が記録済みか

  // 地面レイキャスト判定パラメータ（GameObject.h の共通定義を使用）
  GroundRayParam rayHitParam_;

  std::unique_ptr<RailMover> railMover_;
  float playerAngle_ = -10.0f;

  // 攻撃用ヒットボックス（Hitbox）
  std::unique_ptr<Collider> attackCollider_;
  bool isAttackHitboxActive_ = false;   // 攻撃ヒットボックスが現在有効か
  bool debugForceAttackHitbox_ = false; // デバッグ用：常時有効化トグル

  bool isDamaged_ = false;
  Gauge<int32_t> hitPoints_{6};
  float hitInvincibilityTimer_ = 0.0f; // 被弾時の無敵＆点滅タイマー
  float actionInvincibilityTimer_ =
      0.0f; // 攻撃・回避後の無敵余韻タイマー（点滅しない）

  bool isKnockback_ = false;
  float knockbackTimer_ = 0.0f;
  int knockbackDirection_ = -1; // -1: 手前(後退), 1: 奥(前進)
  float currentAngle_ = 0.0f;   // 現在の回転角度
  RailMover::MoveDirection savedFacingDirection_ =
      RailMover::MoveDirection::Forward;
  bool isInvincible_ = false;
  bool isTutorialInvincible_ = false;
  int meleeHitCount_ = 0;

  bool isAlive_ = true;
  bool isActive_ = true;
  bool isMainWeaponVisible_ = true;

  std::vector<CollisionRayInfo> rayList_;

  Audio::SoundHandle hitSE_ = 0;
  Audio::SoundHandle damageSE_ = 0;
  Audio::SoundHandle pickupSE_ = 0;
  Audio::VoiceHandle playHundle_ = 0;

  bool isDashStepActive_ = false;
  float dashStepProgress_ = 0.0f;

  // 壁けり（Wall Jump / Wall Slide）状態
  bool isTouchingWall_ = false;
  int wallContactDir_ = 0; // +1: 前方壁, -1: 後方壁, 0: なし
  bool isWallSliding_ = false;
  float wallKickHorizontalVel_ = 0.0f;
  float wallKickLockTimer_ = 0.0f;
  float wallSlideEffectTimer_ = 0.0f;
};
