#include "PlayerBehavior.h"
#include "Command.h"
#include "Enemy.h"
#include "GameScene.h"
#include "GpuParticleManager.h"
#include "IPlayerFactory.h"
#include "Player.h"
#include "PlayerAction.h"
#include "PlayerCustomizeManager.h"
#include "PlayerState.h"
#include <algorithm>
#include <cmath>

using namespace F9Engine;

namespace {

bool HandleCommonMovementAndShootCommand(Player *player, IPlayerState *state,
                                         ICommand *command) {
  CommandType type = command->GetType();

  if (type == CommandType::Dash) {
    if (!player->IsShootingStance()) {
      if (player->IsLandingStaggered()) {
        player->CancelLandingStagger();
      }
      player->SetDashing(true);
    }
    return true;
  }

  if (const MoveCommand *moveCmd = CommandCast<MoveCommand>(command)) {
    if (IPlayerAction *moveAction = state->GetMoveAction()) {
      static_cast<NormalMoveAction *>(moveAction)
          ->SetSpeed(moveCmd->GetSpeed());
      moveAction->Execute(player);
    }
    return true;
  }

  if (type == CommandType::Shoot) {
    if (IPlayerAction *shootAction = state->GetShootAction()) {
      shootAction->Execute(player);
    }
    return true;
  }

  return false;
}

bool HandleAttackOrDropCommand(Player *player, CommandType type) {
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
    if (player->HasDisposableWeapon() &&
        player->GetDisposableWeaponType() ==
            Player::DisposableWeaponType::RocketPunchMissile) {
      player->UseDisposableWeapon();
      return true;
    }
    bool hasLockTarget = (player->GetLockedTarget() != nullptr &&
                          !player->GetLockedTarget()->IsDead());
    if (hasLockTarget) {
      player->TransitionBehavior(BehaviorType::LockOnRush);
      return true;
    }
    if (player->IsDashing()) {
      player->TransitionBehavior(BehaviorType::DashAttack);
      return true;
    }
    if (player->HasDisposableWeapon()) {
      player->UseDisposableWeapon();
      return true;
    }
    player->TransitionBehavior(BehaviorType::Attack);
    return true;
  }
  return false;
}

void HandleStepCancelInput(Player *player, ICommand *command) {
  if (!command) {
    return;
  }
  if (command->GetType() == CommandType::Jump) {
    player->Jump();
    return;
  }
  if (command->GetType() == CommandType::Attack) {
    player->SetDashing(true);
    bool hasLockTarget = (player->GetLockedTarget() != nullptr &&
                          !player->GetLockedTarget()->IsDead());
    BehaviorType nextType =
        hasLockTarget ? BehaviorType::LockOnRush : BehaviorType::DashAttack;
    player->TransitionBehavior(nextType);
  }
}

} // namespace

// --- BehaviorRoot ---
void BehaviorRoot::Initialize(Player *player) { (void)player; }

void BehaviorRoot::Update(Player *player) {
  (void)player;
  // レイキャスト・重力・レールトランスフォーム同期は Player::Update() で一元実行
}

void BehaviorRoot::Finalize(Player *player) { (void)player; }

void BehaviorRoot::HandleInput(Player *player, ICommand *command) {
  if (!command) {
    return;
  }
  IPlayerState *state = player->GetState();
  if (!state) {
    return;
  }

  if (HandleCommonMovementAndShootCommand(player, state, command)) {
    return;
  }

  CommandType type = command->GetType();

  if (const SlideCommand *slideCmd = CommandCast<SlideCommand>(command)) {
    if (player->IsGround()) {
      if (player->IsLandingStaggered()) {
        player->CancelLandingStagger();
      }
      int inputDir = slideCmd->GetInputDir();
      if (inputDir == 0) {
        player->TransitionBehavior(BehaviorType::BackStep);
      } else {
        player->SetFacingDirection(inputDir);
        player->TransitionBehavior(BehaviorType::Slide);
      }
      return;
    }
  }

  if (type == CommandType::Jump) {
    if (IPlayerAction *jumpAction = state->GetJumpAction()) {
      jumpAction->Execute(player);
    } else {
      player->Jump();
    }
    return;
  }

  HandleAttackOrDropCommand(player, type);
}

// --- BehaviorAttack（ロボット近接格闘：構え → 踏み込みパンチ／パイル → 硬直） ---
void BehaviorAttack::Initialize(Player *player) {
  timer_ = 0.0f;
  isStrikePhase_ = false;
  attackDir_ = player->GetMoveDirection();
  player->ResetMeleeHit();
  player->SetAttackHitboxActive(false);
  player->StartAttackAnimation();

  if (IPlayerState *state = player->GetState()) {
    if (IPlayerAction *attackAction = state->GetAttackAction_()) {
      attackAction->Execute(player);
    }
  }
}

