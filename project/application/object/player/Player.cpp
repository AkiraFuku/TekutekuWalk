#include "Player.h"
#include "EffectManager.h"
#include "Enemy.h"
#include "GameScene.h"
#include "GpuParticleManager.h"
#include "Input.h"
#include "InputHandler.h"
#include "JsonConfigHelper.h"
#include "JsonManager.h"
#include "Logger.h"
#include "ModelManager.h"
#include "Object3D.h"
#include "Physics.h"
#include "PlayerBehavior.h"
#include "PlayerCustomizeManager.h"
#include "PlayerState.h"
#include "PrimitiveDrawer.h"
#include "PerfRecorder.h"
#include "Projectile.h"
#include <chrono>
#include "RailMover.h"
#include "RailPath.h"
#include "Scene.h"
#include "Sprite.h"
#include "WinApp.h"
#include "collider.h"
#include "imgui.h"
#include "EditorManager.h"
#include <functional>
#include <numbers>

using namespace F9Engine;


Player::Player() = default;
Player::~Player() = default;

void Player::LoadConfig(const std::string &filePath) {
  LoadPlayerConfig(config_, filePath);
}

void Player::SaveConfig(const std::string &filePath) {
  SavePlayerConfig(config_, filePath);
}

void Player::ApplyColliderConfig() {
  if (Collider *col = GetCollider()) {
    col->Initialize(this, config_.collider.radius);
    col->SetOffset({0.0f, 0.0f, 0.0f});
    col->ClearSpheres();
    col->AddSphere("Body", {0.0f, config_.collider.bodyOffsetY, 0.0f},
                   config_.collider.radius);
  }
  if (attackCollider_) {
    attackCollider_->Initialize(this, config_.collider.attackRadius);
    attackCollider_->SetCategory(CollisionCategory::kPlayerAttack);
    attackCollider_->SetCollide(isAttackHitboxActive_);
    attackCollider_->ClearSpheres();
    attackCollider_->ClearAABBs();
    attackCollider_->AddAABB("Attack",
                             {0.0f, config_.collider.attackOffsetY,
                              config_.collider.attackOffsetForward},
                             config_.collider.attackHalfSize);
  }
}

void Player::Initialize() {
  // JSON設定の読み込み
  LoadConfig();

  inputHandler_ = std::make_unique<InputHandler>();
  object_ = std::make_unique<Object3d>();
  ModelManager::GetInstance()->LoadModel(config_.paths.modelDir, config_.paths.modelFile);
  object_->Initialize();
  object_->SetModel(config_.paths.modelFile);
  object_->SetTexture(config_.paths.texture);
  object_->SetEnableLighting(true);

  // 汎用サブパーツシステムで手足を自動検出＆バインド
  BindDefaultSubParts(object_.get());

  // 右手武器モデル・両足パーツモデルの生成・初期化
  ModelManager::GetInstance()->CreateBoxModel("PlayerMachineGunBox");
  ModelManager::GetInstance()->CreateBoxModel("PlayerLegArmorBox");
  weaponObject_ = std::make_unique<Object3d>();
  weaponObject_->Initialize();
  weaponObject_->SetEnableLighting(true);

  rightFootArmorObj_ = std::make_unique<Object3d>();
  rightFootArmorObj_->Initialize();
  rightFootArmorObj_->SetEnableLighting(true);

  leftFootArmorObj_ = std::make_unique<Object3d>();
  leftFootArmorObj_->Initialize();
  leftFootArmorObj_->SetEnableLighting(true);

  ApplyCustomEquipment();

  // 左手用・使い捨て武器モデル＆投げ捨て演出用モデルの初期化
  disposableWeapon_.Initialize();

  railMover_ = std::make_unique<RailMover>();

  // Stateの初期化のみ行い、Behaviorの初期化はState内部で行う
  ChangeState(PlayerStateFactory::CreateState(PlayerFormType::Normal));

  InitializeRays();

  // コライダーの初期化
  std::unique_ptr<Collider> collider = std::make_unique<Collider>();
  SetCollider(std::move(collider));
  attackCollider_ = std::make_unique<Collider>();

  ApplyColliderConfig();

  object_->Update();

  lastGroundY_ = worldY_ - config_.collider.heightOffset;
  hitPoints_ = Gauge<int32_t>((std::max)(1, config_.combat.maxHitPoints));
  hitPoints_.Recover(hitPoints_.GetMax());

  hitSE_ = Audio::GetInstance()->LoadAudio(config_.paths.hitSE);
  damageSE_ = Audio::GetInstance()->LoadAudio(config_.paths.damageSE);
  pickupSE_ = Audio::GetInstance()->LoadAudio(config_.paths.pickupSE);

  // ロックオンカーソル＆マウスアイコンUIの初期化
  lockOn_.Initialize();
}
void Player::Update() {
  //   if (!isActive_) return;

  HandleAlive();

  if (!isAlive_) {
    ChangeState(std::make_unique<StateDead>());
  }

  if (dropThroughTimer_ > 0.0f) {
    dropThroughTimer_ -= deltaTime_;
    if (dropThroughTimer_ < 0.0f) {
      dropThroughTimer_ = 0.0f;
    }
  }

  // コヨーテタイマーの更新（接地中は常に満タン、離れたらカウントダウン）
  if (isGrounded_) {
    coyoteTimer_ = config_.movement.coyoteDuration;
  } else if (coyoteTimer_ > 0.0f) {
    coyoteTimer_ -= deltaTime_;
    if (coyoteTimer_ < 0.0f) {
      coyoteTimer_ = 0.0f;
    }
  }

  // 着地怯み（硬直）タイマーの減衰
  if (landingRecoveryTimer_ > 0.0f) {
    landingRecoveryTimer_ -= deltaTime_;
    if (landingRecoveryTimer_ < 0.0f) {
      landingRecoveryTimer_ = 0.0f;
    }
  }

  // 先行入力タイマーの減衰（着地怯み中はホールドして立ち上がりジャンプを保証）
  if (jumpBufferTimer_ > 0.0f && !IsLandingStaggered()) {
    jumpBufferTimer_ -= deltaTime_;
    if (jumpBufferTimer_ < 0.0f) {
      jumpBufferTimer_ = 0.0f;
    }
  }

  // 連射クールダウン＆射撃姿勢タイマーの減衰
  if (shootCooldownTimer_ > 0.0f) {
    shootCooldownTimer_ -= deltaTime_;
    if (shootCooldownTimer_ < 0.0f) {
      shootCooldownTimer_ = 0.0f;
    }
  }
  if (shootSlowdownTimer_ > 0.0f) {
    shootSlowdownTimer_ -= deltaTime_;
    if (shootSlowdownTimer_ < 0.0f) {
      shootSlowdownTimer_ = 0.0f;
    }
  }
  if (shootRecoilTimer_ > 0.0f) {
    shootRecoilTimer_ -= deltaTime_;
    if (shootRecoilTimer_ < 0.0f) {
      shootRecoilTimer_ = 0.0f;
    }
  }

  // マシンガン熱量冷却・オーバーヒート解除
  if (shootHeat_ > 0.0f) {
    const MainWeaponSpec &wSpec =
        PlayerCustomizeManager::GetInstance()->GetCurrentMainWeapon();
    if (isShootOverheated_) {
      shootHeat_ -= config_.rapidFire.overheatCoolRate * deltaTime_;
      if (shootHeat_ <= 0.0f) {
        shootHeat_ = 0.0f;
        isShootOverheated_ = false;
      }
    } else if (shootSlowdownTimer_ <= 0.0f) {
      shootHeat_ -= wSpec.heatCoolRate * deltaTime_;
      if (shootHeat_ < 0.0f) {
        shootHeat_ = 0.0f;
      }
    }
  }

  // 使い捨て武器クールダウン・投げ捨て演出更新
  UpdateDisposableWeapon();

  // 1.
  // 毎フレームの移動状態リセット＆入力・ノックバック・ビヘイビア更新（レール進行確定）
  frameMoveDir_ = 0;
  HandleDamage();
  HandleKnockback();
  HandleInput();

  // 壁けり直後の水平推進力適用（入力ロック時間中）
  if (wallKickLockTimer_ > 0.0f) {
    wallKickLockTimer_ -= deltaTime_;
    if (wallKickLockTimer_ < 0.0f) {
      wallKickLockTimer_ = 0.0f;
    }
    MoveAtSpeed(wallKickHorizontalVel_);
  }

  stateHolder_.Update(this);

  // 2. 今フレームの移動結果を踏まえて1回だけレイキャスト＆重力＆地面吸着を実行
  RayCastUpdate();
  UpdateGravity();
  ResolveTrianglePenetration();
  EscapeFromStageBurial();

  // 次フレームのスイープ用に確定した安全位置を記録
  if (railMover_) {
    prevSafeDistance_ = railMover_->GetCurrentDistance();
    prevSafeWorldY_ = worldY_;
    hasPrevSafeDistance_ = true;
  }

  // 3. 接地確定後に先行入力が残っていれば即座にジャンプを実行
  if (isGrounded_) {
    wallKickLockTimer_ = 0.0f;
    wallKickHorizontalVel_ = 0.0f;
    airJumpCount_ = 0;
    ResetHoverEnergy();
    if (jumpBufferTimer_ > 0.0f) {
      TryExecuteBufferedJump();
    }
  }

  // 4. 接地状態と移動入力から歩き・ダッシュ・待機の移動状態を決定
  if (!isGrounded_ || !isMoving_) {
    moveState_ = MoveState::Idle;
  } else if (isDashing_) {
    moveState_ = MoveState::Dash;
  } else {
    moveState_ = MoveState::Walk;
  }

  // ダッシュ移動中のスラスターエフェクト発生
  if (isGrounded_ && isMoving_ && isDashing_) {
    dashEffectTimer_ -= deltaTime_;
    if (dashEffectTimer_ <= 0.0f) {
      dashEffectTimer_ = 0.05f;
      Vector3 backDir = GetDirection() * (frameMoveDir_ < 0 ? 1.0f : -1.0f);
      float len = std::sqrt(backDir.x * backDir.x + backDir.y * backDir.y +
                            backDir.z * backDir.z);
      backDir = (len > 1e-4f) ? (backDir / len) : Vector3{0.0f, 0.0f, -1.0f};
      Vector3 emitPos = GetWorldPosition() + Vector3{0.0f, -0.35f, 0.0f};
      GpuParticleManager::GetInstance()->Emit("PlayerDash", emitPos, backDir);
    }
  } else {
    dashEffectTimer_ = 0.0f;
  }

  // 5. スクワッシュ演出＆サブパーツアニメーション＆レール座標・3Dモデル・コライダーの最終同期
  UpdateSquashStretch();
  UpdateSubPartAnimation();
  UpdateRailPath();

  // 6. ロックオン対象検索＆カーソルエフェクト更新
  UpdateLockOnTarget();
  UpdateLockOnCursor();

  ImGuiDrawDebugInfo();
}

