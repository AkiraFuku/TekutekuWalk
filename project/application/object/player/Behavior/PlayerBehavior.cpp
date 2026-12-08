#include "PlayerBehavior.h"
#include "Command.h"
#include "Enemy.h"
#include "IPlayerFactory.h"
#include "Player.h"
#include "PlayerAction.h"
#include "PlayerState.h"
#include "PlayerCustomizeManager.h"
#include "GameScene.h"
#include "GpuParticleManager.h"
#include <cmath>

using namespace F9Engine;


namespace {
bool HandleAttackOrDropCommand(Player *player, IPlayerState *state,
                               IPlayerFactory *factory, CommandType type) {
  if (type == CommandType::DropWeapon) {
    player->DiscardDisposableWeapon();
    return true;
  }
  if (type == CommandType::AttackHold) {
    if (!player->IsDashing() && player->HasDisposableWeapon()) {
      player->UseDisposableWeapon();
    }
    return true;
  }
  if (type == CommandType::Attack) {
    bool hasLockTarget = (player->GetLockedTarget() != nullptr &&
                          !player->GetLockedTarget()->IsDead());
    if (hasLockTarget) {
      state->ChangeBehavior(player,
                            factory->CreateBehavior(BehaviorType::LockOnRush));
      return true;
    }
    if (player->IsDashing()) {
      state->ChangeBehavior(player,
                            factory->CreateBehavior(BehaviorType::DashAttack));
      return true;
    }
    if (player->HasDisposableWeapon()) {
      player->UseDisposableWeapon();
      return true;
    }
    state->ChangeBehavior(player, factory->CreateBehavior(BehaviorType::Attack));
    return true;
  }
  return false;
}
} // namespace

// --- BehaviorRoot ---
void BehaviorRoot::Initialize(Player *player) {}

void BehaviorRoot::Update(Player *player) {
  (void)player;
  // レイキャスト・重力・レールトランスフォーム同期は Player::Update() で一元実行
}

void BehaviorRoot::Finalize(Player *player) {}

void BehaviorRoot::HandleInput(Player *player, ICommand *command) {
  if (!command)
    return;
  auto state = player->GetState();
  if (!state)
    return;

  CommandType type = command->GetType();

  if (type == CommandType::Dash) {
    if (!player->IsShootingStance()) {
      if (player->IsLandingStaggered()) {
        player->CancelLandingStagger();
      }
      player->SetDashing(true);
    }
    return;
  }

  if (type == CommandType::Move) {
    auto moveCmd = static_cast<MoveCommand *>(command);
    if (auto moveAction = state->GetMoveAction()) {
      static_cast<NormalMoveAction *>(moveAction)
          ->SetSpeed(moveCmd->GetSpeed());
      moveAction->Execute(player);
    }
    return;
  }

  // 移動中・待機中を問わずマシンガン連射が可能
  if (type == CommandType::Shoot) {
    if (auto shootAction = state->GetShootAction()) {
      shootAction->Execute(player);
    }
    return;
  }

  auto factory = state->GetFactory();
  if (!factory)
    return;

  if (type == CommandType::Slide) {
    if (player->IsGround()) {
      if (player->IsLandingStaggered()) {
        player->CancelLandingStagger();
      }
      auto slideCmd = static_cast<SlideCommand *>(command);
      int inputDir = slideCmd->GetInputDir();
      if (inputDir == 0) {
        state->ChangeBehavior(player,
                              factory->CreateBehavior(BehaviorType::BackStep));
      } else {
        player->SetFacingDirection(inputDir);
        state->ChangeBehavior(player,
                              factory->CreateBehavior(BehaviorType::Slide));
      }
      return;
    }
  }

  if (type == CommandType::Jump) {
    // JumpAction 経由で先行入力チャージ＆TryExecuteBufferedJump を一元実行
    if (auto jumpAction = state->GetJumpAction()) {
      jumpAction->Execute(player);
    } else {
      player->Jump();
    }
    return;
  }

  if (HandleAttackOrDropCommand(player, state, factory, type)) {
    return;
  }
}