void BehaviorAttack::Update(Player *player) {
  const PlayerConfig::AttackAction &config = player->GetConfig().attackAction;
  float dt = player->GetDeltaTime();
  timer_ += dt;

  float windupEnd = config.windupDuration;
  float strikeEnd = config.windupDuration + config.rushDuration;
  float totalDuration = strikeEnd + config.recoveryDuration;

  if (timer_ < windupEnd) {
    isStrikePhase_ = false;
    player->SetAttackHitboxActive(false);
  } else if (timer_ < strikeEnd) {
    if (!isStrikePhase_) {
      isStrikePhase_ = true;
      player->TriggerSquashStretch(0.15f, config.rushDuration);

      Vector3 forward =
          player->GetDirection() * (attackDir_ < 0 ? -1.0f : 1.0f);
      float len = std::sqrt(forward.x * forward.x + forward.y * forward.y +
                            forward.z * forward.z);
      if (len > 1e-4f) {
        forward = forward / len;
      } else {
        forward = {0.0f, 0.0f, 1.0f};
      }
      const PlayerConfig::ColliderConfig &colCfg = player->GetConfig().collider;
      Vector3 emitPos = player->GetWorldPosition() +
                        forward * (colCfg.attackOffsetForward * 0.45f);
      emitPos.y += colCfg.attackOffsetY;
      GpuParticleManager::GetInstance()->Emit("PlayerMelee", emitPos, forward);
    }
    player->SetAttackHitboxActive(true);

    float strikeProgress =
        (timer_ - windupEnd) / (std::max)(config.rushDuration, 0.001f);
    float stepFactor = 1.0f - strikeProgress * 0.7f;
    player->Move(static_cast<float>(attackDir_) * config.rushSpeedMultiplier *
                 stepFactor);
  } else {
    isStrikePhase_ = false;
    player->SetAttackHitboxActive(false);
  }

  if (timer_ >= totalDuration) {
    player->TransitionBehavior(BehaviorType::Root);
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
    Vector3 toTarget =
        lockOnTarget_->GetWorldPosition() - player->GetWorldPosition();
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

  if (IPlayerState *state = player->GetState()) {
    if (IPlayerAction *attackAction = state->GetAttackAction_()) {
      attackAction->Execute(player);
    }
  }
}

void BehaviorDashAttack::Update(Player *player) {
  const PlayerConfig::DashAttack &config = player->GetConfig().dashAttack;
  float dt = player->GetDeltaTime();
  timer_ += dt;

  float windupEnd = config.windupDuration;
  float strikeEnd = windupEnd + config.rushDuration;
  float totalDuration = strikeEnd + config.recoveryDuration;

  if (timer_ < windupEnd) {
    isStrikePhase_ = false;
    player->SetAttackHitboxActive(false);
  } else if (timer_ < strikeEnd) {
    Vector3 forward = player->GetDirection() * (attackDir_ < 0 ? -1.0f : 1.0f);
    float len = std::sqrt(forward.x * forward.x + forward.y * forward.y +
                          forward.z * forward.z);
    if (len > 1e-4f) {
      forward = forward / len;
    } else {
      forward = {0.0f, 0.0f, 1.0f};
    }

    const PlayerConfig::ColliderConfig &colCfg = player->GetConfig().collider;
    if (!isStrikePhase_) {
      isStrikePhase_ = true;
      effectTimer_ = 0.0f;
      player->TriggerSquashStretch(0.18f, config.rushDuration);

      Vector3 emitPos = player->GetWorldPosition() +
                        forward * (colCfg.attackOffsetForward * 0.45f);
      emitPos.y += colCfg.attackOffsetY;
      GpuParticleManager::GetInstance()->Emit("PlayerDashAttack", emitPos,
                                              forward);
    }

    effectTimer_ += dt;
    if (effectTimer_ >= 0.04f) {
      effectTimer_ = 0.0f;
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

  if (timer_ >= config.windupDuration) {
    Enemy *currentLocked = player->GetLockedTarget();
    if (currentLocked && !currentLocked->IsDead() &&
        currentLocked != lockOnTarget_) {
      if (GameScene *gs = player->GetSceneAs<GameScene>()) {
        gs->TriggerSlowMotion(0.65f, 0.32f, 0.30f, 0.55f);
      }
    }
  }

  if (timer_ >= totalDuration) {
    BehaviorType next =
        player->IsGround() ? BehaviorType::Root : BehaviorType::Jump;
    player->TransitionBehavior(next);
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

  const PlayerConfig::DashAttack &config = player->GetConfig().dashAttack;
  if (isStrikePhase_ || timer_ >= config.windupDuration) {
    Enemy *nextTarget = player->GetLockedTarget();
    if (nextTarget && !nextTarget->IsDead() && nextTarget != lockOnTarget_) {
      player->TransitionBehavior(BehaviorType::LockOnRush);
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

  Vector3 toTarget =
      lockOnTarget_->GetWorldPosition() - player->GetWorldPosition();
  Vector3 railFwd = player->GetDirection();
  float dot = toTarget.x * railFwd.x + toTarget.z * railFwd.z;
  rushDir_ = (dot >= 0.0f) ? 1 : -1;
  player->SetFacingDirection(rushDir_);
  player->SetGravityScale(0.0f);
  player->SetVelocity({0.0f, 0.0f, 0.0f});
  player->SetLockOnRushing(true);
}

void BehaviorLockOnRush::Update(Player *player) {
  const PlayerConfig::LockOn &lockCfg = player->GetConfig().lockOn;
  float dt = player->GetDeltaTime();
  timer_ += dt;

  if (Enemy *touched = player->ConsumeRushTouchedEnemy()) {
    Vector3 toTouched =
        touched->GetWorldPosition() - player->GetWorldPosition();
    Vector3 railFwd = player->GetDirection();
    float dot = toTouched.x * railFwd.x + toTouched.z * railFwd.z;
    player->SetFacingDirection((dot >= 0.0f) ? 1 : -1);
    player->TransitionBehavior(BehaviorType::DashAttack);
    return;
  }

  if (!lockOnTarget_ || lockOnTarget_->IsDead()) {
    player->CancelLockOn();
    BehaviorType next =
        player->IsGround() ? BehaviorType::Root : BehaviorType::Jump;
    player->TransitionBehavior(next);
    return;
  }

  Vector3 myPos = player->GetWorldPosition();
  Vector3 targetPos = lockOnTarget_->GetWorldPosition();
  Vector3 diff = targetPos - myPos;
  float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);

  if (dist <= lockCfg.triggerDistance) {
    player->TransitionBehavior(BehaviorType::DashAttack);
    return;
  }

  if (dist > lockCfg.rushMaxRange || timer_ >= lockCfg.rushMaxDuration ||
      (player->IsTouchingWall() && player->GetWallContactDir() == rushDir_)) {
    player->CancelLockOn();
    BehaviorType next =
        player->IsGround() ? BehaviorType::Root : BehaviorType::Jump;
    player->TransitionBehavior(next);
    return;
  }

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

  float safeDist = (std::max)(dist, 0.001f);
  float horizSpeedMag =
      lockCfg.rushSpeed * (std::abs(horizSignedDist) / safeDist);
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
  (void)player;
  jumpHoldTimer_ = 0.0f;
  isJumpHeldThisFrame_ = false;
}

void BehaviorJump::Update(Player *player) {
  if (player->IsGround()) {
    if (player->TryExecuteBufferedJump()) {
      return;
    }
    player->TransitionBehavior(BehaviorType::Root);
    return;
  }

  if (isJumpHeldThisFrame_) {
    jumpHoldTimer_ += player->GetDeltaTime();
    const PlayerConfig::Hover &hoverCfg = player->GetConfig().hover;
    if (jumpHoldTimer_ >= hoverCfg.holdTriggerDuration &&
        player->IsHoverConditionMet()) {
      isJumpHeldThisFrame_ = false;
      player->TransitionBehavior(BehaviorType::Hover);
      return;
    }
  } else {
    jumpHoldTimer_ = 0.0f;
  }
  isJumpHeldThisFrame_ = false;
}

void BehaviorJump::Finalize(Player *player) { (void)player; }

void BehaviorJump::HandleInput(Player *player, ICommand *command) {
  if (!command) {
    return;
  }
  IPlayerState *state = player->GetState();
  if (!state) {
    return;
  }

  CommandType type = command->GetType();
  if (type == CommandType::JumpHold) {
    isJumpHeldThisFrame_ = true;
    return;
  }

  if (HandleCommonMovementAndShootCommand(player, state, command)) {
    return;
  }

  if (type == CommandType::Slide) {
    if (player->IsLandingStaggered()) {
      player->CancelLandingStagger();
    }
    player->TransitionBehavior(BehaviorType::Slide);
    return;
  }

  if (type == CommandType::Jump) {
    player->Jump();
    return;
  }

  HandleAttackOrDropCommand(player, type);
}

// --- BehaviorHover（ホバージャンプ：緩やかな上昇＆UIゲージ消費） ---
void BehaviorHover::Initialize(Player *player) {
  isJumpHeldThisFrame_ = true;
  effectTimer_ = 0.0f;
  player->SetHovering(true);
  player->SetGravityScale(0.0f);
  const LegPartSpec &legSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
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

  const LegPartSpec &legSpec =
      PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  const PlayerConfig::Hover &hoverCfg = player->GetConfig().hover;
  const float gainedHeight = player->GetWorldY() - player->GetJumpStartY();
  const bool reachedMaxHeight =
      (gainedHeight >= hoverCfg.maxTotalHeight * legSpec.hoverAscendMult);

  if (!isJumpHeldThisFrame_ || player->GetHoverEnergyRatio() <= 0.0f ||
      player->IsGround()) {
    BehaviorType next =
        player->IsGround() ? BehaviorType::Root : BehaviorType::Jump;
    player->TransitionBehavior(next);
    return;
  }

  effectTimer_ += dt;
  if (effectTimer_ >= 0.03f) {
    effectTimer_ = 0.0f;
    Vector3 emitPos = player->GetWorldPosition() + Vector3{0.0f, -0.45f, 0.0f};
    GpuParticleManager::GetInstance()->Emit("PlayerHover", emitPos,
                                            {0.0f, -1.0f, 0.0f});
  }

  Vector3 vel = player->GetVelocity();
  vel.y = reachedMaxHeight ? 0.0f
                           : (hoverCfg.ascendSpeed * legSpec.hoverAscendMult);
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
  if (!command) {
    return;
  }
  IPlayerState *state = player->GetState();
  if (!state) {
    return;
  }

  CommandType type = command->GetType();
  if (type == CommandType::JumpHold) {
    isJumpHeldThisFrame_ = true;
    return;
  }

  if (HandleCommonMovementAndShootCommand(player, state, command)) {
    return;
  }

  if (type == CommandType::Slide) {
    if (player->IsLandingStaggered()) {
      player->CancelLandingStagger();
    }
    player->TransitionBehavior(BehaviorType::Slide);
    return;
  }

  HandleAttackOrDropCommand(player, type);
}

// --- BehaviorSlide ---
void BehaviorSlide::Initialize(Player *player) {
  timer_ = 0.0f;
  effectTimer_ = 0.0f;
  slideDir_ = player->GetMoveDirection();
  player->SetInvincible(true);
  player->SetDashStepActive(true);
  player->TriggerAutoLockOn(1.2f);
  player->TryTriggerNearEnemyDodgeSlow();
}

void BehaviorSlide::Update(Player *player) {
  const PlayerConfig::Slide &config = player->GetConfig().slide;
  float progress = (config.duration > 0.0f) ? (timer_ / config.duration) : 1.0f;
  player->SetDashStepProgress(progress);
  float speedFactor = (1.0f - progress * 0.65f);
  player->MoveAtSpeed(float(slideDir_) * config.initialSpeed * speedFactor);

  const float dt = player->GetDeltaTime();
  effectTimer_ += dt;
  if (effectTimer_ >= 0.04f) {
    effectTimer_ = 0.0f;
    Vector3 backDir = player->GetDirection() * (slideDir_ < 0 ? 1.0f : -1.0f);
    float len = std::sqrt(backDir.x * backDir.x + backDir.y * backDir.y +
                          backDir.z * backDir.z);
    backDir = (len > 1e-4f) ? (backDir / len) : Vector3{0.0f, 0.0f, -1.0f};
    Vector3 emitPos = player->GetWorldPosition() + Vector3{0.0f, -0.35f, 0.0f};
    GpuParticleManager::GetInstance()->Emit("PlayerDash", emitPos, backDir);
  }

  timer_ += dt;
  if (timer_ >= config.duration) {
    player->TransitionBehavior(BehaviorType::Root);
  }
}

void BehaviorSlide::Finalize(Player *player) {
  player->SetInvincible(false);
  player->SetDashStepActive(false);
  player->TriggerInvincibility(player->GetConfig().slide.invincibilityAfter);
}

void BehaviorSlide::HandleInput(Player *player, ICommand *command) {
  HandleStepCancelInput(player, command);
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

  Vector3 vel = player->GetVelocity();
  vel.y = player->GetConfig().backStep.jumpForce;
  player->SetVelocity(vel);
}

void BehaviorBackStep::Update(Player *player) {
  const PlayerConfig::BackStep &config = player->GetConfig().backStep;
  float progress = (config.duration > 0.0f) ? (timer_ / config.duration) : 1.0f;
  player->SetDashStepProgress(progress);
  float speedFactor = (1.0f - progress * 0.55f);

  player->MoveAtSpeed(float(stepDir_) * config.initialSpeed * speedFactor);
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
    BehaviorType next =
        player->IsGround() ? BehaviorType::Root : BehaviorType::Jump;
    player->TransitionBehavior(next);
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
  HandleStepCancelInput(player, command);
}