void Player::UpdateTransform() {
  EscapeFromStageBurial();
  RayCastUpdate();
  ResolveTrianglePenetration();
  UpdateRailPath();
  if (Collider *col = GetCollider()) {
    col->Update();
  }
  if (attackCollider_) {
    attackCollider_->Update();
  }
}

void Player::Draw() {
  std::function<void()> drawDebugColliders = [this]() {
    if (Collider *col = GetCollider()) {
      col->Draw();
    }
    if (attackCollider_ && IsAttackHitboxActive()) {
      attackCollider_->Draw();
    }
  };

  // 被弾無敵時間中のモデル点滅（0.08秒ごとに表示/非表示を切り替え、近接攻撃時等は点滅しない）
  if (isAlive_ && isDamaged_ && hitInvincibilityTimer_ > 0.0f) {
    const float kBlinkInterval = 0.08f;
    if (fmodf(hitInvincibilityTimer_, kBlinkInterval * 2.0f) < kBlinkInterval) {
      drawDebugColliders();
      return;
    }
  }

  object_->Draw();
  if (weaponObject_ && isMainWeaponVisible_) {
    weaponObject_->Draw();
  }
  const LegPartSpec &legSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  if (legSpec.useCustomModel) {
    if (rightFootArmorObj_) {
      rightFootArmorObj_->Draw();
    }
    if (leftFootArmorObj_) {
      leftFootArmorObj_->Draw();
    }
  }
  disposableWeapon_.Draw();
  drawDebugColliders();
}

void Player::SetRailPosition(const Vector2 &position) {
  if (railMover_) {
    // 1. レールの進捗を設定
    railMover_->SetProgress(position.x);

    // 2. 高度(Y)の設定（Y座標の管理変数 worldY_ も同期）
    worldY_ = position.y;

    // 3. 即座にトランスフォーム（位置・回転）を更新
    UpdateRailPath();

    // 4. 地面へのレイキャスト判定と埋まり・高度補正（シーンが設定済みの場合）
    if (scene_) {
      EscapeFromStageBurial();
      RayCastUpdate();
      if (IsRayHit()) {
        worldY_ = GetRayHitPoint().y + config_.collider.heightOffset;
      }
      ResolveTrianglePenetration();
      UpdateRailPath(); // 重力・めり込み補正後の位置で再度トランスフォーム更新
      object_->Update();
    }
  }
}

void Player::AddVelocity(Vector3 v) { velocity_ += v; }

void Player::SetRail(RailPath *rail) {
  if (!rail || !railMover_)
    return;

  // レールパスを適用
  railMover_->SetPath(rail);

  // 物理座標の同期
  UpdateRailPath();

  // 地面へのレイキャスト判定と高度補正（シーンが設定済みの場合）
  if (scene_) {
    RayCastUpdate();
    if (IsRayHit()) {
      worldY_ = GetRayHitPoint().y + config_.collider.heightOffset;
      UpdateRailPath(); // 重力補正後の高度で再度トランスフォーム更新
    }
  }
}