// --- BehaviorAttack（ロボット近接格闘：構え → 踏み込みパンチ／パイル → 硬直）
// ---
void BehaviorAttack::Initialize(Player *player) {
  timer_ = 0.0f;
  isStrikePhase_ = false;
  attackDir_ = player->GetMoveDirection();
  player->ResetMeleeHit();
  player->SetAttackHitboxActive(false);
  player->StartAttackAnimation();

  auto state = player->GetState();
  if (state) {
    auto attackAction = state->GetAttackAction_();
    if (attackAction) {
      attackAction->Execute(player);
    }
  }
}

void BehaviorAttack::Update(Player *player) {
  auto state = player->GetState();
  const auto &config = player->GetConfig().attackAction;
  float dt = player->GetDeltaTime();
  timer_ += dt;

  float windupEnd = config.windupDuration;
  float strikeEnd = config.windupDuration + config.rushDuration;
  float totalDuration = strikeEnd + config.recoveryDuration;

  if (timer_ < windupEnd) {
    // Phase 1: 予備動作（装填・溜め）— 踏ん張って構える
    isStrikePhase_ = false;
    player->SetAttackHitboxActive(false);
  } else if (timer_ < strikeEnd) {
    // Phase 2: 踏み込み打撃（アームパンチ／パイルバンカー突き出し）
    if (!isStrikePhase_) {
      isStrikePhase_ = true;
      player->TriggerSquashStretch(0.15f, config.rushDuration);

      Vector3 forward = player->GetDirection() * (attackDir_ < 0 ? -1.0f : 1.0f);
      float len = std::sqrt(forward.x * forward.x + forward.y * forward.y + forward.z * forward.z);
      if (len > 1e-4f) {
        forward = forward / len;
      } else {
        forward = { 0.0f, 0.0f, 1.0f };
      }
      const auto &colCfg = player->GetConfig().collider;
      Vector3 emitPos = player->GetWorldPosition() + forward * (colCfg.attackOffsetForward * 0.45f);
      emitPos.y += colCfg.attackOffsetY;
      GpuParticleManager::GetInstance()->Emit("PlayerMelee", emitPos, forward);
    }
    // 打撃フェーズ中は常にヒットボックスを有効に維持する
    player->SetAttackHitboxActive(true);

    // ダッシュ体当たりではなく、設定倍率に応じたショートステップ移動
    float strikeProgress =
        (timer_ - windupEnd) / (std::max)(config.rushDuration, 0.001f);
    float stepFactor =
        1.0f - strikeProgress * 0.7f; // 踏み込み終わりに向けて減速
    player->Move(static_cast<float>(attackDir_) * config.rushSpeedMultiplier *
                 stepFactor);
  } else {
    // Phase 3: フォロースルー（排莢・硬直）— 攻撃判定を消してその場で止まる
    isStrikePhase_ = false;
    player->SetAttackHitboxActive(false);
  }

  if (timer_ >= totalDuration) {
    if (state) {
      if (auto factory = state->GetFactory()) {
        state->ChangeBehavior(player,
                              factory->CreateBehavior(BehaviorType::Root));
      }
    }
  }
}

void BehaviorAttack::Finalize(Player *player) {
  isStrikePhase_ = false;
  player->SetAttackHitboxActive(false);
  player->StopAttackAnimation();
  player->TriggerInvincibility(
      player->GetConfig().attackAction.invincibilityAfter);
}

void BehaviorAttack::HandleInput(Player *player, ICommand *command) {
  (void)player;
  (void)command;
}

// --- BehaviorDashAttack（突進打撃専用） ---
void BehaviorDashAttack::Initialize(Player *player) {
  timer_ = 0.0f;
  effectTimer_ = 0.0f;
  isStrikePhase_ = false;
  player->TriggerAutoLockOn(1.2f);
  lockOnTarget_ = player->GetLockedTarget();
  attackDir_ = player->GetMoveDirection();

  if (lockOnTarget_ && !lockOnTarget_->IsDead()) {
    Vector3 toTarget = lockOnTarget_->GetWorldPosition() - player->GetWorldPosition();
    Vector3 railFwd = player->GetDirection();
    float dot = toTarget.x * railFwd.x + toTarget.z * railFwd.z;
    attackDir_ = (dot >= 0.0f) ? 1 : -1;
    player->SetFacingDirection(attackDir_);
  }

  player->ResetMeleeHit();
  player->SetGravityScale(0.0f);
  player->SetVelocity({0.0f, 0.0f, 0.0f});
  player->SetDashAttackActive(true);
  player->SetAttackHitboxActive(false);
  player->StartAttackAnimation();

  auto state = player->GetState();
  if (state) {
    if (auto attackAction = state->GetAttackAction_()) {
      attackAction->Execute(player);
    }
  }
}

