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
#include "Projectile.h"
#include "RailMover.h"
#include "RailPath.h"
#include "Scene.h"
#include "Sprite.h"
#include "WinApp.h"
#include "collider.h"
#include "imgui.h"
#include "EditorManager.h"
#include <numbers>

using namespace F9Engine;


Player::Player() = default;
Player::~Player() = default;

void Player::LoadConfig(const std::string &filePath) {
  auto jsonMgr = JsonManager::GetInstance();
  if (!jsonMgr->Load("PlayerConfig", filePath)) {
    Logger::Log("[Player] Could not open " + filePath +
                ". Using default config.\n");
    return;
  }

  const auto &j = jsonMgr->Get("PlayerConfig");

  // Paths
  if (j.contains("paths")) {
    const auto &jp = j["paths"];
    config_.paths.modelDir = jp.value("modelDir", config_.paths.modelDir);
    config_.paths.modelFile = jp.value("modelFile", config_.paths.modelFile);
    config_.paths.texture = jp.value("texture", config_.paths.texture);
    config_.paths.hitSE = jp.value("hitSE", config_.paths.hitSE);
    config_.paths.damageSE = jp.value("damageSE", config_.paths.damageSE);
  }

  // Movement
  if (j.contains("movement")) {
    const auto &jm = j["movement"];
    config_.movement.walkSpeed =
        jm.value("walkSpeed", config_.movement.walkSpeed);
    config_.movement.dashSpeed =
        jm.value("dashSpeed", config_.movement.dashSpeed);
    config_.movement.gravity = jm.value("gravity", config_.movement.gravity);
    config_.movement.jumpAcceleration =
        jm.value("jumpAcceleration", config_.movement.jumpAcceleration);
    config_.movement.coyoteDuration =
        jm.value("coyoteDuration", config_.movement.coyoteDuration);
    config_.movement.jumpBufferDuration =
        jm.value("jumpBufferDuration", config_.movement.jumpBufferDuration);
    config_.movement.maxSlopeCos =
        jm.value("maxSlopeCos", config_.movement.maxSlopeCos);
    config_.movement.maxStepHeight =
        jm.value("maxStepHeight", config_.movement.maxStepHeight);
    config_.movement.groundSnapDistance =
        jm.value("groundSnapDistance", config_.movement.groundSnapDistance);
    config_.movement.landingStaggerDuration = jm.value(
        "landingStaggerDuration", config_.movement.landingStaggerDuration);
    config_.movement.landingStaggerMinFallSpeed =
        jm.value("landingStaggerMinFallSpeed",
                 config_.movement.landingStaggerMinFallSpeed);
    config_.movement.landingSpeedMultiplier = jm.value(
        "landingSpeedMultiplier", config_.movement.landingSpeedMultiplier);
  }

  // Combat
  if (j.contains("combat")) {
    const auto &jc = j["combat"];
    config_.combat.hitInvincibilityDuration = jc.value(
        "hitInvincibilityDuration", config_.combat.hitInvincibilityDuration);
    config_.combat.knockbackDuration =
        jc.value("knockbackDuration", config_.combat.knockbackDuration);
    config_.combat.knockbackSpeed =
        jc.value("knockbackSpeed", config_.combat.knockbackSpeed);
    config_.combat.knockbackJumpForce =
        jc.value("knockbackJumpForce", config_.combat.knockbackJumpForce);
  }

  // Juice
  if (j.contains("juice")) {
    const auto &jj = j["juice"];
    config_.juice.jumpStretchIntensity =
        jj.value("jumpStretchIntensity", config_.juice.jumpStretchIntensity);
    config_.juice.jumpStretchDuration =
        jj.value("jumpStretchDuration", config_.juice.jumpStretchDuration);
    config_.juice.landSquashIntensityMax = jj.value(
        "landSquashIntensityMax", config_.juice.landSquashIntensityMax);
    config_.juice.landSquashDuration =
        jj.value("landSquashDuration", config_.juice.landSquashDuration);
  }

  // Collider
  if (j.contains("collider")) {
    const auto &jc = j["collider"];
    config_.collider.radius = jc.value("radius", config_.collider.radius);
    config_.collider.modelRadius =
        jc.value("modelRadius", config_.collider.modelRadius);
    config_.collider.heightOffset =
        jc.value("heightOffset", config_.collider.heightOffset);
    config_.collider.wallRayHeight =
        jc.value("wallRayHeight", config_.collider.wallRayHeight);

    if (jc.contains("head")) {
      config_.collider.headOffsetY =
          jc["head"].value("offsetY", config_.collider.headOffsetY);
      config_.collider.headRadius =
          jc["head"].value("radius", config_.collider.headRadius);
    }
    if (jc.contains("body")) {
      config_.collider.bodyOffsetY =
          jc["body"].value("offsetY", config_.collider.bodyOffsetY);
      config_.collider.bodyRadius =
          jc["body"].value("radius", config_.collider.bodyRadius);
    }
    if (jc.contains("attack")) {
      const auto &ja = jc["attack"];
      config_.collider.attackOffsetY =
          ja.value("offsetY", config_.collider.attackOffsetY);
      config_.collider.attackOffsetForward =
          ja.value("offsetForward", config_.collider.attackOffsetForward);
      config_.collider.attackRadius =
          ja.value("radius", config_.collider.attackRadius);
      if (ja.contains("halfSize") && ja["halfSize"].is_array() &&
          ja["halfSize"].size() >= 3) {
        config_.collider.attackHalfSize = {ja["halfSize"][0].get<float>(),
                                           ja["halfSize"][1].get<float>(),
                                           ja["halfSize"][2].get<float>()};
      }
    }
  }

  // Slide
  if (j.contains("slide")) {
    const auto &js = j["slide"];
    config_.slide.duration = js.value("duration", config_.slide.duration);
    config_.slide.initialSpeed =
        js.value("initialSpeed", config_.slide.initialSpeed);
    config_.slide.invincibilityAfter =
        js.value("invincibilityAfter", config_.slide.invincibilityAfter);
  }

  // Hover
  if (j.contains("hover")) {
    const auto &jh = j["hover"];
    config_.hover.maxDuration =
        jh.value("maxDuration", config_.hover.maxDuration);
    config_.hover.ascendSpeed =
        jh.value("ascendSpeed", config_.hover.ascendSpeed);
    config_.hover.maxTotalHeight =
        jh.value("maxTotalHeight", config_.hover.maxTotalHeight);
    config_.hover.holdTriggerDuration =
        jh.value("holdTriggerDuration", config_.hover.holdTriggerDuration);
    config_.hover.triggerMaxVelY =
        jh.value("triggerMaxVelY", config_.hover.triggerMaxVelY);
  }

  // Guard
  if (j.contains("guard")) {
    const auto &jg = j["guard"];
    config_.guard.maxDuration =
        jg.value("maxDuration", config_.guard.maxDuration);
    config_.guard.bashDuration =
        jg.value("bashDuration", config_.guard.bashDuration);
    config_.guard.bashSpeed = jg.value("bashSpeed", config_.guard.bashSpeed);
    config_.guard.invincibilityAfter =
        jg.value("invincibilityAfter", config_.guard.invincibilityAfter);
  }

  // AttackAction
  if (j.contains("attackAction")) {
    const auto &ja = j["attackAction"];
    config_.attackAction.duration =
        ja.value("duration", config_.attackAction.duration);
    config_.attackAction.windupDuration =
        ja.value("windupDuration", config_.attackAction.windupDuration);
    config_.attackAction.rushDuration =
        ja.value("rushDuration", config_.attackAction.rushDuration);
    config_.attackAction.recoveryDuration =
        ja.value("recoveryDuration", config_.attackAction.recoveryDuration);
    config_.attackAction.rushSpeedMultiplier = ja.value(
        "rushSpeedMultiplier", config_.attackAction.rushSpeedMultiplier);
    config_.attackAction.invincibilityAfter =
        ja.value("invincibilityAfter", config_.attackAction.invincibilityAfter);
  }

  // DashAttack
  if (j.contains("dashAttack")) {
    const auto &jda = j["dashAttack"];
    config_.dashAttack.windupDuration =
        jda.value("windupDuration", config_.dashAttack.windupDuration);
    config_.dashAttack.rushDuration =
        jda.value("rushDuration", config_.dashAttack.rushDuration);
    config_.dashAttack.recoveryDuration =
        jda.value("recoveryDuration", config_.dashAttack.recoveryDuration);
    config_.dashAttack.rushSpeed =
        jda.value("rushSpeed", config_.dashAttack.rushSpeed);
    config_.dashAttack.invincibilityAfter =
        jda.value("invincibilityAfter", config_.dashAttack.invincibilityAfter);
  }

  // RapidFire
  if (j.contains("rapidFire")) {
    const auto &jrf = j["rapidFire"];
    config_.rapidFire.fireInterval =
        jrf.value("fireInterval", config_.rapidFire.fireInterval);
    config_.rapidFire.bulletSpeed =
        jrf.value("bulletSpeed", config_.rapidFire.bulletSpeed);
    config_.rapidFire.bulletSpreadY =
        jrf.value("bulletSpreadY", config_.rapidFire.bulletSpreadY);
    config_.rapidFire.maxHeat =
        jrf.value("maxHeat", config_.rapidFire.maxHeat);
    config_.rapidFire.heatPerShot =
        jrf.value("heatPerShot", config_.rapidFire.heatPerShot);
    config_.rapidFire.heatCoolRate =
        jrf.value("heatCoolRate", config_.rapidFire.heatCoolRate);
    config_.rapidFire.overheatCoolRate =
        jrf.value("overheatCoolRate", config_.rapidFire.overheatCoolRate);
  }

  // DropThrough
  if (j.contains("dropThrough")) {
    const auto &jd = j["dropThrough"];
    config_.dropThrough.duration =
        jd.value("duration", config_.dropThrough.duration);
    config_.dropThrough.downVelocity =
        jd.value("downVelocity", config_.dropThrough.downVelocity);
  }
}