void Player::Move(float ratio) {
  // 壁けり直後の入力ロック中は、壁方向への逆戻りを抑止
  if (wallKickLockTimer_ > 0.0f) {
    return;
  }
  if (std::abs(ratio) > 0.001f) {
    isMoving_ = true;
    frameMoveDir_ = (ratio > 0.0f) ? 1 : -1;
  }
  // 着地怯み中、または機関砲の連射反動中はダッシュを解除して腰を据える
  if (IsLandingStaggered() || IsShootingStance()) {
    isDashing_ = false;
  }
  const LegPartSpec &legSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  float speed = isDashing_
                    ? (config_.movement.dashSpeed * legSpec.dashSpeedMult)
                    : (config_.movement.walkSpeed * legSpec.walkSpeedMult);
  if (IsLandingStaggered()) {
    speed *= config_.movement.landingSpeedMultiplier;
  }
  railMover_->Advance(ratio * (speed * deltaTime_));
}

void Player::PushOutAlongRail(float deltaMeters) {
  if (!railMover_) {
    return;
  }
  railMover_->Advance(deltaMeters);
  Vector3 railPos = railMover_->GetCurrentPosition();
  if (object_) {
    object_->SetTranslate({ railPos.x, worldY_, railPos.z });
    object_->Update();
  }
  if (Collider *col = GetCollider()) {
    col->Update();
  }
}

void Player::MoveAtSpeed(float speedMetersPerSec) {
  if (std::abs(speedMetersPerSec) > 0.001f) {
    isMoving_ = true;
    frameMoveDir_ = (speedMetersPerSec > 0.0f) ? 1 : -1;
  }
  railMover_->Advance(speedMetersPerSec * deltaTime_);
}

void Player::Jump() {
  // 空中で壁に接触している場合は即座に壁けりを試みる
  if (!isGrounded_ && isTouchingWall_) {
    if (TryExecuteWallJump()) {
      return;
    }
  }
  // ジャンプボタンが押されたら先行入力タイマーをチャージ
  jumpBufferTimer_ = config_.movement.jumpBufferDuration;
  TryExecuteBufferedJump();
}

bool Player::TryExecuteWallJump() {
  if (isGrounded_ || !isTouchingWall_ || wallContactDir_ == 0 ||
      IsLandingStaggered()) {
    return false;
  }

  const LegPartSpec &legSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  int kickDir = -wallContactDir_;
  SetFacingDirection(kickDir);
  jumpStartY_ = worldY_;
  velocity_.y = config_.wallJump.kickUpSpeed * legSpec.wallKickMult;
  wallKickHorizontalVel_ =
      static_cast<float>(kickDir) * config_.wallJump.kickHorizontalSpeed * legSpec.wallKickMult;
  wallKickLockTimer_ = config_.wallJump.controlLockDuration;

  isTouchingWall_ = false;
  isWallSliding_ = false;
  isJumping_ = true;
  coyoteTimer_ = 0.0f;
  jumpBufferTimer_ = 0.0f;

  TriggerSquashStretch(config_.juice.jumpStretchIntensity,
                       config_.juice.jumpStretchDuration);

  // 壁蹴りキックエフェクト（蹴った壁側へ噴射）
  Vector3 wallDirVec =
      GetDirection() * static_cast<float>(wallContactDir_ != 0 ? wallContactDir_ : 1);
  Vector3 emitPos =
      GetWorldPosition() + wallDirVec * (config_.collider.modelRadius * 0.8f);
  GpuParticleManager::GetInstance()->Emit("PlayerDash", emitPos, wallDirVec);

  TransitionBehavior(BehaviorType::Jump);
  return true;
}

bool Player::TryExecuteBufferedJump() {
  if (jumpBufferTimer_ <= 0.0f || IsLandingStaggered()) {
    return false;
  }

  const LegPartSpec &legSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();

  // 接地中、または崖を踏み外した直後（コヨーテタイム中）ならジャンプ許可
  bool canGroundJump = isGrounded_ || (coyoteTimer_ > 0.0f && !isJumping_);
  bool canAirJump = (!canGroundJump && airJumpCount_ < legSpec.extraAirJumps);
  if (!canGroundJump && !canAirJump) {
    return false;
  }

  if (canAirJump) {
    // 2段ジャンプ実行！
    airJumpCount_++;
    jumpStartY_ = worldY_;
    velocity_.y = config_.movement.jumpAcceleration * legSpec.jumpMult *
                  config_.movement.airJumpVelocityMultiplier;
    isJumping_ = true;
    jumpBufferTimer_ = 0.0f;
    TriggerSquashStretch(config_.juice.jumpStretchIntensity,
                         config_.juice.jumpStretchDuration);
    GpuParticleManager::GetInstance()->Emit("PlayerDash", GetWorldPosition(),
                                            {0.0f, -1.0f, 0.0f});
    TransitionBehavior(BehaviorType::Jump);
    return true;
  }

  // すり抜け足場の上で「下入力＋ジャンプ」を行った場合は下層へすり抜け降下
  Input *input = Input::GetInstance();
  bool isDownPressed = false;
  if (input) {
    if (input->PushedKeyDown(DIK_S) || input->PushedKeyDown(DIK_DOWN)) {
      isDownPressed = true;
    }
    XINPUT_STATE state;
    if (input->GetJoyStick(0, state)) {
      float rawY = (float)state.Gamepad.sThumbLY / 32767.0f;
      if (rawY < config_.input.dropThroughStickThreshold) {
        isDownPressed = true;
      }
    }
    if (input->PushPadDown(0, XINPUT_GAMEPAD_DPAD_DOWN)) {
      isDownPressed = true;
    }
  }

  if (isDownPressed && isCurrentGroundOneway_) {
    // 下層へすり抜け降下
    isGrounded_ = false;
    isJumping_ = false;
    dropThroughTimer_ =
        config_.dropThrough.duration; // すり抜け足場の床判定を無視
    velocity_.y =
        config_.dropThrough.downVelocity; // 下向き初速を与えてスムーズに降りる
    worldY_ -= 0.1f;
    coyoteTimer_ = 0.0f;
    jumpBufferTimer_ = 0.0f;
    return true;
  } else {
    // 通常ジャンプ実行！
    jumpStartY_ = worldY_;
    velocity_.y = config_.movement.jumpAcceleration * legSpec.jumpMult;
    isGrounded_ = false;
    isJumping_ = true;
    coyoteTimer_ = 0.0f;     // コヨーテタイムを消費
    jumpBufferTimer_ = 0.0f; // 先行入力を消費
    TriggerSquashStretch(
        config_.juice.jumpStretchIntensity,
        config_.juice.jumpStretchDuration); // ジャンプ縦伸び発動！

    // ジャンプビヘイビアへ遷移
    TransitionBehavior(BehaviorType::Jump);
    return true;
  }
}

void Player::Attack() {}

void Player::ConsumeHoverEnergy(float deltaTime) {
  const LegPartSpec &legSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  float maxDur = config_.hover.maxDuration * legSpec.hoverDurationMult;
  if (maxDur > 0.0f) {
    hoverEnergy_.Consume(deltaTime / maxDur);
  } else {
    hoverEnergy_.SetRate(0.0f);
  }
}