void BehaviorDashAttack::Update(Player *player) {
  auto state = player->GetState();
  const auto &config = player->GetConfig().dashAttack;
  float dt = player->GetDeltaTime();
  timer_ += dt;

  float windupEnd = config.windupDuration;
  float strikeEnd = windupEnd + config.rushDuration;
  float totalDuration = strikeEnd + config.recoveryDuration;

  if (timer_ < windupEnd) {
    isStrikePhase_ = false;
    player->SetAttackHitboxActive(false);
  } else if (timer_ < strikeEnd) {
    Vector3 forward =
        player->GetDirection() * (attackDir_ < 0 ? -1.0f : 1.0f);
    float len = std::sqrt(forward.x * forward.x + forward.y * forward.y +
                          forward.z * forward.z);
    if (len > 1e-4f) {
      forward = forward / len;
    } else {
      forward = {0.0f, 0.0f, 1.0f};
    }

    if (!isStrikePhase_) {
      isStrikePhase_ = true;
      effectTimer_ = 0.0f;
      player->TriggerSquashStretch(0.18f, config.rushDuration);

      const auto &colCfg = player->GetConfig().collider;
      Vector3 emitPos = player->GetWorldPosition() +
                        forward * (colCfg.attackOffsetForward * 0.45f);
      emitPos.y += colCfg.attackOffsetY;
      GpuParticleManager::GetInstance()->Emit("PlayerDashAttack", emitPos,
                                              forward);
    }

    effectTimer_ += dt;
    if (effectTimer_ >= 0.04f) {
      effectTimer_ = 0.0f;
      const auto &colCfg = player->GetConfig().collider;
      Vector3 emitPos = player->GetWorldPosition() +
                        forward * (colCfg.attackOffsetForward * 0.45f);
      emitPos.y += colCfg.attackOffsetY;
      GpuParticleManager::GetInstance()->Emit("PlayerDashAttack", emitPos,
                                              forward);

      Vector3 backDir = {-forward.x, -forward.y, -forward.z};
      Vector3 trailPos =
          player->GetWorldPosition() + Vector3{0.0f, -0.25f, 0.0f};
      GpuParticleManager::GetInstance()->Emit("PlayerDash", trailPos, backDir);
    }

    player->SetAttackHitboxActive(true);

    float strikeProgress =
        (timer_ - windupEnd) / (std::max)(config.rushDuration, 0.001f);
    float speedScale = (lockOnTarget_ != nullptr) ? 0.35f : 1.0f;
    float speedFactor = (1.0f - strikeProgress * 0.5f) * speedScale;
    player->MoveAtSpeed(static_cast<float>(attackDir_) * config.rushSpeed *
                        speedFactor);
  } else {
    isStrikePhase_ = false;
    player->SetAttackHitboxActive(false);
  }

  // OnAttackHit で次の敵へロックオンが切り替わった後にスロー未発動かつクールダウン完了ならスロー発動
  if (timer_ >= config.windupDuration) {
    Enemy *currentLocked = player->GetLockedTarget();
    if (currentLocked && !currentLocked->IsDead() && currentLocked != lockOnTarget_) {
      if (auto *gs = dynamic_cast<GameScene *>(player->GetScene())) {
        gs->TriggerSlowMotion(0.65f, 0.32f, 0.30f, 0.55f);
      }
    }
  }

  if (timer_ >= totalDuration) {
    if (state) {
      if (auto factory = state->GetFactory()) {
        BehaviorType next =
            player->IsGround() ? BehaviorType::Root : BehaviorType::Jump;
        state->ChangeBehavior(player, factory->CreateBehavior(next));
      }
    }
  }
}