void Player::SaveConfig(const std::string &filePath) {
  nlohmann::json j;

  j["paths"] = {{"modelDir", config_.paths.modelDir},
                {"modelFile", config_.paths.modelFile},
                {"texture", config_.paths.texture},
                {"hitSE", config_.paths.hitSE},
                {"damageSE", config_.paths.damageSE}};

  j["movement"] = {
      {"walkSpeed", config_.movement.walkSpeed},
      {"dashSpeed", config_.movement.dashSpeed},
      {"gravity", config_.movement.gravity},
      {"jumpAcceleration", config_.movement.jumpAcceleration},
      {"coyoteDuration", config_.movement.coyoteDuration},
      {"jumpBufferDuration", config_.movement.jumpBufferDuration},
      {"maxSlopeCos", config_.movement.maxSlopeCos},
      {"maxStepHeight", config_.movement.maxStepHeight},
      {"groundSnapDistance", config_.movement.groundSnapDistance},
      {"landingStaggerDuration", config_.movement.landingStaggerDuration},
      {"landingStaggerMinFallSpeed",
       config_.movement.landingStaggerMinFallSpeed},
      {"landingSpeedMultiplier", config_.movement.landingSpeedMultiplier}};

  j["combat"] = {
      {"hitInvincibilityDuration", config_.combat.hitInvincibilityDuration},
      {"knockbackDuration", config_.combat.knockbackDuration},
      {"knockbackSpeed", config_.combat.knockbackSpeed},
      {"knockbackJumpForce", config_.combat.knockbackJumpForce}};

  j["juice"] = {
      {"jumpStretchIntensity", config_.juice.jumpStretchIntensity},
      {"jumpStretchDuration", config_.juice.jumpStretchDuration},
      {"landSquashIntensityMax", config_.juice.landSquashIntensityMax},
      {"landSquashDuration", config_.juice.landSquashDuration}};

  j["collider"] = {
      {"radius", config_.collider.radius},
      {"modelRadius", config_.collider.modelRadius},
      {"heightOffset", config_.collider.heightOffset},
      {"wallRayHeight", config_.collider.wallRayHeight},
      {"head",
       {{"offsetY", config_.collider.headOffsetY},
        {"radius", config_.collider.headRadius}}},
      {"body",
       {{"offsetY", config_.collider.bodyOffsetY},
        {"radius", config_.collider.bodyRadius}}},
      {"attack",
       {{"offsetY", config_.collider.attackOffsetY},
        {"offsetForward", config_.collider.attackOffsetForward},
        {"radius", config_.collider.attackRadius},
        {"halfSize",
         {config_.collider.attackHalfSize.x, config_.collider.attackHalfSize.y,
          config_.collider.attackHalfSize.z}}}}};

  j["slide"] = {{"duration", config_.slide.duration},
                {"initialSpeed", config_.slide.initialSpeed},
                {"invincibilityAfter", config_.slide.invincibilityAfter}};

  j["hover"] = {{"maxDuration", config_.hover.maxDuration},
                {"ascendSpeed", config_.hover.ascendSpeed},
                {"maxTotalHeight", config_.hover.maxTotalHeight},
                {"holdTriggerDuration", config_.hover.holdTriggerDuration},
                {"triggerMaxVelY", config_.hover.triggerMaxVelY}};

  j["guard"] = {{"maxDuration", config_.guard.maxDuration},
                {"bashDuration", config_.guard.bashDuration},
                {"bashSpeed", config_.guard.bashSpeed},
                {"invincibilityAfter", config_.guard.invincibilityAfter}};

  j["attackAction"] = {
      {"duration", config_.attackAction.duration},
      {"windupDuration", config_.attackAction.windupDuration},
      {"rushDuration", config_.attackAction.rushDuration},
      {"recoveryDuration", config_.attackAction.recoveryDuration},
      {"rushSpeedMultiplier", config_.attackAction.rushSpeedMultiplier},
      {"invincibilityAfter", config_.attackAction.invincibilityAfter}};

  j["dashAttack"] = {
      {"windupDuration", config_.dashAttack.windupDuration},
      {"rushDuration", config_.dashAttack.rushDuration},
      {"recoveryDuration", config_.dashAttack.recoveryDuration},
      {"rushSpeed", config_.dashAttack.rushSpeed},
      {"invincibilityAfter", config_.dashAttack.invincibilityAfter}};

  j["rapidFire"] = {{"fireInterval", config_.rapidFire.fireInterval},
                    {"bulletSpeed", config_.rapidFire.bulletSpeed},
                    {"bulletSpreadY", config_.rapidFire.bulletSpreadY},
                    {"maxHeat", config_.rapidFire.maxHeat},
                    {"heatPerShot", config_.rapidFire.heatPerShot},
                    {"heatCoolRate", config_.rapidFire.heatCoolRate},
                    {"overheatCoolRate", config_.rapidFire.overheatCoolRate}};

  j["dropThrough"] = {{"duration", config_.dropThrough.duration},
                      {"downVelocity", config_.dropThrough.downVelocity}};

  JsonManager::GetInstance()->Save(filePath, j);
}