bool Player::IsHoverConditionMet() const {
  if (isGrounded_) {
    return false;
  }
  if (hoverEnergy_.IsEmpty()) {
    return false;
  }
  const LegPartSpec &legSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  if ((worldY_ - jumpStartY_) >= config_.hover.maxTotalHeight * legSpec.hoverAscendMult) {
    return false;
  }
  if (velocity_.y > config_.hover.triggerMaxVelY) {
    return false;
  }
  return true;
}

float Player::GetRailProgress() const { return railMover_->GetProgress(); }
float Player::GetCurrentDistance() const {
  return railMover_->GetCurrentDistance();
}
const RailPath *Player::GetRailPath() const {
  return railMover_->GetRailPath();
}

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

void Player::HandleInput() {
  // 毎フレームの入力処理開始時に移動フラグ・ダッシュフラグをリセット
  wasDashing_ = isDashing_;
  isDashing_ = false;
  isMoving_ = false;

  // ノックバック中は操作不能にする
  if (isKnockback_) {
    return;
  }

  auto inputStart = std::chrono::steady_clock::now();
  CommandBuffer &commands = inputHandler_->HandleInput();
  auto inputEnd = std::chrono::steady_clock::now();
  double inputUs = std::chrono::duration<double, std::micro>(inputEnd - inputStart).count();
  PerfRecorder::GetInstance()->RecordInputSample(
      inputUs, commands.Size(), sizeof(CommandVariant), sizeof(CommandBuffer),
      CommandBuffer::kMaxCommands);
  for (size_t i = 0; i < commands.Size(); ++i) {
    ICommand *command = commands.Get(i);
    if (command && command->GetType() == CommandType::LockOnToggle) {
      ToggleManualLockOn();
      continue;
    }
    if (IPlayerState *state = stateHolder_.Get()) {
      state->HandleInput(this, command);
    }
  }

  // ダッシュ開始の瞬間に自動ロックオン＋近接回避スロー判定
  if (!wasDashing_ && isDashing_) {
    TriggerAutoLockOn(1.2f);
    TryTriggerNearEnemyDodgeSlow();
  }
}

void Player::HandleDamage() {
  if (hitInvincibilityTimer_ > 0.0f) {
    hitInvincibilityTimer_ -= deltaTime_;
    if (hitInvincibilityTimer_ <= 0.0f) {
      hitInvincibilityTimer_ = 0.0f;
      isDamaged_ = false;
    }
  }
  if (actionInvincibilityTimer_ > 0.0f) {
    actionInvincibilityTimer_ -= deltaTime_;
    if (actionInvincibilityTimer_ <= 0.0f) {
      actionInvincibilityTimer_ = 0.0f;
    }
  }
}

void Player::HandleKnockback() {
  if (isKnockback_ && knockbackTimer_ > 0.0f) {
    // ノックバックの残り時間に応じて速度を減衰
    float progressRatio = knockbackTimer_ / config_.combat.knockbackDuration;
    float moveAmount = float(knockbackDirection_) *
                       config_.combat.knockbackSpeed * progressRatio *
                       deltaTime_;
    frameMoveDir_ = (knockbackDirection_ >= 0) ? 1 : -1;
    railMover_->Advance(moveAmount);

    // Advance内でcurrentDir_が反転してしまわないよう、保存した移動向きを維持
    railMover_->SetMoveDirection(savedFacingDirection_);

    knockbackTimer_ -= deltaTime_;
    if (knockbackTimer_ <= 0.0f) {
      knockbackTimer_ = 0.0f;
      isKnockback_ = false;
    }
  }
}

void Player::TakeDamage(int knockbackDirection) {
  if (isTutorialInvincible_) {
    return;
  }
  if (hitInvincibilityTimer_ <= 0.0f && actionInvincibilityTimer_ <= 0.0f &&
      !isInvincible_) {
    isDamaged_ = true;
    hitInvincibilityTimer_ = config_.combat.hitInvincibilityDuration;
    hitPoints_.Consume(1);

    // ノックバック開始
    isKnockback_ = true;
    knockbackTimer_ = config_.combat.knockbackDuration;
    knockbackDirection_ = knockbackDirection;
    velocity_.y = config_.combat.knockbackJumpForce;
    isGrounded_ = false;

    // ノックバック前の移動向きを保存
    if (railMover_) {
      savedFacingDirection_ = railMover_->GetMoveDirection();
    }

    // アタック中などの特殊状態を解除して通常行動に戻す
    TransitionBehavior(BehaviorType::Root);
  }
}

bool Player::TryReceiveEnemyAttack(int knockbackDirection) {
  if (!isAlive_ || isInvincible_ || isTutorialInvincible_ || isLockOnRushing_ ||
      IsAttacking() || IsAttackHitboxActive()) {
    return false;
  }
  if (hitInvincibilityTimer_ > 0.0f || actionInvincibilityTimer_ > 0.0f) {
    return false;
  }

  playHundle_ = Audio::GetInstance()->PlayAudio(damageSE_, false, 0.75f);
  if (scene_) {
    scene_->RequestCameraShake();
  }
  TakeDamage(knockbackDirection);
  return true;
}

void Player::HandleAlive() {
  if (hitPoints_.IsEmpty()) {
    isAlive_ = false;
  }
}