void BehaviorDashAttack::Finalize(Player *player) {
  isStrikePhase_ = false;
  lockOnTarget_ = nullptr;
  player->SetGravityScale(1.0f);
  player->SetDashAttackActive(false);
  player->SetAttackHitboxActive(false);
  player->StopAttackAnimation();
  player->TriggerInvincibility(
      player->GetConfig().dashAttack.invincibilityAfter);
}

void BehaviorDashAttack::HandleInput(Player *player, ICommand *command) {
  if (!command || command->GetType() != CommandType::Attack) {
    return;
  }

  // 打撃フェーズ以降、次の生存中のロックオン対象がいれば硬直をキャンセルして LockOnRush へ連続突進
  const auto &config = player->GetConfig().dashAttack;
  if (isStrikePhase_ || timer_ >= config.windupDuration) {
    Enemy *nextTarget = player->GetLockedTarget();
    if (nextTarget && !nextTarget->IsDead() && nextTarget != lockOnTarget_) {
      if (auto *state = player->GetState()) {
        if (auto factory = state->GetFactory()) {
          state->ChangeBehavior(
              player, factory->CreateBehavior(BehaviorType::LockOnRush));
        }
      }
    }
  }
}

// --- BehaviorLockOnRush（ロックオン急接近移動：触れたら攻撃フェーズへ移行） ---
void BehaviorLockOnRush::Initialize(Player *player) {
  timer_ = 0.0f;
  effectTimer_ = 0.0f;
  player->TriggerAutoLockOn(1.2f);
  lockOnTarget_ = player->GetLockedTarget();
  rushDir_ = player->GetMoveDirection();

  if (!lockOnTarget_ || lockOnTarget_->IsDead()) {
    return;
  }

  Vector3 toTarget = lockOnTarget_->GetWorldPosition() - player->GetWorldPosition();
  Vector3 railFwd = player->GetDirection();
  float dot = toTarget.x * railFwd.x + toTarget.z * railFwd.z;
  rushDir_ = (dot >= 0.0f) ? 1 : -1;
  player->SetFacingDirection(rushDir_);
  player->SetGravityScale(0.0f);
  player->SetVelocity({0.0f, 0.0f, 0.0f});
  player->SetLockOnRushing(true);
}

