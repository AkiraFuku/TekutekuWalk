#include "Player.h"
#include "Animation.h"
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

Vector3 Player::GetCenterPosition() const {
  if (object_) {
    return object_->GetTranslate();
  }
  return {0.0f, 0.0f, 0.0f};
}

void Player::SetCamera(Camera *camera) {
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

void Player::SetPosition(const Vector3 &position) {
  if (object_) {
    object_->SetTranslate(position);
  }
}

void Player::AddPosition(const Vector3 &delta) {
  if (object_) {
    object_->SetTranslate(object_->GetTranslate() + delta);
  }
}

void Player::SetTransform(const EulerTransform &transform) {
  if (object_) {
    object_->SetScale(transform.scale);
    object_->SetRotate(transform.rotate);
    object_->SetTranslate(transform.translate);
  }
}

EulerTransform Player::GetTransform() const {
  if (object_) {
    return {object_->GetScale(), object_->GetRotate(), object_->GetTranslate()};
  }
  return {};
}

void Player::SetLockOnRushing(bool rushing) {
  isLockOnRushing_ = rushing;
  if (!rushing) {
    touchedEnemyDuringRush_ = nullptr;
  }
}

Enemy *Player::ConsumeRushTouchedEnemy() {
  Enemy *e = touchedEnemyDuringRush_;
  touchedEnemyDuringRush_ = nullptr;
  return e;
}

void Player::SetDashStepActive(bool active) {
  isDashStepActive_ = active;
  if (!active) {
    dashStepProgress_ = 0.0f;
  }
}

float Player::GetShootEnergyRatio() const {
  if (config_.rapidFire.maxHeat <= 0.0f) {
    return 1.0f;
  }
  return std::clamp(1.0f - (shootHeat_ / config_.rapidFire.maxHeat), 0.0f, 1.0f);
}

float Player::GetMeleeRecoveryRatio() const {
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

void Player::PlayHitSE() {
  playHundle_ = Audio::GetInstance()->PlayAudio(hitSE_, false, 1.0f);
}

void Player::PlayPickupSE() {
  if (pickupSE_ != 0) {
    playHundle_ = Audio::GetInstance()->PlayAudio(pickupSE_, false, 0.85f);
  }
}