void Player::ApplyColliderConfig() {
  if (auto *col = GetCollider()) {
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
  disposableWeaponObject_ = std::make_unique<Object3d>();
  disposableWeaponObject_->Initialize();
  disposableWeaponObject_->SetModel("PlayerMachineGunBox");
  disposableWeaponObject_->SetTexture("resources/white.png");
  disposableWeaponObject_->SetEnableLighting(true);
  disposableWeaponObject_->SetModelColor({0.95f, 0.55f, 0.15f, 1.0f});
  disposableWeaponObject_->SetScale({0.17f, 0.19f, 0.52f});

  discardedWeaponObject_ = std::make_unique<Object3d>();
  discardedWeaponObject_->Initialize();
  discardedWeaponObject_->SetModel("PlayerMachineGunBox");
  discardedWeaponObject_->SetTexture("resources/white.png");
  discardedWeaponObject_->SetEnableLighting(true);
  discardedWeaponObject_->SetModelColor({0.95f, 0.55f, 0.15f, 1.0f});
  discardedWeaponObject_->SetScale({0.17f, 0.19f, 0.52f});
  /*   animation = std::make_unique<Animation>();

     animation->Initialize(config_.paths.modelDir, config_.paths.modelFile);
     animation->SetCurrentTime(0.0f);
     object_->SetAnimations(animation.get());*/

  railMover_ = std::make_unique<RailMover>();

  // Stateの初期化のみ行い、Behaviorの初期化はState内部で行う
  ChangeState(PlayerStateFactory::CreateState(PlayerFormType::Normal));

  InitializeRays();

  // コライダーの初期化
  auto collider = std::make_unique<Collider>();
  SetCollider(std::move(collider));
  attackCollider_ = std::make_unique<Collider>();

  ApplyColliderConfig();

  object_->Update();

  lastGroundY_ = worldY_ - config_.collider.heightOffset;
  hitPoints_.Recover(hitPoints_.GetMax());

  hitSE_ = Audio::GetInstance()->LoadAudio(config_.paths.hitSE);
  damageSE_ = Audio::GetInstance()->LoadAudio(config_.paths.damageSE);

  // ロックオンカーソル（4辺ブラケットスプライト）の初期化
  for (int i = 0; i < 4; ++i) {
    lockOnCursorBrackets_[i] = std::make_unique<Sprite>();
    lockOnCursorBrackets_[i]->Initialize("resources/white.png");
    lockOnCursorBrackets_[i]->SetAnchorPoint({0.5f, 0.5f});
    lockOnCursorBrackets_[i]->SetSize({18.0f, 3.5f});
    lockOnCursorBrackets_[i]->SetColor({0.2f, 0.95f, 1.0f, 0.95f});
  }

  // ロックオン攻撃可能時のマウス左ボタンマーク用スプライト初期化
  for (int i = 0; i < 4; ++i) {
    lockOnMouseParts_[i] = std::make_unique<Sprite>();
    lockOnMouseParts_[i]->Initialize("resources/white.png");
    lockOnMouseParts_[i]->SetAnchorPoint({0.5f, 0.5f});
  }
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
    const auto &wSpec = PlayerCustomizeManager::GetInstance()->GetCurrentMainWeapon();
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
  RayCastUpdate();
  UpdateRailPath();
  if (auto *col = GetCollider()) {
    col->Update();
  }
  if (attackCollider_) {
    attackCollider_->Update();
  }
}

void Player::Draw() {
  auto drawDebugColliders = [this]() {
    if (auto *col = GetCollider()) {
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
  if (weaponObject_) {
    weaponObject_->Draw();
  }
  const auto &legSpec = PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  if (legSpec.useCustomModel) {
    if (rightFootArmorObj_) {
      rightFootArmorObj_->Draw();
    }
    if (leftFootArmorObj_) {
      leftFootArmorObj_->Draw();
    }
  }
  if (disposableWeaponObject_ && HasDisposableWeapon()) {
    disposableWeaponObject_->Draw();
  }
  if (discardedWeaponObject_ && discardedWeapon_.isActive) {
    discardedWeaponObject_->Draw();
  }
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

    // 4. 地面へのレイキャスト判定と高度補正（シーンが設定済みの場合）
    if (scene_) {
      RayCastUpdate();
      if (IsRayHit()) {
        worldY_ = GetRayHitPoint().y + config_.collider.heightOffset;
        UpdateRailPath(); // 重力補正後の高度で再度トランスフォーム更新
        object_->Update();
      }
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
  const auto &legSpec = PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  float speed = isDashing_
                    ? (config_.movement.dashSpeed * legSpec.dashSpeedMult)
                    : (config_.movement.walkSpeed * legSpec.walkSpeedMult);
  if (IsLandingStaggered()) {
    speed *= config_.movement.landingSpeedMultiplier;
  }
  railMover_->Advance(ratio * (speed * deltaTime_));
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

  const auto &legSpec = PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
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

  if (auto *state = stateHolder_.Get()) {
    if (auto factory = state->GetFactory()) {
      state->ChangeBehavior(this, factory->CreateBehavior(BehaviorType::Jump));
    }
  }
  return true;
}

bool Player::TryExecuteBufferedJump() {
  if (jumpBufferTimer_ <= 0.0f || IsLandingStaggered()) {
    return false;
  }

  const auto &legSpec = PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();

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
    velocity_.y = config_.movement.jumpAcceleration * legSpec.jumpMult * 0.92f;
    isJumping_ = true;
    jumpBufferTimer_ = 0.0f;
    TriggerSquashStretch(config_.juice.jumpStretchIntensity,
                         config_.juice.jumpStretchDuration);
    GpuParticleManager::GetInstance()->Emit("PlayerDash", GetWorldPosition(),
                                            {0.0f, -1.0f, 0.0f});
    if (auto *state = stateHolder_.Get()) {
      if (auto factory = state->GetFactory()) {
        state->ChangeBehavior(this,
                              factory->CreateBehavior(BehaviorType::Jump));
      }
    }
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
      if (rawY < -0.5f) {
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
    if (auto *state = stateHolder_.Get()) {
      if (auto factory = state->GetFactory()) {
        state->ChangeBehavior(this,
                              factory->CreateBehavior(BehaviorType::Jump));
      }
    }
    return true;
  }
}

void Player::Attack() {}

void Player::ConsumeHoverEnergy(float deltaTime) {
  const auto &legSpec = PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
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
  const auto &legSpec = PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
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

  Vector3 finalPos = {railPos.x, worldY_ + squashGroundedOffsetY_ + animBounceOffsetY_, railPos.z};
  finalPos = Add(finalPos, wallPushOffset_);
  object_->SetTranslate(finalPos);

  // ロックオン中（ステップ・攻撃・ノックバック中以外）は、内部の向き(GetMoveDirection)もロックオン先と一致させる
  // これにより「後ろに下がって離れた直後の攻撃・ステップ」が顔の向きと逆方向になるのを防ぐ
  const bool isActionLocked =
      isDashStepActive_ || isAttackAnimActive_ || isDashAttackActive_ || isKnockback_;
  if (!isActionLocked && lockedTarget_ && !lockedTarget_->IsDead()) {
    Vector3 toTarget = lockedTarget_->GetWorldPosition() - finalPos;
    float dot = toTarget.x * railDir.x + toTarget.z * railDir.z;
    int lockDir = (dot >= 0.0f) ? 1 : -1;
    SetFacingDirection(lockDir);
  }

  // ノックバック中は向きを変更せず直前の向きを固定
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

  // ロックオン中はターゲット方向へ滑らかに顔（正面）と上下視線を向ける
  // ただしステップ・近接攻撃中は、アクションの向き(currentAngle_)と顔の向きを一致させる
  if (!isDisplayAngleInitialized_) {
    displayAngle_ = currentAngle_;
    isDisplayAngleInitialized_ = true;
  }

  float targetYaw = currentAngle_;
  float targetPitch = 0.0f;
  if (!isDashStepActive_ && !isAttackAnimActive_ &&
      lockedTarget_ && !lockedTarget_->IsDead() && !isKnockback_) {
    Vector3 toTarget = lockedTarget_->GetWorldPosition() - finalPos;
    float horizDist = std::sqrt(toTarget.x * toTarget.x + toTarget.z * toTarget.z);
    if (horizDist > 0.001f) {
      targetYaw = std::atan2(toTarget.x, toTarget.z);
      targetPitch = std::clamp(std::atan2(-toTarget.y, horizDist) * 0.5f, -0.35f, 0.35f);
    }
  }

  const float twoPi = 2.0f * std::numbers::pi_v<float>;
  float angleDiff = std::fmod(targetYaw - displayAngle_, twoPi);
  if (angleDiff > std::numbers::pi_v<float>) {
    angleDiff -= twoPi;
  } else if (angleDiff < -std::numbers::pi_v<float>) {
    angleDiff += twoPi;
  }
  const float lookT = 1.0f - std::exp(-14.0f * deltaTime_);
  displayAngle_ += angleDiff * lookT;
  lockOnLookPitch_ += (targetPitch - lockOnLookPitch_) * lookT;

  object_->SetRotate({animLeanPitch_ + lockOnLookPitch_, displayAngle_, animRollZ_});
  object_->Update();

  // 右手武器（アームキャノン）モデルの置き換え追従更新
  Vector3 forward = {std::sin(displayAngle_), 0.0f, std::cos(displayAngle_)};
  Vector3 rightVec = {std::cos(displayAngle_), 0.0f, -std::sin(displayAngle_)};
  auto rotateLocalOffset = [&](const Vector3 &local) -> Vector3 {
    return rightVec * local.x + Vector3{0.0f, local.y, 0.0f} + forward * local.z;
  };

  if (weaponObject_) {
    const auto &wSpec = PlayerCustomizeManager::GetInstance()->GetCurrentMainWeapon();
    Vector3 rightHandPos = object_->GetSubPartWorldPosition("RightHand") +
                           rotateLocalOffset(rightHandAnim_.translate);
    const Vector3 &offset = IsShootingStance() ? wSpec.handOffsetShooting : wSpec.handOffsetIdle;
    weaponObject_->SetTranslate(rightHandPos + rotateLocalOffset(offset));
    weaponObject_->SetRotate(
        {rightHandAnim_.rotate.x + lockOnLookPitch_, displayAngle_, rightHandAnim_.rotate.z});
    weaponObject_->Update();
  }

  // 両足パーツの置き換え追従更新（カスタム足モデル使用時のみ）
  const auto &legSpec = PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  if (legSpec.useCustomModel && rightFootArmorObj_ && leftFootArmorObj_) {
    Vector3 rFootPos = object_->GetSubPartWorldPosition("RightFoot") +
                       rotateLocalOffset(rightFootAnim_.translate + legSpec.footOffset);
    rightFootArmorObj_->SetTranslate(rFootPos);
    rightFootArmorObj_->SetRotate(
        {rightFootAnim_.rotate.x, displayAngle_, rightFootAnim_.rotate.z});
    rightFootArmorObj_->Update();

    Vector3 lFootPos = object_->GetSubPartWorldPosition("LeftFoot") +
                       rotateLocalOffset(leftFootAnim_.translate + legSpec.footOffset);
    leftFootArmorObj_->SetTranslate(lFootPos);
    leftFootArmorObj_->SetRotate(
        {leftFootAnim_.rotate.x, displayAngle_, leftFootAnim_.rotate.z});
    leftFootArmorObj_->Update();
  }

  // 左手・使い捨て武器モデルの追従更新
  if (disposableWeaponObject_ && HasDisposableWeapon()) {
    Vector3 leftHandPos = object_->GetSubPartWorldPosition("LeftHand");
    Vector3 forward = {std::sin(displayAngle_), 0.0f, std::cos(displayAngle_)};
    bool isFiringDisposable = (disposableWeapon_.recoilTimer > 0.0f);
    float forwardOffset = isFiringDisposable ? 0.26f : 0.16f;
    float verticalOffset = isFiringDisposable ? 0.02f : -0.04f;
    disposableWeaponObject_->SetTranslate(leftHandPos + forward * forwardOffset +
                                          Vector3{0.0f, verticalOffset, 0.0f});
    disposableWeaponObject_->SetRotate(
        {leftHandAnim_.rotate.x + lockOnLookPitch_, displayAngle_, leftHandAnim_.rotate.z});
    disposableWeaponObject_->Update();
  }

  // 投げ捨てた使い捨て武器モデルの更新
  if (discardedWeaponObject_ && discardedWeapon_.isActive) {
    float t = std::clamp(discardedWeapon_.timer /
                             (std::max)(discardedWeapon_.duration, 0.001f),
                         0.0f, 1.0f);
    float scaleFactor = (t > 0.6f) ? (1.0f - (t - 0.6f) / 0.4f) : 1.0f;
    discardedWeaponObject_->SetTranslate(discardedWeapon_.position);
    discardedWeaponObject_->SetRotate(discardedWeapon_.rotate);
    discardedWeaponObject_->SetScale(
        {discardedWeapon_.baseScale.x * scaleFactor,
         discardedWeapon_.baseScale.y * scaleFactor,
         discardedWeapon_.baseScale.z * scaleFactor});
    discardedWeaponObject_->Update();
  }

  // コライダーの回転（Quaternion）とワールド座標の同期（オフセットや半径の初期設定はApplyColliderConfigで1回のみ実施）
  if (auto *col = GetCollider()) {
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
  auto floorRay = GetRayInfo("Floor");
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

  // 奈落の最低保証（落下・死の防止処理：既存のコードを維持）
  if (!hitFloor &&
      worldY_ <= rayHitParam_.minY + config_.collider.heightOffset) {
    worldY_ = rayHitParam_.minY + config_.collider.heightOffset;
    velocity_.y = 0.0f;
    isGrounded_ = true;
    isJumping_ = false;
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
    if (isTouchingWall_ && gravityScale_ > 0.0f &&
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
    const float kMinFallSpeed = 1.2f;
    if (landingFallSpeed_ >= kMinFallSpeed) {
      // 落下速度が大きいほど潰れを強くする（最大1.0）
      float speedFactor =
          std::clamp((landingFallSpeed_ - kMinFallSpeed) / 12.0f, 0.35f, 1.0f);
      float squashIntensity =
          -config_.juice.landSquashIntensityMax * speedFactor;
      TriggerSquashStretch(squashIntensity, config_.juice.landSquashDuration);
    }

    // 重量級メカの着地怯み（硬直・ブレーキ・カメラ微振動）
    if (landingFallSpeed_ >= config_.movement.landingStaggerMinFallSpeed) {
      float staggerFactor = std::clamp(
          (landingFallSpeed_ - config_.movement.landingStaggerMinFallSpeed) /
              16.0f,
          0.6f, 1.25f);
      landingRecoveryTimer_ =
          config_.movement.landingStaggerDuration * staggerFactor;
      isDashing_ = false;
      if (scene_) {
        scene_->RequestCameraShake(0.08f, 0.35f * staggerFactor);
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
  for (const auto &rayInfo : rayList_) {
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
          auto sweepHits = Physics::RaycastAll(sweepRay, triangles, 1000.0f,
                                               CollisionLayer::All);
          for (const auto &hit : sweepHits) {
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
  for (auto &rayInfo : rayList_) {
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
        auto hits = Physics::RaycastAll(multiRay, triangles, 1000.0f,
                                        CollisionLayer::All);
        for (const auto &hit : hits) {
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
    const auto *lw = GetRayInfo("LeftWall");
    const auto *rw = GetRayInfo("RightWall");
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
    const auto *fw = GetRayInfo("FrontWall");
    const auto *bw = GetRayInfo("BackWall");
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

  for (auto &rayInfo : rayList_) {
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
      auto hits = Physics::RaycastAll(rayInfo.ray, triangles, 1000.0f,
                                      CollisionLayer::All);
      for (const auto &hit : hits) {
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
  auto floorRayCheck = GetRayInfo("Floor");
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
  auto floorRay = GetRayInfo("Floor");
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

  auto commands = inputHandler_->HandleInput();
  for (auto &command : commands) {
    if (command && command->GetType() == CommandType::LockOnToggle) {
      ToggleManualLockOn();
      continue;
    }
    if (auto *state = stateHolder_.Get()) {
      state->HandleInput(this, command.get());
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
    if (auto *state = stateHolder_.Get()) {
      if (state->GetFactory()) {
        state->ChangeBehavior(
            this, state->GetFactory()->CreateBehavior(BehaviorType::Root));
      }
    }
  }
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

  if (auto *behavior = GetBehavior()) {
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
  for (const auto &rayInfo : rayList_) {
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
  if (auto *state = stateHolder_.Get()) {
    state->ChangeBehavior(this, std::move(newBehavior));
  }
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
  const auto *behavior = GetBehavior();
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
  if (const auto *behavior = GetBehavior()) {
    return behavior->IsAttacking();
  }
  return false;
}

bool Player::TryConsumeMeleeHit(Enemy *candidate) {
  if (hasHitCurrentMeleeAttack_ || !candidate) {
    return false;
  }
  // ロックオン対象が生存していて攻撃ヒットボックス内にいる場合、他ターゲットにヒット枠を譲らせる
  if (lockedTarget_ && !lockedTarget_->IsDead() && candidate != lockedTarget_ &&
      attackCollider_ && lockedTarget_->GetCollider()) {
    auto atkAABBs = attackCollider_->GetWorldAABBs();
    auto atkSpheres = attackCollider_->GetWorldSpheres();
    auto lockSpheres = lockedTarget_->GetCollider()->GetWorldSpheres();
    bool lockInRange = false;
    for (const auto &box : atkAABBs) {
      for (const auto &es : lockSpheres) {
        if (Physics::Intersect(box, es)) {
          lockInRange = true;
          break;
        }
      }
      if (lockInRange)
        break;
    }
    if (!lockInRange) {
      for (const auto &as : atkSpheres) {
        for (const auto &es : lockSpheres) {
          if (Physics::Intersect(as, es)) {
            lockInRange = true;
            break;
          }
        }
        if (lockInRange)
          break;
      }
    }
    if (lockInRange) {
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
  TriggerInvincibility(0.3f);

  // ロックオン近接がヒットした際、接近範囲(rushMaxRange)内に別の生存中の敵がいればスロー発動＆次の敵へロックオン
  if (isDashAttackActive_ || IsLockOnActive()) {
    auto *gameScene = dynamic_cast<GameScene *>(scene_);
    if (gameScene && camera_) {
      const Vector3 myPos = GetWorldPosition();
      const float chainRangeSq =
          config_.lockOn.rushMaxRange * config_.lockOn.rushMaxRange;
      Enemy *nextTarget = nullptr;
      float bestDistSq = chainRangeSq;

      for (const auto &enemyPtr : gameScene->GetEnemies()) {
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
        lockedTarget_ = nextTarget;
        lockOnAcquireAnimTimer_ = 0.22f;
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
  squashStretch_.intensityY = intensityY;
  squashStretch_.duration = duration;
  squashStretch_.timer = 0.0f;
  squashStretch_.isActive = true;
}

void Player::UpdateSquashStretch() {
  if (!object_)
    return;

  float currentOffsetY = 0.0f;

  if (squashStretch_.isActive && squashStretch_.duration > 0.0f) {
    squashStretch_.timer += deltaTime_;
    float progress = squashStretch_.timer / squashStretch_.duration;

    if (progress >= 1.0f) {
      squashStretch_.isActive = false;
      currentOffsetY = 0.0f;
    } else if (squashStretch_.intensityY < 0.0f) {
      // 着地・踏み込み時：油圧サスペンションのように素早く沈み込み、重々しく立ち上がる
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
      // ジャンプ時：減衰サイン波
      float damp = expf(-4.2f * progress);
      float wave = cosf(progress * std::numbers::pi_v<float> * 2.5f) * damp;
      currentOffsetY = squashStretch_.intensityY * wave;
    }
  } else if (!isGrounded_ && velocity_.y < -6.0f) {
    // 空中高速落下中の風圧ストレッチ（微小な縦伸び予兆）
    float fallFactor = std::clamp((-velocity_.y - 6.0f) / 15.0f, 0.0f, 1.0f);
    currentOffsetY = 0.10f * fallFactor;
  }

  // 歩行・待機時の微小スカッシュ＆ストレッチを加算
  currentOffsetY += animScaleOffsetY_;

  float targetScaleY = (std::max)(1.0f + currentOffsetY, 0.35f);
  // メカ筐体らしく、沈み込み時の横膨張を抑える（ゴムのような過度な膨張を防ぐ）
  float targetScaleXZ = (currentOffsetY < 0.0f)
                            ? (1.0f - currentOffsetY * 0.18f)
                            : sqrtf(1.0f / targetScaleY);

  Vector3 finalScale = {baseScale_.x * targetScaleXZ,
                        baseScale_.y * targetScaleY,
                        baseScale_.z * targetScaleXZ};
  object_->SetScale(finalScale);

  // 1m立方体（中心原点）が着地で縮む際、底面が地面から浮かないよう足元基準にY座標を補正
  if (isGrounded_ && currentOffsetY < 0.0f) {
    squashGroundedOffsetY_ =
        (finalScale.y - baseScale_.y) * config_.collider.heightOffset;
  } else {
    squashGroundedOffsetY_ = 0.0f;
  }
}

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

Vector3 Player::GetMainWeaponMuzzleWorldPosition() const {
  const auto &wSpec = PlayerCustomizeManager::GetInstance()->GetCurrentMainWeapon();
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
  const auto &wSpec = PlayerCustomizeManager::GetInstance()->GetCurrentMainWeapon();
  if (weaponObject_) {
    weaponObject_->SetModel(wSpec.modelName);
    weaponObject_->SetTexture(wSpec.texturePath);
    weaponObject_->SetModelColor(wSpec.color);
    weaponObject_->SetScale(wSpec.scale);
  }

  const auto &legSpec = PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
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
  const auto &wSpec = PlayerCustomizeManager::GetInstance()->GetCurrentMainWeapon();
  shootCooldownTimer_ = wSpec.fireInterval;
  shootSlowdownTimer_ = 0.14f;
  shootRecoilTimer_ = 0.08f;

  shootHeat_ += wSpec.heatPerShot;
  if (shootHeat_ >= config_.rapidFire.maxHeat) {
    shootHeat_ = config_.rapidFire.maxHeat;
    isShootOverheated_ = true;
  }
}

void Player::StartAttackAnimation() {
  isAttackAnimActive_ = true;
  attackAnimTimer_ = 0.0f;
}

void Player::StopAttackAnimation() { isAttackAnimActive_ = false; }

void Player::UpdateSubPartAnimation() {
  if (!object_) {
    return;
  }

  const EulerTransform kNeutral = {
      {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
  EulerTransform targetRightHand = kNeutral;
  EulerTransform targetLeftHand = kNeutral;
  EulerTransform targetRightFoot = kNeutral;
  EulerTransform targetLeftFoot = kNeutral;

  // 1. 高速ダッシュ・歩行・ダッシュ・空中・待機モーション
  float targetBounceY = 0.0f;
  float targetLeanPitch = 0.0f;
  float targetRollZ = 0.0f;
  float targetScaleY = 0.0f;

  if (isDashStepActive_) {
    // 高速ダッシュ（旧ダッシュアタックの攻撃判定なし）ポーズ：腕を後ろへ引き足を大きく前後に開く
    targetLeanPitch = 0.22f;
    targetRightHand.translate = {0.04f, 0.05f, -0.22f};
    targetRightHand.rotate = {0.85f, 0.0f, -0.15f};
    targetLeftHand.translate = {-0.04f, 0.05f, -0.22f};
    targetLeftHand.rotate = {0.85f, 0.0f, 0.15f};
    targetRightFoot.translate = {0.0f, 0.04f, -0.18f};
    targetRightFoot.rotate = {0.65f, 0.0f, 0.0f};
    targetLeftFoot.translate = {0.0f, 0.06f, 0.18f};
    targetLeftFoot.rotate = {-0.65f, 0.0f, 0.0f};
  } else if (isGrounded_ &&
             (moveState_ == MoveState::Walk || moveState_ == MoveState::Dash)) {
    const bool dashing = (moveState_ == MoveState::Dash);
    const float freq = dashing ? 16.0f : 10.5f;
    const float handSwingZ = dashing ? 0.24f : 0.16f;
    const float handSwingRotX = dashing ? 0.78f : 0.52f;
    const float footSwingZ = dashing ? 0.22f : 0.15f;
    const float footSwingRotX = dashing ? 0.72f : 0.50f;
    const float footLiftY = dashing ? 0.08f : 0.05f;

    walkAnimTimer_ += deltaTime_ * freq;
    const float s = std::sin(walkAnimTimer_);
    const float bounce = std::abs(s);

    // 本体の上下バウンス＋前傾＋微小ロール＋スカッシュ＆ストレッチ
    targetBounceY = bounce * (dashing ? 0.08f : 0.045f);
    targetLeanPitch = dashing ? 0.16f : 0.07f;
    targetRollZ = s * 0.035f;
    targetScaleY = (bounce - 0.5f) * 0.06f;

    // 右手・左足が同位相、左手・右足が逆位相（腕の開きも付与）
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
  } else if (isGrounded_ && moveState_ == MoveState::Idle &&
             !isAttackAnimActive_ && !IsShootingStance()) {
    // 待機時：呼吸に合わせた体の微小伸縮と構え揺れ
    idleAnimTimer_ += deltaTime_ * 2.8f;
    float breath = std::sin(idleAnimTimer_);
    targetBounceY = breath * 0.012f;
    targetScaleY = breath * 0.02f;

    targetRightHand.translate = {0.0f, breath * 0.02f, 0.02f};
    targetRightHand.rotate = {0.08f, 0.0f, -0.08f};
    targetLeftHand.translate = {0.0f, breath * 0.02f, -0.02f};
    targetLeftHand.rotate = {-0.08f, 0.0f, 0.08f};
  } else if (!isGrounded_) {
    // 空中時は軽いジャンプ・落下ポーズ
    targetRightHand.translate = {0.04f, 0.08f, -0.05f};
    targetRightHand.rotate = {0.25f, 0.0f, -0.20f};
    targetLeftHand.translate = {-0.04f, 0.08f, 0.05f};
    targetLeftHand.rotate = {-0.25f, 0.0f, 0.20f};
    targetRightFoot.translate = {0.0f, 0.03f, -0.08f};
    targetRightFoot.rotate = {0.25f, 0.0f, 0.0f};
    targetLeftFoot.translate = {0.0f, 0.05f, 0.08f};
    targetLeftFoot.rotate = {-0.25f, 0.0f, 0.0f};
  } else {
    // 待機時はサイクルをリセットしニュートラルへ戻す
    walkAnimTimer_ = 0.0f;
  }

  // 2. 近接攻撃モーション（左手でパンチ／パイルバンカー）
  float leftArmBlendSpeed = 16.0f;
  float rightArmBlendSpeed = 16.0f;
  const bool shooting = IsShootingStance();

  if (isAttackAnimActive_) {
    leftArmBlendSpeed = 35.0f;
    if (!shooting) {
      rightArmBlendSpeed = 30.0f;
    }
    attackAnimTimer_ += deltaTime_;

    const auto &atk = config_.attackAction;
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
      // Phase 1: 予備動作（左腕を引いてタメを作る）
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
      // Phase 2: 踏み込み打撃（左腕を前方へ鋭く突き出す）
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
      // Phase 3: フォロースルー（構えを戻す）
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

    // 立ち止まって攻撃しているときは足も踏ん張りスタンスにする
    if (isGrounded_ && moveState_ == MoveState::Idle) {
      targetRightFoot.translate = {0.04f, 0.0f, 0.12f};
      targetRightFoot.rotate = {-0.25f, 0.0f, 0.0f};
      targetLeftFoot.translate = {-0.04f, 0.0f, -0.10f};
      targetLeftFoot.rotate = {0.25f, 0.0f, 0.0f};
    }
  }

  // 3. マシンガン（アームキャノン）攻撃モーション（通常角度のまま前方へ突き出してリコイル振動）
  if (shooting) {
    rightArmBlendSpeed = 35.0f;
    float recoil = std::clamp(shootRecoilTimer_ / 0.08f, 0.0f, 1.0f);
    targetRightHand.translate = {0.0f, 0.01f, 0.22f - 0.09f * recoil};
    targetRightHand.rotate = {-0.06f * recoil, 0.0f, 0.0f};
  }

  // 3.5. 左手の使い捨て武器構え・リコイル＆投げ捨てモーション
  if (!isAttackAnimActive_) {
    if (discardAnimTimer_ > 0.0f) {
      leftArmBlendSpeed = 30.0f;
      float p = 1.0f - std::clamp(discardAnimTimer_ / 0.28f, 0.0f, 1.0f);
      // 手前から後方上へ左腕を振り払う捨てモーション
      targetLeftHand.translate = {-0.08f - 0.08f * p, 0.06f + 0.14f * p,
                                  0.14f - 0.34f * p};
      targetLeftHand.rotate = {-0.9f + 1.85f * p, 0.0f, -0.35f - 0.55f * p};
    } else if (HasDisposableWeapon()) {
      bool firingDisp = (disposableWeapon_.recoilTimer > 0.0f);
      leftArmBlendSpeed = firingDisp ? 35.0f : 18.0f;
      float recoil = std::clamp(disposableWeapon_.recoilTimer / 0.08f, 0.0f, 1.0f);
      targetLeftHand.translate = {0.04f, 0.05f + 0.02f * recoil,
                                  0.20f - 0.07f * recoil};
      targetLeftHand.rotate = {-1.25f - 0.25f * recoil, 0.0f, 0.0f};
    }
  }

  // 4. 指数減衰補間で滑らかに各サブパーツ・本体姿勢へ反映
  const float bodyT = 1.0f - std::exp(-14.0f * deltaTime_);
  animBounceOffsetY_ += (targetBounceY - animBounceOffsetY_) * bodyT;
  animLeanPitch_ += (targetLeanPitch - animLeanPitch_) * bodyT;
  animRollZ_ += (targetRollZ - animRollZ_) * bodyT;
  animScaleOffsetY_ += (targetScaleY - animScaleOffsetY_) * bodyT;

  const float rightArmT = 1.0f - std::exp(-rightArmBlendSpeed * deltaTime_);
  const float leftArmT = 1.0f - std::exp(-leftArmBlendSpeed * deltaTime_);
  const float footT = 1.0f - std::exp(-16.0f * deltaTime_);

  rightHandAnim_ = LerpSubPartTransform(rightHandAnim_, targetRightHand, rightArmT);
  leftHandAnim_ = LerpSubPartTransform(leftHandAnim_, targetLeftHand, leftArmT);
  rightFootAnim_ = LerpSubPartTransform(rightFootAnim_, targetRightFoot, footT);
  leftFootAnim_ = LerpSubPartTransform(leftFootAnim_, targetLeftFoot, footT);

  // カスタムパーツへ置き換えるため、右手は常時・両足はカスタム足装備時のみスケール0で非表示化
  const auto &legSpec = PlayerCustomizeManager::GetInstance()->GetCurrentLegPart();
  EulerTransform hiddenRightHand = rightHandAnim_;
  hiddenRightHand.scale = {0.0f, 0.0f, 0.0f};
  EulerTransform appliedRightFoot = rightFootAnim_;
  EulerTransform appliedLeftFoot = leftFootAnim_;
  if (legSpec.useCustomModel) {
    appliedRightFoot.scale = {0.0f, 0.0f, 0.0f};
    appliedLeftFoot.scale = {0.0f, 0.0f, 0.0f};
  }

  object_->SetSubPartTransform("RightHand", hiddenRightHand);
  object_->SetSubPartTransform("LeftHand", leftHandAnim_);
  object_->SetSubPartTransform("RightFoot", appliedRightFoot);
  object_->SetSubPartTransform("LeftFoot", appliedLeftFoot);
}

void Player::BindDefaultSubParts(Object3d *obj) {
  if (!obj) {
    return;
  }
  obj->AutoDetectSubParts();
  obj->BindSubPartByNearestPos("RightHand", {  0.505f, -0.162f, -0.024f });
  obj->BindSubPartByNearestPos("LeftHand",  { -0.505f, -0.162f, -0.024f });
  obj->BindSubPartByNearestPos("RightFoot", {  0.175f, -0.351f,  0.0f   });
  obj->BindSubPartByNearestPos("LeftFoot",  { -0.175f, -0.351f,  0.0f   });
  obj->ResetSubParts();
}

void Player::ApplySubPartWalkAnimation(Object3d *obj, const Vector3 &basePos,
                                       const Vector3 &baseRotate,
                                       float &animTimer, float deltaTime,
                                       bool isDashing, bool isIdle) {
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
    // 待機時：呼吸に合わせた体の伸縮と軽い構えポーズ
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

    // 本体の上下バウンス＋前傾姿勢＋スカッシュ＆ストレッチ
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

void Player::ApplySubPartDownPose(Object3d *obj) {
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

bool Player::IsWorldPosInCamera(const Vector3 &worldPos,
                                  float ndcMargin) const {
  if (!camera_) {
    return false;
  }
  const Matrix4x4 &mat = camera_->GetViewProtectionMatrix();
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

void Player::ToggleManualLockOn() {
  isManualLockOnEnabled_ = !isManualLockOnEnabled_;
  if (!isManualLockOnEnabled_ && autoLockOnTimer_ <= 0.0f && !isDashAttackActive_) {
    lockedTarget_ = nullptr;
  }
}

void Player::CancelLockOn() {
  lockedTarget_ = nullptr;
  autoLockOnTimer_ = 0.0f;
  isManualLockOnEnabled_ = false;
}

void Player::TriggerAutoLockOn(float duration) {
  autoLockOnTimer_ = (std::max)(autoLockOnTimer_, duration);
}

void Player::TryTriggerNearEnemyDodgeSlow() {
  auto *gameScene = dynamic_cast<GameScene *>(scene_);
  if (!gameScene || gameScene->IsSlowMotionCooldownActive()) {
    return;
  }

  const Vector3 myPos = GetWorldPosition();
  constexpr float kNearEnemyRadiusSq = 4.5f * 4.5f;
  for (const auto &enemyPtr : gameScene->GetEnemies()) {
    Enemy *enemy = enemyPtr.get();
    if (!enemy || enemy->IsDead()) {
      continue;
    }
    Vector3 diff = enemy->GetWorldPosition() - myPos;
    float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
    if (distSq <= kNearEnemyRadiusSq) {
      gameScene->TriggerSlowMotion(0.65f, 0.32f, 0.30f, 0.55f);
      break;
    }
  }
}

void Player::UpdateLockOnTarget() {
  if (autoLockOnTimer_ > 0.0f) {
    autoLockOnTimer_ = (std::max)(0.0f, autoLockOnTimer_ - deltaTime_);
  }

  // ロックオン急接近移動中も、現在のターゲットが死亡していたら解除
  if (isLockOnRushing_ && lockedTarget_ && lockedTarget_->IsDead()) {
    lockedTarget_ = nullptr;
  }

  // ロックオンしていた敵が倒されたら手動ロックオンを解除する
  if (lockedTarget_ && lockedTarget_->IsDead()) {
    lockedTarget_ = nullptr;
    isManualLockOnEnabled_ = false;
  }

  // ダッシュ攻撃中は現在のターゲットを優先維持（死亡なら解除）
  if (isDashAttackActive_ && lockedTarget_) {
    return;
  }

  // 手動・自動ロックオンがどちらも無効ならターゲット解除して終了
  if (!IsLockOnActive()) {
    lockedTarget_ = nullptr;
    return;
  }

  Enemy *prevTarget = lockedTarget_;
  lockedTarget_ = nullptr;

  auto *gameScene = dynamic_cast<GameScene *>(scene_);
  if (!gameScene || !isAlive_ || !camera_) {
    return;
  }

  const Vector3 myPos = GetWorldPosition();
  Vector3 facing = GetDirection() * static_cast<float>(GetMoveDirection());
  float fLen = std::sqrt(facing.x * facing.x + facing.y * facing.y + facing.z * facing.z);
  if (fLen > 1e-4f) {
    facing = facing / fLen;
  } else {
    facing = {0.0f, 0.0f, 1.0f};
  }

  const float maxRangeSq = config_.lockOn.maxRange * config_.lockOn.maxRange;
  float bestScore = FLT_MAX;

  for (const auto &enemyPtr : gameScene->GetEnemies()) {
    Enemy *enemy = enemyPtr.get();
    if (!enemy || enemy->IsDead()) {
      continue;
    }

    Vector3 enemyPos = enemy->GetWorldPosition();
    // カメラ内の敵のみロックオン対象にする
    if (!IsWorldPosInCamera(enemyPos, config_.lockOn.cameraNdcMargin)) {
      continue;
    }

    Vector3 diff = enemyPos - myPos;
    float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
    if (distSq > maxRangeSq) {
      continue;
    }

    float dist = std::sqrt(distSq);
    float dot = 0.0f;
    if (dist > 1e-4f) {
      dot = (diff.x * facing.x + diff.y * facing.y + diff.z * facing.z) / dist;
    }

    // 向いている方向の敵を優先（後方だとスコアにペナルティ）
    float score = dist * (dot >= 0.0f ? 0.85f : 1.45f);
    if (score < bestScore) {
      bestScore = score;
      lockedTarget_ = enemy;
    }
  }

  // 新しいターゲットにロックオンした瞬間にカーソル収束アニメーションを発火
  if (lockedTarget_ && lockedTarget_ != prevTarget) {
    lockOnAcquireAnimTimer_ = 0.22f;
  }
}

void Player::UpdateLockOnCursor() {
  isLockOnTargetVisible_ = false;
  isLockOnMouseIconVisible_ = false;
  if (!lockedTarget_ || lockedTarget_->IsDead() || !camera_ || !isAlive_) {
    return;
  }

  Vector3 targetPos = lockedTarget_->GetWorldPosition();
  const Matrix4x4 &mat = camera_->GetViewProtectionMatrix();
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

  lockOnPulseTimer_ += deltaTime_;
  if (lockOnAcquireAnimTimer_ > 0.0f) {
    lockOnAcquireAnimTimer_ = (std::max)(0.0f, lockOnAcquireAnimTimer_ - deltaTime_);
  }

  float acquireRatio = lockOnAcquireAnimTimer_ / 0.22f;
  float acquireScale = 1.0f + acquireRatio * 1.4f;
  float pulse = 1.0f + 0.12f * std::sin(lockOnPulseTimer_ * 8.0f);
  float radius = config_.lockOn.cursorBaseSize * 0.5f * acquireScale * pulse;
  float baseRot = lockOnPulseTimer_ * 2.2f + acquireRatio * 1.8f;

  // ダッシュ中／ダッシュ攻撃中は攻撃連動可能を示すオレンジレッド、通常はシアン
  Vector4 cursorColor = (isDashing_ || isDashAttackActive_)
                            ? Vector4{1.0f, 0.35f, 0.12f, 0.98f}
                            : Vector4{0.2f, 0.95f, 1.0f, 0.92f};
  float barLength = (isDashing_ || isDashAttackActive_) ? 22.0f : 18.0f;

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

  // ロックオン攻撃可能（ダッシュ中かつ突進中でない）ならカーソルの上にマウス左ボタンマークを表示
  if (isDashing_ && !isDashAttackActive_) {
    isLockOnMouseIconVisible_ = true;
    float bounceY = std::sin(lockOnPulseTimer_ * 10.0f) * 3.0f;
    float mx = sx;
    float my = sy - (config_.lockOn.cursorBaseSize * 0.65f + 22.0f) + bounceY;
    float blink = 0.5f + 0.5f * std::sin(lockOnPulseTimer_ * 14.0f);
    Vector4 leftBtnColor = {1.0f, 0.35f + 0.55f * blink, 0.10f + 0.25f * blink, 1.0f};

    // 0: 外枠（黒半透明）, 1: 本体下部, 2: 左クリックボタン（強調）, 3: 右クリックボタン（暗色）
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

void Player::DrawUI() {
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

      auto hits = Physics::RaycastAll(verticalRay, triangles, 1000.0f,
                                      CollisionLayer::All);
      for (const auto &hit : hits) {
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
  disposableWeapon_.type = type;
  disposableWeapon_.maxAmmo = (std::max)(1, ammo);
  disposableWeapon_.ammo = disposableWeapon_.maxAmmo;
  disposableWeapon_.fireCooldown = 0.0f;
  disposableWeapon_.recoilTimer = 0.0f;
  disposableWeapon_.shotCount = 0;

  if (disposableWeaponObject_) {
    if (type == DisposableWeaponType::MachineGun) {
      disposableWeaponObject_->SetModelColor({0.95f, 0.55f, 0.15f, 1.0f});
      disposableWeaponObject_->SetScale({0.17f, 0.19f, 0.52f});
    }
  }
}

void Player::DiscardDisposableWeapon() {
  if (disposableWeapon_.type == DisposableWeaponType::None) {
    return;
  }

  // 左手位置から後方斜め上へ放り投げる演出を開始
  discardedWeapon_.isActive = true;
  discardedWeapon_.timer = 0.0f;
  if (object_) {
    discardedWeapon_.position = object_->GetSubPartWorldPosition("LeftHand");
  } else {
    discardedWeapon_.position = GetWorldPosition();
  }
  Vector3 forward = GetDirection() * static_cast<float>(GetMoveDirection());
  float fLen = std::sqrt(forward.x * forward.x + forward.y * forward.y +
                         forward.z * forward.z);
  forward = (fLen > 1e-4f) ? (forward / fLen) : Vector3{0.0f, 0.0f, 1.0f};
  Vector3 backDir = {-forward.x, 0.0f, -forward.z};

  discardedWeapon_.velocity = backDir * 4.5f + Vector3{0.0f, 5.5f, 0.0f};
  discardedWeapon_.rotate = {leftHandAnim_.rotate.x, currentAngle_,
                             leftHandAnim_.rotate.z};
  discardedWeapon_.angularVel = {9.0f, 5.5f, -7.0f};

  if (discardedWeaponObject_) {
    discardedWeaponObject_->SetModelColor({0.95f, 0.55f, 0.15f, 1.0f});
  }

  // 左腕の振り払い捨てモーションを開始
  discardAnimTimer_ = 0.28f;

  // スロットをクリアして通常の近接攻撃状態へ戻す
  disposableWeapon_.type = DisposableWeaponType::None;
  disposableWeapon_.ammo = 0;
  disposableWeapon_.fireCooldown = 0.0f;
  disposableWeapon_.recoilTimer = 0.0f;
}

void Player::UseDisposableWeapon() {
  if (!HasDisposableWeapon() || disposableWeapon_.fireCooldown > 0.0f) {
    return;
  }

  auto *gameScene = dynamic_cast<GameScene *>(scene_);
  if (!gameScene) {
    return;
  }

  if (disposableWeapon_.type == DisposableWeaponType::MachineGun) {
    const auto &rfConfig = config_.rapidFire;
    disposableWeapon_.fireCooldown = rfConfig.fireInterval * 0.85f;
    disposableWeapon_.recoilTimer = 0.08f;
    disposableWeapon_.shotCount++;

    PlayHitSE();
    if (!IsLandingStaggered()) {
      TriggerSquashStretch(-0.04f, 0.05f);
    }

    float spreadPattern =
        std::sin(static_cast<float>(disposableWeapon_.shotCount) * 2.7f) *
            rfConfig.bulletSpreadY +
        0.015f;
    Vector2 finalDir = {static_cast<float>(GetMoveDirection()), spreadPattern};
    finalDir = Normalize(finalDir);

    float startProgress = GetRailProgress();
    if (const RailPath *rail = GetRailPath()) {
      float muzzleDist = GetCurrentDistance() +
                         static_cast<float>(GetMoveDirection()) * 0.65f;
      startProgress = rail->GetTFromDistance(muzzleDist);
    }

    Projectile::ProjectileSpawnParam param;
    param.position = {startProgress, worldY_};
    param.direction = finalDir;
    param.speed = rfConfig.bulletSpeed * 1.05f;
    gameScene->AddProjectile(param, Projectile::ProjectileOwner::Player);

    disposableWeapon_.ammo--;
    if (disposableWeapon_.ammo <= 0) {
      DiscardDisposableWeapon();
    }
  }
}

void Player::UpdateDisposableWeapon() {
  if (disposableWeapon_.fireCooldown > 0.0f) {
    disposableWeapon_.fireCooldown =
        (std::max)(0.0f, disposableWeapon_.fireCooldown - deltaTime_);
  }
  if (disposableWeapon_.recoilTimer > 0.0f) {
    disposableWeapon_.recoilTimer =
        (std::max)(0.0f, disposableWeapon_.recoilTimer - deltaTime_);
  }
  if (discardAnimTimer_ > 0.0f) {
    discardAnimTimer_ = (std::max)(0.0f, discardAnimTimer_ - deltaTime_);
  }

  if (discardedWeapon_.isActive) {
    discardedWeapon_.timer += deltaTime_;
    discardedWeapon_.velocity.y += -22.0f * deltaTime_;
    discardedWeapon_.position =
        discardedWeapon_.position + discardedWeapon_.velocity * deltaTime_;
    discardedWeapon_.rotate =
        discardedWeapon_.rotate + discardedWeapon_.angularVel * deltaTime_;
    if (discardedWeapon_.timer >= discardedWeapon_.duration) {
      discardedWeapon_.isActive = false;
    }
  }
}

void Player::DrawDisposableWeaponDebugUI() {
#ifdef USE_IMGUI
  const char *dispWeaponName =
      (disposableWeapon_.type == DisposableWeaponType::MachineGun)
          ? "MachineGun"
          : "None";
  ImGui::Text("Equipped: %s (Ammo: %d / %d)", dispWeaponName,
              disposableWeapon_.ammo, disposableWeapon_.maxAmmo);

  static int grantAmmo = 30;
  ImGui::SliderInt("Grant Ammo", &grantAmmo, 1, 100);
  if (ImGui::Button("Acquire Disposable MachineGun")) {
    AcquireDisposableWeapon(DisposableWeaponType::MachineGun, grantAmmo);
  }
  ImGui::SameLine();
  if (ImGui::Button("Discard Weapon (Q)")) {
    DiscardDisposableWeapon();
  }
#endif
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

    for (const auto &tri : triangles) {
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