void BehaviorLockOnRush::Update(Player *player) {
  auto state = player->GetState();
  auto factory = state ? state->GetFactory() : nullptr;
  const auto &lockCfg = player->GetConfig().lockOn;
  float dt = player->GetDeltaTime();
  timer_ += dt;

  // 1. 移動中に敵と接触（OnCollisionで検知）したら、その敵へ向いて即座に攻撃フェーズへ移行
  if (Enemy *touched = player->ConsumeRushTouchedEnemy()) {
    Vector3 toTouched = touched->GetWorldPosition() - player->GetWorldPosition();
    Vector3 railFwd = player->GetDirection();
    float dot = toTouched.x * railFwd.x + toTouched.z * railFwd.z;
    player->SetFacingDirection((dot >= 0.0f) ? 1 : -1);
    if (factory) {
      state->ChangeBehavior(player, factory->CreateBehavior(BehaviorType::DashAttack));
    }
    return;
  }

  // 2. ターゲットがいない／死亡していたらロックオンを解除して終了
  if (!lockOnTarget_ || lockOnTarget_->IsDead()) {
    player->CancelLockOn();
    if (factory) {
      BehaviorType next = player->IsGround() ? BehaviorType::Root : BehaviorType::Jump;
      state->ChangeBehavior(player, factory->CreateBehavior(next));
    }
    return;
  }

  Vector3 myPos = player->GetWorldPosition();
  Vector3 targetPos = lockOnTarget_->GetWorldPosition();
  Vector3 diff = targetPos - myPos;
  float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);

  // 3. 至近距離(triggerDistance)に到達したら攻撃フェーズへ移行
  if (dist <= lockCfg.triggerDistance) {
    if (factory) {
      state->ChangeBehavior(player, factory->CreateBehavior(BehaviorType::DashAttack));
    }
    return;
  }

  // 4. 接近範囲外・タイムアウト・壁衝突時はロックオンをキャンセルしてコンボ終了
  if (dist > lockCfg.rushMaxRange || timer_ >= lockCfg.rushMaxDuration ||
      (player->IsTouchingWall() && player->GetWallContactDir() == rushDir_)) {
    player->CancelLockOn();
    if (factory) {
      BehaviorType next = player->IsGround() ? BehaviorType::Root : BehaviorType::Jump;
      state->ChangeBehavior(player, factory->CreateBehavior(next));
    }
    return;
  }

  // 5. ターゲット方向へ高速移動＋トレイルエフェクト
  effectTimer_ += dt;
  if (effectTimer_ >= 0.03f) {
    effectTimer_ = 0.0f;
    Vector3 backDir = player->GetDirection() * (rushDir_ < 0 ? 1.0f : -1.0f);
    GpuParticleManager::GetInstance()->Emit("PlayerDash", myPos, backDir);
  }

  Vector3 railFwd = player->GetDirection();
  float horizSignedDist = diff.x * railFwd.x + diff.z * railFwd.z;
  rushDir_ = (horizSignedDist >= 0.0f) ? 1 : -1;
  player->SetFacingDirection(rushDir_);

  // 水平・垂直速度をターゲットへの直線比率で揃え、弧を描かず一直線に飛ぶようにする
  float safeDist = (std::max)(dist, 0.001f);
  float horizSpeedMag = lockCfg.rushSpeed * (std::abs(horizSignedDist) / safeDist);
  float vertSpeedMag = lockCfg.rushSpeed * (std::abs(diff.y) / safeDist);

  float stepHoriz = horizSpeedMag * dt;
  float moveSpeed = (std::abs(horizSignedDist) < stepHoriz && dt > 1e-5f)
                        ? (horizSignedDist / dt)
                        : (static_cast<float>(rushDir_) * horizSpeedMag);
  player->MoveAtSpeed(moveSpeed);
  player->MoveTowardWorldY(targetPos.y, vertSpeedMag, dt);
}

void BehaviorLockOnRush::Finalize(Player *player) {
  lockOnTarget_ = nullptr;
  player->SetLockOnRushing(false);
  player->SetGravityScale(1.0f);
}

void BehaviorLockOnRush::HandleInput(Player *player, ICommand *command) {
  (void)player;
  (void)command;
}

// --- BehaviorJump ---
void BehaviorJump::Initialize(Player *player) {
  // Jump への遷移は Player::TryExecuteBufferedJump() 内でジャンプ初速設定後に行われるため、
  // Initialize での再度の Jump() 呼び出し（二重遷移・先行入力タイマー再チャージ）は行わない
  (void)player;
  jumpHoldTimer_ = 0.0f;
  isJumpHeldThisFrame_ = false;
}

void BehaviorJump::Update(Player *player) {
  if (player->IsGround()) {
    // 着地時に先行入力が残っていれば即座に再ジャンプを実行
    if (player->TryExecuteBufferedJump()) {
      return;
    }
    if (auto state = player->GetState()) {
      if (auto factory = state->GetFactory()) {
        state->ChangeBehavior(player,
                              factory->CreateBehavior(BehaviorType::Root));
      }
    }
    return;
  }

  if (isJumpHeldThisFrame_) {
    jumpHoldTimer_ += player->GetDeltaTime();
    const auto &hoverCfg = player->GetConfig().hover;
    if (jumpHoldTimer_ >= hoverCfg.holdTriggerDuration &&
        player->IsHoverConditionMet()) {
      if (auto state = player->GetState()) {
        if (auto factory = state->GetFactory()) {
          isJumpHeldThisFrame_ = false;
          state->ChangeBehavior(player,
                                factory->CreateBehavior(BehaviorType::Hover));
          return;
        }
      }
    }
  } else {
    jumpHoldTimer_ = 0.0f;
  }
  isJumpHeldThisFrame_ = false;
}

void BehaviorJump::Finalize(Player *player) {}