void Player::ImGuiDrawDebugInfo() {
#ifdef USE_IMGUI
  EditorManager::GetInstance()->RegisterInspectorItem("Player", "Player", "Scene Objects", [this]() {
  if (object_) {
    if (ImGui::CollapsingHeader("Transform (時間停止中も編集可)", ImGuiTreeNodeFlags_DefaultOpen)) {
      Vector3 pos = object_->GetTranslate();
      Vector3 rot = object_->GetRotate();
      Vector3 scl = object_->GetScale();
      bool changed = false;
      if (ImGui::DragFloat3("Translate", &pos.x, 0.05f)) {
        object_->SetTranslate(pos);
        worldY_ = pos.y;
        changed = true;
      }
      if (ImGui::DragFloat3("Rotate", &rot.x, 0.02f)) {
        object_->SetRotate(rot);
        changed = true;
      }
      if (ImGui::DragFloat3("Scale", &scl.x, 0.02f)) {
        object_->SetScale(scl);
        changed = true;
      }
      if (changed) {
        object_->Update();
      }
    }
  }
  ImGui::Text("Rail Progress: %.2f", railMover_->GetProgress());
  Vector3 pos = object_->GetTranslate();
  ImGui::Text("Position: (%.2f, %.2f, %.2f)", pos.x, pos.y, pos.z);
  ImGui::Text("Velocity: (%.2f, %.2f, %.2f)", velocity_.x, velocity_.y,
              velocity_.z);

  ImGui::Separator();
  ImGui::Text("--- Player States ---");

  ImGui::Text("Base State: %s", stateHolder_.GetName());

  if (IPlayerBehavior *behavior = GetBehavior()) {
    ImGui::Text("Behavior: %s", behavior->GetName());
  } else {
    ImGui::Text("Behavior: None");
  }

  const char *moveStateStr = "Idle";
  if (moveState_ == MoveState::Walk)
    moveStateStr = "Walk";
  else if (moveState_ == MoveState::Dash)
    moveStateStr = "Dash (Running)";
  ImGui::Text("Move State: %s (Dashing: %s)", moveStateStr,
              isDashing_ ? "YES" : "NO");
  ImGui::Text("Current Speed: %.1f m/s", isDashing_
                                             ? config_.movement.dashSpeed
                                             : config_.movement.walkSpeed);
  ImGui::Separator();

  if (isKnockback_) {
    ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f),
                       "STATUS: KNOCKBACK! (Timer: %.2f)", knockbackTimer_);
  } else if (isDamaged_) {
    ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f),
                       "STATUS: INVINCIBLE / DAMAGED!");
  } else {
    ImGui::Text("STATUS: Normal");
  }

  ImGui::Text("Hit Points: %d", hitPoints_.GetCurrent());
  ImGui::ProgressBar(hitInvincibilityTimer_ /
                         config_.combat.hitInvincibilityDuration,
                     ImVec2(0, 0), "Hit Timer");

  ImGui::Separator();
  ImGui::Text("--- Disposable Weapon Debug ---");
  DrawDisposableWeaponDebugUI();

  ImGui::Separator();
  ImGui::Text("--- Config File Actions ---");
  if (ImGui::Button("💾 Save Config to JSON")) {
    SaveConfig();
  }
  ImGui::SameLine();
  if (ImGui::Button("🔄 Reload from JSON")) {
    LoadConfig();
    ApplyColliderConfig();
  }

  ImGui::Separator();
  ImGui::Text("--- Movement Parameters ---");
  ImGui::SliderFloat("Walk Speed", &config_.movement.walkSpeed, 1.0f, 20.0f,
                     "%.1f m/s");
  ImGui::SliderFloat("Dash Speed", &config_.movement.dashSpeed, 2.0f, 40.0f,
                     "%.1f m/s");
  ImGui::SliderFloat("Gravity", &config_.movement.gravity, -120.0f, -10.0f,
                     "%.1f");
  ImGui::SliderFloat("Jump Accel", &config_.movement.jumpAcceleration, 5.0f,
                     50.0f, "%.1f");
  ImGui::SliderFloat("Coyote Time", &config_.movement.coyoteDuration, 0.01f,
                     0.5f, "%.2f s");
  ImGui::SliderFloat("Jump Buffer", &config_.movement.jumpBufferDuration, 0.01f,
                     0.5f, "%.2f s");
  ImGui::SliderFloat("Max Step Height", &config_.movement.maxStepHeight, 0.05f,
                     1.0f, "%.2f m");
  ImGui::SliderFloat("Ground Snap Dist", &config_.movement.groundSnapDistance,
                     0.1f, 3.0f, "%.2f m");
  ImGui::SliderFloat("Max Slope Cos", &config_.movement.maxSlopeCos, 0.2f,
                     0.95f, "%.2f");
  ImGui::SliderFloat("Landing Stagger Duration",
                     &config_.movement.landingStaggerDuration, 0.0f, 0.5f,
                     "%.2f s");
  ImGui::SliderFloat("Landing Stagger Min Speed",
                     &config_.movement.landingStaggerMinFallSpeed, 1.0f, 25.0f,
                     "%.1f m/s");
  ImGui::SliderFloat("Landing Speed Mult",
                     &config_.movement.landingSpeedMultiplier, 0.0f, 1.0f,
                     "%.2f");

  ImGui::Separator();
  ImGui::Text("--- Combat Parameters ---");
  ImGui::SliderFloat("Invincibility Duration",
                     &config_.combat.hitInvincibilityDuration, 0.1f, 5.0f,
                     "%.2f s");
  ImGui::SliderFloat("Knockback Duration", &config_.combat.knockbackDuration,
                     0.05f, 1.0f, "%.2f s");
  ImGui::SliderFloat("Knockback Speed", &config_.combat.knockbackSpeed, 1.0f,
                     25.0f, "%.1f m/s");
  ImGui::SliderFloat("Knockback Jump Force", &config_.combat.knockbackJumpForce,
                     1.0f, 20.0f, "%.1f");

  ImGui::Separator();
  ImGui::Text("--- Squash & Stretch (Juice) ---");
  ImGui::SliderFloat("Jump Stretch", &config_.juice.jumpStretchIntensity, 0.05f,
                     0.60f, "%.2f");
  ImGui::SliderFloat("Jump Duration", &config_.juice.jumpStretchDuration, 0.05f,
                     0.50f, "%.2f s");
  ImGui::SliderFloat("Land Squash Max", &config_.juice.landSquashIntensityMax,
                     0.05f, 0.60f, "%.2f");
  ImGui::SliderFloat("Land Duration", &config_.juice.landSquashDuration, 0.05f,
                     0.50f, "%.2f s");
  if (ImGui::Button("Test Jump Stretch")) {
    TriggerSquashStretch(config_.juice.jumpStretchIntensity,
                         config_.juice.jumpStretchDuration);
  }
  ImGui::SameLine();
  if (ImGui::Button("Test Land Squash")) {
    TriggerSquashStretch(-config_.juice.landSquashIntensityMax,
                         config_.juice.landSquashDuration);
  }

  ImGui::Separator();
  ImGui::Text("--- Slide Action Settings ---");
  ImGui::SliderFloat("Slide Duration", &config_.slide.duration, 0.1f, 1.5f,
                     "%.2f s");
  ImGui::SliderFloat("Slide Initial Speed", &config_.slide.initialSpeed, 5.0f,
                     40.0f, "%.1f m/s");
  ImGui::SliderFloat("Slide Invincibility After",
                     &config_.slide.invincibilityAfter, 0.0f, 1.0f, "%.2f s");

  ImGui::Separator();
  ImGui::Text("--- Hover Jump Settings ---");
  ImGui::SliderFloat("Hover Max Duration", &config_.hover.maxDuration, 0.5f,
                     6.0f, "%.2f s");
  ImGui::SliderFloat("Hover Ascend Speed", &config_.hover.ascendSpeed, 1.0f,
                     12.0f, "%.2f m/s");
  ImGui::SliderFloat("Hover Max Total Height", &config_.hover.maxTotalHeight,
                     2.0f, 12.0f, "%.2f m");
  ImGui::SliderFloat("Hover Hold Trigger", &config_.hover.holdTriggerDuration,
                     0.05f, 0.6f, "%.2f s");
  ImGui::SliderFloat("Hover Trigger Max VelY", &config_.hover.triggerMaxVelY,
                     -10.0f, 15.0f, "%.1f m/s");

  ImGui::Separator();
  ImGui::Text("--- Guard Form Settings ---");
  ImGui::SliderFloat("Guard Max Duration", &config_.guard.maxDuration, 0.5f,
                     8.0f, "%.2f s");
  ImGui::SliderFloat("Bash Duration", &config_.guard.bashDuration, 0.1f, 1.0f,
                     "%.2f s");
  ImGui::SliderFloat("Bash Speed", &config_.guard.bashSpeed, 5.0f, 40.0f,
                     "%.1f m/s");
  ImGui::SliderFloat("Guard Invincibility After",
                     &config_.guard.invincibilityAfter, 0.0f, 1.0f, "%.2f s");

  ImGui::Separator();
  ImGui::Text("--- Melee Attack Settings ---");
  ImGui::SliderFloat("Windup Duration", &config_.attackAction.windupDuration,
                     0.0f, 0.3f, "%.2f s");
  ImGui::SliderFloat("Strike Duration", &config_.attackAction.rushDuration,
                     0.05f, 0.5f, "%.2f s");
  ImGui::SliderFloat("Recovery Duration",
                     &config_.attackAction.recoveryDuration, 0.02f, 0.5f,
                     "%.2f s");
  ImGui::SliderFloat("Step Speed Multiplier",
                     &config_.attackAction.rushSpeedMultiplier, 0.2f, 3.0f,
                     "%.2f");
  ImGui::SliderFloat("Attack Invincibility After",
                     &config_.attackAction.invincibilityAfter, 0.0f, 1.0f,
                     "%.2f s");
  ImGui::SliderFloat("Fist Strike Reach Z",
                     &config_.attackAction.fistStrikeReachZ, 0.3f, 2.5f,
                     "%.2f m");
  ImGui::SliderFloat3("Fist Strike Scale",
                      &config_.attackAction.fistStrikeScale.x, 1.0f, 4.0f,
                      "%.2f");
  ImGui::SliderFloat("Attack Lean Pitch",
                     &config_.attackAction.attackLeanPitch, 0.0f, 1.0f,
                     "%.2f rad");
  ImGui::SliderFloat("Attack Twist Yaw",
                     &config_.attackAction.attackTwistYaw, -1.0f, 1.2f,
                     "%.2f rad");
  ImGui::SliderFloat("Attack Body Forward",
                     &config_.attackAction.attackBodyForwardOffset, 0.0f, 0.6f,
                     "%.2f m");

  ImGui::Separator();
  ImGui::Text("--- Rapid Fire (Machine Gun) Settings ---");
  ImGui::SliderFloat("Fire Interval", &config_.rapidFire.fireInterval, 0.03f,
                     0.50f, "%.2f s");
  ImGui::SliderFloat("Bullet Speed", &config_.rapidFire.bulletSpeed, 0.10f,
                     1.50f, "%.2f");
  ImGui::SliderFloat("Bullet Spread Y", &config_.rapidFire.bulletSpreadY, 0.0f,
                     0.20f, "%.3f");

  ImGui::Separator();
  ImGui::Text("--- Drop Through Settings ---");
  ImGui::SliderFloat("Drop Through Ignore Duration",
                     &config_.dropThrough.duration, 0.1f, 1.0f, "%.2f s");
  ImGui::SliderFloat("Drop Through Down Velocity",
                     &config_.dropThrough.downVelocity, -20.0f, -1.0f,
                     "%.1f m/s");

  ImGui::Separator();
  ImGui::Text("--- Ground & Raycast Settings ---");
  ImGui::SliderFloat("Height Offset", &config_.collider.heightOffset, -0.5f,
                     1.0f, "%.3f m");
  ImGui::SliderFloat("Wall Ray Height", &config_.collider.wallRayHeight, 0.1f,
                     1.2f, "%.3f m");
  ImGui::SliderFloat("Model Wall Radius", &config_.collider.modelRadius, 0.05f,
                     1.0f, "%.3f m");

  ImGui::Separator();
  ImGui::Text("--- Sphere Collider Settings ---");
  if (ImGui::SliderFloat("Collider Radius", &config_.collider.radius, 0.1f,
                         1.5f, "%.3f m") ||
      ImGui::SliderFloat("Head Offset Y", &config_.collider.headOffsetY, 0.5f,
                         2.0f, "%.3f m") ||
      ImGui::SliderFloat("Head Radius", &config_.collider.headRadius, 0.1f,
                         0.8f, "%.3f m") ||
      ImGui::SliderFloat("Body Offset Y", &config_.collider.bodyOffsetY, 0.1f,
                         1.5f, "%.3f m") ||
      ImGui::SliderFloat("Body Radius", &config_.collider.bodyRadius, 0.1f,
                         0.8f, "%.3f m")) {
    ApplyColliderConfig();
  }

  ImGui::Separator();
  ImGui::Text("--- Attack AABB Hitbox Settings ---");
  ImGui::Checkbox("Debug: Force Enable Hitbox", &debugForceAttackHitbox_);
  ImGui::Text("Active: %s", IsAttackHitboxActive() ? "YES (Attacking!)" : "NO");
  if (ImGui::SliderFloat("Attack Offset Y", &config_.collider.attackOffsetY,
                         -0.5f, 1.5f, "%.3f m") ||
      ImGui::SliderFloat("Attack Offset Forward",
                         &config_.collider.attackOffsetForward, 0.2f, 2.5f,
                         "%.3f m") ||
      ImGui::SliderFloat3("Attack Box HalfSize (X,Y,Z)",
                          &config_.collider.attackHalfSize.x, 0.1f, 2.0f,
                          "%.2f m")) {
    ApplyColliderConfig();
  }

  ImGui::Separator();
  ImGui::Text("--- Raycast Info ---");
  for (const CollisionRayInfo &rayInfo : rayList_) {
    if (rayInfo.isColide) {
      ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "[%s] Hit! Dist: %.2f",
                         rayInfo.name.c_str(), rayInfo.distance);
    } else {
      ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "[%s] No Hit",
                         rayInfo.name.c_str());
    }
  }

  },
  [this]() { return object_ ? object_->IsVisible() : true; },
  [this](bool v) { if (object_) object_->SetVisible(v); });