void BehaviorJump::HandleInput(Player *player, ICommand *command) {
  if (!command)
    return;
  auto state = player->GetState();
  if (!state)
    return;

  CommandType type = command->GetType();

  if (type == CommandType::JumpHold) {
    isJumpHeldThisFrame_ = true;
    return;
  }

  if (type == CommandType::Dash) {
    if (!player->IsShootingStance()) {
      if (player->IsLandingStaggered()) {
        player->CancelLandingStagger();
      }
      player->SetDashing(true);
    }
    return;
  }

  if (type == CommandType::Move) {
    auto moveCmd = static_cast<MoveCommand *>(command);
    if (auto moveAction = state->GetMoveAction()) {
      static_cast<NormalMoveAction *>(moveAction)
          ->SetSpeed(moveCmd->GetSpeed());
      moveAction->Execute(player);
    }
    return;
  }

  // 空中でもマシンガン連射が可能
  if (type == CommandType::Shoot) {
    if (auto shootAction = state->GetShootAction()) {
      shootAction->Execute(player);
    }
    return;
  }

  auto factory = state->GetFactory();
  if (!factory)
    return;

  if (type == CommandType::Slide) {
    if (player->IsLandingStaggered()) {
      player->CancelLandingStagger();
    }
    state->ChangeBehavior(player,
                          factory->CreateBehavior(BehaviorType::Slide));
    return;
  }

  // 空中滞空中でもジャンプボタンの先行入力を受け付ける
  if (type == CommandType::Jump) {
    player->Jump();
    return;
  }

  if (HandleAttackOrDropCommand(player, state, factory, type)) {
    return;
  }
}

// --- BehaviorHover（ホバージャンプ：緩やかな上昇＆UIゲージ消費） ---
void BehaviorHover::Initialize(Player *player) {
  isJumpHeldThisFrame_ = true;
  effectTimer_ = 0.0f;
  player->SetHovering(true);
  player->SetGravityScale(0.0f);
  const auto &legSpec = PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  Vector3 vel = player->GetVelocity();
  vel.y = player->GetConfig().hover.ascendSpeed * legSpec.hoverAscendMult;
  player->SetVelocity(vel);

  Vector3 emitPos = player->GetWorldPosition() + Vector3{0.0f, -0.45f, 0.0f};
  GpuParticleManager::GetInstance()->Emit("PlayerHover", emitPos,
                                          {0.0f, -1.0f, 0.0f});
}

void BehaviorHover::Update(Player *player) {
  const float dt = player->GetDeltaTime();
  player->ConsumeHoverEnergy(dt);

  const auto &legSpec = PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  const auto &hoverCfg = player->GetConfig().hover;
  const float gainedHeight = player->GetWorldY() - player->GetJumpStartY();
  const bool reachedMaxHeight =
      (gainedHeight >= hoverCfg.maxTotalHeight * legSpec.hoverAscendMult);

  if (!isJumpHeldThisFrame_ || player->GetHoverEnergyRatio() <= 0.0f ||
      player->IsGround()) {
    if (auto state = player->GetState()) {
      if (auto factory = state->GetFactory()) {
        BehaviorType next =
            player->IsGround() ? BehaviorType::Root : BehaviorType::Jump;
        state->ChangeBehavior(player, factory->CreateBehavior(next));
        return;
      }
    }
  }

  effectTimer_ += dt;
  if (effectTimer_ >= 0.03f) {
    effectTimer_ = 0.0f;
    Vector3 emitPos = player->GetWorldPosition() + Vector3{0.0f, -0.45f, 0.0f};
    GpuParticleManager::GetInstance()->Emit("PlayerHover", emitPos,
                                            {0.0f, -1.0f, 0.0f});
  }

  Vector3 vel = player->GetVelocity();
  vel.y = reachedMaxHeight ? 0.0f : (hoverCfg.ascendSpeed * legSpec.hoverAscendMult);
  player->SetVelocity(vel);
  isJumpHeldThisFrame_ = false;
}