#endif
}

void Player::ChangeState(std::unique_ptr<IPlayerState> newState) {
  stateHolder_.Change(this, std::move(newState));
}

void Player::ChangeBehavior(std::unique_ptr<IPlayerBehavior> newBehavior) {
  if (IPlayerState *state = stateHolder_.Get()) {
    state->ChangeBehavior(this, std::move(newBehavior));
  }
}

bool Player::TransitionBehavior(BehaviorType type) {
  if (IPlayerState *state = stateHolder_.Get()) {
    if (IPlayerFactory *factory = state->GetFactory()) {
      state->ChangeBehavior(this, factory->CreateBehavior(type));
      return true;
    }
  }
  return false;
}

void Player::OnCollision(GameObject *other) {
  if (!other || isInvincible_)
    return;

  if (other->GetCategory() == CollisionCategory::kEnemy) {
    Enemy *enemy = dynamic_cast<Enemy *>(other);
    if (!enemy)
      return;

    // ロックオン急接近移動中に敵に触れたら、ダメージを受けずに攻撃フェーズ移行を通知する
    if (isLockOnRushing_) {
      if (!enemy->IsDead()) {
        touchedEnemyDuringRush_ = enemy;
      }
      return;
    }

    // プレイヤーが攻撃中、または攻撃ヒットボックス展開中は接触ダメージを受けない
    // （敵への攻撃ヒット処理は Enemy::OnCollision
    // 側で厳密にAABB交差判定を行って通知する）
    if (IsAttacking() || IsAttackHitboxActive()) {
      return;
    }

    // 敵が通常状態の場合、ダメージおよびノックバック
    if (enemy->CanDamagePlayer()) {
      if (hitInvincibilityTimer_ <= 0.0f && actionInvincibilityTimer_ <= 0.0f) {
        // レール上の位置関係からノックバック方向を決定
        int knockDir = -1;
        float playerDist = GetCurrentDistance();
        float enemyDist = enemy->GetCurrentDistance();
        if (playerDist < enemyDist) {
          knockDir = -1; // プレイヤーが手前 → 手前側(後退)へノックバック
        } else if (playerDist > enemyDist) {
          knockDir = 1; // プレイヤーが奥 → 奥側(前進)へノックバック
        } else {
          // 同一地点の場合はプレイヤーの移動向きの逆方向
          knockDir = (GetMoveDirection() == 1) ? -1 : 1;
        }
        playHundle_ = Audio::GetInstance()->PlayAudio(damageSE_, false, 0.75f);

        if (scene_) {
          scene_->RequestCameraShake();
        }

        TakeDamage(knockDir);
      }
    }
  } else if (other->GetCategory() == CollisionCategory::kEnemyProjectile) {
    // ロックオン急接近中や無敵時間中は敵弾のダメージを受けない
    if (isLockOnRushing_ || hitInvincibilityTimer_ > 0.0f ||
        actionInvincibilityTimer_ > 0.0f) {
      return;
    }

    int knockDir = (GetMoveDirection() == 1) ? -1 : 1;
    if (auto *proj = dynamic_cast<Projectile *>(other)) {
      if (proj->GetRailMover()) {
        float playerDist = GetCurrentDistance();
        float bulletDist = proj->GetRailMover()->GetCurrentDistance();
        knockDir = (playerDist < bulletDist) ? -1 : 1;
      }
    }

    playHundle_ = Audio::GetInstance()->PlayAudio(damageSE_, false, 0.75f);
    if (scene_) {
      scene_->RequestCameraShake();
    }
    TakeDamage(knockDir);
  }
}