void BehaviorHover::Finalize(Player *player) {
  player->SetHovering(false);
  player->SetGravityScale(1.0f);
  Vector3 vel = player->GetVelocity();
  if (vel.y > 0.0f) {
    vel.y = 0.0f;
    player->SetVelocity(vel);
  }
}

void BehaviorHover::HandleInput(Player *player, ICommand *command) {
  if (!command)
    return;
  auto state = player->GetState();
  if (!state)
    return;

  CommandType type = command->GetType();

  if (type == CommandType::JumpHold) {
    isJumpHeldThisFrame_ = true;
    return;
  }

  if (type == CommandType::Dash) {
    if (!player->IsShootingStance()) {
      if (player->IsLandingStaggered()) {
        player->CancelLandingStagger();
      }
      player->SetDashing(true);
    }
    return;
  }

  if (type == CommandType::Move) {
    auto moveCmd = static_cast<MoveCommand *>(command);
    if (auto moveAction = state->GetMoveAction()) {
      static_cast<NormalMoveAction *>(moveAction)
          ->SetSpeed(moveCmd->GetSpeed());
      moveAction->Execute(player);
    }
    return;
  }

  if (type == CommandType::Shoot) {
    if (auto shootAction = state->GetShootAction()) {
      shootAction->Execute(player);
    }
    return;
  }

  auto factory = state->GetFactory();
  if (!factory)
    return;

  if (type == CommandType::Slide) {
    if (player->IsLandingStaggered()) {
      player->CancelLandingStagger();
    }
    state->ChangeBehavior(player,
                          factory->CreateBehavior(BehaviorType::Slide));
    return;
  }

  if (HandleAttackOrDropCommand(player, state, factory, type)) {
    return;
  }
}

// --- BehaviorSlide ---
void BehaviorSlide::Initialize(Player *player) {
  timer_ = 0.0f;
  effectTimer_ = 0.0f;
  slideDir_ = player->GetMoveDirection();
  player->SetInvincible(true); // スライディング中は無敵判定
  player->SetDashStepActive(true);
  player->TriggerAutoLockOn(1.2f);
  player->TryTriggerNearEnemyDodgeSlow();
}

void BehaviorSlide::Update(Player *player) {
  const auto &config = player->GetConfig().slide;
  // 時間経過とともに滑らかに減速（終盤も余速を維持して自然な停止に）
  float progress = (config.duration > 0.0f) ? (timer_ / config.duration) : 1.0f;
  player->SetDashStepProgress(progress);
  float speedFactor = (1.0f - progress * 0.65f);
  // 向き反転バグ（マイナス符号）と deltaTime 二重掛けを解消し、実速度(m/s)で前進
  player->MoveAtSpeed(float(slideDir_) * config.initialSpeed * speedFactor);

  const float dt = player->GetDeltaTime();
  effectTimer_ += dt;
  if (effectTimer_ >= 0.04f) {
    effectTimer_ = 0.0f;
    Vector3 backDir =
        player->GetDirection() * (slideDir_ < 0 ? 1.0f : -1.0f);
    float len = std::sqrt(backDir.x * backDir.x + backDir.y * backDir.y +
                          backDir.z * backDir.z);
    backDir = (len > 1e-4f) ? (backDir / len) : Vector3{0.0f, 0.0f, -1.0f};
    Vector3 emitPos = player->GetWorldPosition() + Vector3{0.0f, -0.35f, 0.0f};
    GpuParticleManager::GetInstance()->Emit("PlayerDash", emitPos, backDir);
  }

  timer_ += dt;
  if (timer_ >= config.duration) {
    auto state = player->GetState();
    if (state && state->GetFactory()) {
      state->ChangeBehavior(
          player, state->GetFactory()->CreateBehavior(BehaviorType::Root));
    }
  }
}

void BehaviorSlide::Finalize(Player *player) {
  player->SetInvincible(false);
  player->SetDashStepActive(false);
  player->TriggerInvincibility(
      player->GetConfig().slide.invincibilityAfter); // 終了後わずかな無敵余韻
}

void BehaviorSlide::HandleInput(Player *player, ICommand *command) {
  if (!command)
    return;
  // スライディング中にジャンプ入力でキャンセル可能（スライディングジャンプ）
  if (command->GetType() == CommandType::Jump) {
    player->Jump();
    return;
  }
  // スライディング中に攻撃入力でロックオン中なら LockOnRush、そうでなければ DashAttack へ
  if (command->GetType() == CommandType::Attack) {
    if (auto state = player->GetState()) {
      if (auto factory = state->GetFactory()) {
        player->SetDashing(true);
        bool hasLockTarget = (player->GetLockedTarget() != nullptr &&
                              !player->GetLockedTarget()->IsDead());
        BehaviorType nextType =
            hasLockTarget ? BehaviorType::LockOnRush : BehaviorType::DashAttack;
        state->ChangeBehavior(player, factory->CreateBehavior(nextType));
      }
    }
  }
}

// --- BehaviorBackStep（向いている方向を維持したまま後方へ素早く回避） ---
void BehaviorBackStep::Initialize(Player *player) {
  timer_ = 0.0f;
  effectTimer_ = 0.0f;
  facingDir_ = player->GetMoveDirection();
  stepDir_ = -facingDir_;
  player->SetInvincible(true);
  player->SetDashStepActive(true);
  player->TriggerAutoLockOn(1.2f);
  player->TryTriggerNearEnemyDodgeSlow();

  // 軽く後ろへ跳び退く
  Vector3 vel = player->GetVelocity();
  vel.y = player->GetConfig().backStep.jumpForce;
  player->SetVelocity(vel);
}

void BehaviorBackStep::Update(Player *player) {
  const auto &config = player->GetConfig().backStep;
  float progress = (config.duration > 0.0f) ? (timer_ / config.duration) : 1.0f;
  player->SetDashStepProgress(progress);
  float speedFactor = (1.0f - progress * 0.55f);

  player->MoveAtSpeed(float(stepDir_) * config.initialSpeed * speedFactor);
  // 移動による自動反転を防ぎ、元の向きを維持して後ろ向きに下がる
  player->SetFacingDirection(facingDir_);

  const float dt = player->GetDeltaTime();
  effectTimer_ += dt;
  if (effectTimer_ >= 0.04f) {
    effectTimer_ = 0.0f;
    Vector3 frontDir = player->GetDirection() * (facingDir_ < 0 ? -1.0f : 1.0f);
    float len = std::sqrt(frontDir.x * frontDir.x + frontDir.y * frontDir.y +
                          frontDir.z * frontDir.z);
    frontDir = (len > 1e-4f) ? (frontDir / len) : Vector3{0.0f, 0.0f, 1.0f};
    Vector3 emitPos = player->GetWorldPosition() + Vector3{0.0f, -0.35f, 0.0f};
    GpuParticleManager::GetInstance()->Emit("PlayerDash", emitPos, frontDir);
  }

  timer_ += dt;
  if (timer_ >= config.duration) {
    auto state = player->GetState();
    if (state && state->GetFactory()) {
      BehaviorType next =
          player->IsGround() ? BehaviorType::Root : BehaviorType::Jump;
      state->ChangeBehavior(player, state->GetFactory()->CreateBehavior(next));
    }
  }
}

void BehaviorBackStep::Finalize(Player *player) {
  player->SetFacingDirection(facingDir_);
  player->SetInvincible(false);
  player->SetDashStepActive(false);
  player->TriggerInvincibility(
      player->GetConfig().backStep.invincibilityAfter);
}

void BehaviorBackStep::HandleInput(Player *player, ICommand *command) {
  if (!command)
    return;
  if (command->GetType() == CommandType::Jump) {
    player->Jump();
    return;
  }
  if (command->GetType() == CommandType::Attack) {
    if (auto state = player->GetState()) {
      if (auto factory = state->GetFactory()) {
        player->SetDashing(true);
        bool hasLockTarget = (player->GetLockedTarget() != nullptr &&
                              !player->GetLockedTarget()->IsDead());
        BehaviorType nextType =
            hasLockTarget ? BehaviorType::LockOnRush : BehaviorType::DashAttack;
        state->ChangeBehavior(player, factory->CreateBehavior(nextType));
      }
    }
  }
}