Vector3 Player::GetDirection() const {
  return railMover_->GetCurrentDirection();
}
int Player::GetMoveDirection() const {
  return int(railMover_->GetMoveDirection());
}
void Player::SetFacingDirection(int dir) {
  if (railMover_) {
    railMover_->SetMoveDirection((dir >= 0) ? RailMover::MoveDirection::Forward
                                            : RailMover::MoveDirection::Backward);
  }
}

const char *Player::GetStateName() const {
  return stateHolder_.GetName("NoState");
}

const char *Player::GetBehaviorName() const {
  const IPlayerBehavior *behavior = GetBehavior();
  return behavior ? behavior->GetName() : "NoBehavior";
}

void Player::SetScene(Scene *scene) { scene_ = scene; }

void Player::SetAttackHitboxActive(bool active) {
  isAttackHitboxActive_ = active;
  if (attackCollider_) {
    attackCollider_->SetCollide(IsAttackHitboxActive());
  }
}

bool Player::IsAttackHitboxActive() const {
  return isAttackHitboxActive_ || debugForceAttackHitbox_;
}

bool Player::IsAttacking() const {
  if (const IPlayerBehavior *behavior = GetBehavior()) {
    return behavior->IsAttacking();
  }
  return false;
}

bool Player::TryConsumeMeleeHit(Enemy *candidate) {
  if (hasHitCurrentMeleeAttack_ || !candidate) {
    return false;
  }
  Enemy *lockedTarget = lockOn_.GetLockedTarget();
  // ロックオン対象が生存していて攻撃ヒットボックス内にいる場合、他ターゲットにヒット枠を譲らせる
  if (lockedTarget && !lockedTarget->IsDead() && candidate != lockedTarget &&
      attackCollider_ && lockedTarget->GetCollider()) {
    if (attackCollider_->Intersects(*lockedTarget->GetCollider())) {
      return false;
    }
  }
  hasHitCurrentMeleeAttack_ = true;
  return true;
}

void Player::OnAttackHit(GameObject *target) {
  meleeHitCount_++;
  velocity_.x = 0.0f;
  velocity_.z = 0.0f;

  // 近接攻撃ヒット時は無敵余韻を付与（ヒットボックス自体は打撃フェーズ終了まで表示・維持する）
  TriggerInvincibility(config_.combat.meleeHitInvincibilityDuration);

  // ロックオン近接がヒットした際、接近範囲(rushMaxRange)内に別の生存中の敵がいればスロー発動＆次の敵へロックオン
  if (isDashAttackActive_ || IsLockOnActive()) {
    GameScene *gameScene = GetSceneAs<GameScene>();
    if (gameScene && camera_) {
      const Vector3 myPos = GetWorldPosition();
      const float chainRangeSq =
          config_.lockOn.rushMaxRange * config_.lockOn.rushMaxRange;
      Enemy *nextTarget = nullptr;
      float bestDistSq = chainRangeSq;

      for (const std::unique_ptr<Enemy> &enemyPtr : gameScene->GetEnemies()) {
        Enemy *enemy = enemyPtr.get();
        if (!enemy || enemy == target || enemy->IsDead()) {
          continue;
        }
        Vector3 ePos = enemy->GetWorldPosition();
        if (!IsWorldPosInCamera(ePos, config_.lockOn.cameraNdcMargin)) {
          continue;
        }
        Vector3 diff = ePos - myPos;
        float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
        if (distSq <= bestDistSq) {
          bestDistSq = distSq;
          nextTarget = enemy;
        }
      }

      if (nextTarget) {
        lockOn_.SetLockedTarget(nextTarget);
        lockOn_.TriggerAcquireAnim();
        TriggerAutoLockOn(1.5f);
        gameScene->TriggerSlowMotion(0.65f, 0.32f, 0.30f, 0.55f);
      } else {
        // 接近範囲内に次の敵がいなければロックオン解除してコンボ終了
        CancelLockOn();
      }
    }
  }
}

void Player::TriggerSquashStretch(float intensityY, float duration) {
  animator_.TriggerSquashStretch(intensityY, duration);
}

void Player::UpdateSquashStretch() {
  animator_.UpdateSquashStretch(object_.get(), isGrounded_, velocity_.y,
                                config_.collider.heightOffset, deltaTime_);
}

Vector3 Player::GetMainWeaponMuzzleWorldPosition() const {
  const MainWeaponSpec &wSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentMainWeapon();
  if (weaponObject_) {
    Vector3 rot = weaponObject_->GetRotate();
    float cosPitch = std::cos(rot.x);
    Vector3 muzzleDir = {
        std::sin(rot.y) * cosPitch,
        -std::sin(rot.x),
        std::cos(rot.y) * cosPitch
    };
    return weaponObject_->GetTranslate() + muzzleDir * (wSpec.scale.z * 0.5f);
  }
  return GetWorldPosition();
}

void Player::ApplyCustomEquipment() {
  const MainWeaponSpec &wSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentMainWeapon();
  if (weaponObject_) {
    weaponObject_->SetModel(wSpec.modelName);
    weaponObject_->SetTexture(wSpec.texturePath);
    weaponObject_->SetModelColor(wSpec.color);
    weaponObject_->SetScale(wSpec.scale);
  }

  const LegPartSpec &legSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  if (rightFootArmorObj_) {
    rightFootArmorObj_->SetModel(legSpec.modelName);
    rightFootArmorObj_->SetTexture(legSpec.texturePath);
    rightFootArmorObj_->SetModelColor(legSpec.color);
    rightFootArmorObj_->SetScale(legSpec.scale);
  }
  if (leftFootArmorObj_) {
    leftFootArmorObj_->SetModel(legSpec.modelName);
    leftFootArmorObj_->SetTexture(legSpec.texturePath);
    leftFootArmorObj_->SetModelColor(legSpec.color);
    leftFootArmorObj_->SetScale(legSpec.scale);
  }
}

void Player::ResetShootCooldown() {
  const MainWeaponSpec &wSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentMainWeapon();
  shootCooldownTimer_ = wSpec.fireInterval;
  shootSlowdownTimer_ = config_.rapidFire.shootSlowdownDuration;
  shootRecoilTimer_ = config_.rapidFire.shootRecoilDuration;

  shootHeat_ += wSpec.heatPerShot;
  if (shootHeat_ >= config_.rapidFire.maxHeat) {
    shootHeat_ = config_.rapidFire.maxHeat;
    isShootOverheated_ = true;
  }
}

void Player::StartAttackAnimation() { animator_.StartAttackAnimation(); }

void Player::StopAttackAnimation() { animator_.StopAttackAnimation(); }

void Player::UpdateSubPartAnimation() {
  PlayerAnimator::SubPartUpdateContext ctx;
  ctx.object = object_.get();
  ctx.attackConfig = &config_.attackAction;
  ctx.deltaTime = deltaTime_;
  ctx.isGrounded = isGrounded_;
  ctx.isWalking = (moveState_ == MoveState::Walk);
  ctx.isDashing = (moveState_ == MoveState::Dash);
  ctx.isIdle = (moveState_ == MoveState::Idle);
  ctx.isDashStepActive = isDashStepActive_;
  ctx.isShootingStance = IsShootingStance();
  ctx.shootRecoilTimer = shootRecoilTimer_;
  ctx.hasDisposableWeapon = disposableWeapon_.HasWeapon();
  ctx.disposableRecoilTimer = disposableWeapon_.GetRecoilTimer();
  ctx.discardAnimTimer = disposableWeapon_.GetDiscardAnimTimer();
  ctx.acquireAnimTimer = disposableWeapon_.GetAcquireAnimTimer();
  animator_.UpdateSubPartAnimation(ctx);
}

void Player::BindDefaultSubParts(Object3d *obj) {
  PlayerAnimator::BindDefaultSubParts(obj);
}

void Player::ApplySubPartWalkAnimation(Object3d *obj, const Vector3 &basePos,
                                       const Vector3 &baseRotate,
                                       float &animTimer, float deltaTime,
                                       bool isDashing, bool isIdle) {
  PlayerAnimator::ApplySubPartWalkAnimation(obj, basePos, baseRotate, animTimer,
                                            deltaTime, isDashing, isIdle);
}

void Player::ApplySubPartDownPose(Object3d *obj) {
  PlayerAnimator::ApplySubPartDownPose(obj);
}

bool Player::IsWorldPosInCamera(const Vector3 &worldPos,
                                  float ndcMargin) const {
  return lockOn_.IsWorldPosInCamera(camera_, worldPos, ndcMargin);
}

void Player::ToggleManualLockOn() {
  lockOn_.ToggleManual(isDashAttackActive_);
}

void Player::CancelLockOn() { lockOn_.Cancel(); }

void Player::TriggerAutoLockOn(float duration) {
  lockOn_.TriggerAuto(duration);
}

void Player::TryTriggerNearEnemyDodgeSlow() {
  GameScene *gameScene = GetSceneAs<GameScene>();
  if (!gameScene || gameScene->IsSlowMotionCooldownActive()) {
    return;
  }

  const Vector3 myPos = GetWorldPosition();
  const float nearEnemyRadius = config_.combat.nearEnemyDodgeSlowRadius;
  const float nearEnemyRadiusSq = nearEnemyRadius * nearEnemyRadius;
  for (const std::unique_ptr<Enemy> &enemyPtr : gameScene->GetEnemies()) {
    Enemy *enemy = enemyPtr.get();
    if (!enemy || enemy->IsDead()) {
      continue;
    }
    Vector3 diff = enemy->GetWorldPosition() - myPos;
    float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
    if (distSq <= nearEnemyRadiusSq) {
      gameScene->TriggerSlowMotion(config_.combat.dodgeSlowDuration,
                                   config_.combat.dodgeSlowTimeScale,
                                   config_.combat.dodgeSlowFadeIn,
                                   config_.combat.dodgeSlowFadeOut);
      break;
    }
  }
}

void Player::UpdateLockOnTarget() {
  lockOn_.UpdateTarget(GetSceneAs<GameScene>(), camera_, config_.lockOn,
                       GetWorldPosition(), GetDirection(), GetMoveDirection(),
                       isAlive_, isDashAttackActive_, isLockOnRushing_,
                       deltaTime_);
}

void Player::UpdateLockOnCursor() {
  lockOn_.UpdateCursor(camera_, config_.lockOn, isAlive_, isDashing_,
                       isDashAttackActive_, deltaTime_);
}

void Player::DrawUI() { lockOn_.DrawUI(); }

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

void Player::AcquireDisposableWeapon(DisposableWeaponType type, int ammo) {
  disposableWeapon_.Acquire(type, ammo);
  TriggerSquashStretch(0.16f, 0.28f);
  PlayPickupSE();
  // 取得直後にプレイヤーの左手の定位置へトランスフォームを同期する
  disposableWeapon_.UpdateVisualTransform(
      object_.get(), animator_.GetLeftHandAnim(), animator_.GetDisplayAngle(),
      animator_.GetLockOnLookPitch());
}

void Player::DiscardDisposableWeapon() {
  disposableWeapon_.Discard(*this, animator_.GetLeftHandAnim(), currentAngle_);
}

void Player::UseDisposableWeapon() {
  disposableWeapon_.Use(*this, config_.rapidFire, animator_.GetLeftHandAnim(),
                        currentAngle_);
}

void Player::UpdateDisposableWeapon() {
  disposableWeapon_.Update(deltaTime_);
}

void Player::DrawDisposableWeaponDebugUI() {
  disposableWeapon_.DrawDebugUI(*this, animator_.GetLeftHandAnim(),
                                currentAngle_);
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
