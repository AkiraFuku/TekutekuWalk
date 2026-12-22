#include "Enemy.h"
#include "Camera.h"
#include "CameraController.h"
#include "Collider.h"
#include "EnemyAction.h"
#include "EnemyState.h"
#include "GameScene.h"
#include "JsonConfigHelper.h"
#include "JsonManager.h"
#include "Logger.h"
#include "ModelManager.h"
#include "Object3D.h"
#include "ParticleEmitter.h"
#include "GpuParticleManager.h"
#include "Physics.h"
#include "Player.h"
#include "PlayerDisposableWeapon.h"
#include "PrimitiveDrawer.h"
#include "Projectile.h"
#include "RailMover.h"
#include "RailPath.h"
#include "Robot.h"
#include "enemyBehavior.h"
#include "DamagePopupManager.h"
#include "imgui.h"
#include "EditorManager.h"
#include <format>
#include <cmath>
#include <algorithm>

using namespace F9Engine;


Enemy::Enemy() = default;
Enemy::~Enemy() = default;

void Enemy::SetRobot(std::unique_ptr<Robot> robot) {
  robot_ = std::move(robot);
}

void Enemy::LoadConfig(const std::string &filePath) {
  JsonConfigHelper::LoadConfig(
      "EnemyConfig", filePath, "Enemy", [this](const JsonManager::json &j) {
        JsonConfigHelper::ReadSection(j, "paths", [&](const JsonManager::json &jp) {
          JsonConfigHelper::ReadValue(jp, "modelDir", config_.paths.modelDir);
          JsonConfigHelper::ReadValue(jp, "modelFile", config_.paths.modelFile);
          JsonConfigHelper::ReadValue(jp, "texture", config_.paths.texture);
        });

        JsonConfigHelper::ReadSection(j, "transform", [&](const JsonManager::json &jt) {
          if (jt.contains("scale") && jt["scale"].is_array() &&
              jt["scale"].size() >= 3) {
            config_.transform.scale = {jt["scale"][0].get<float>(),
                                       jt["scale"][1].get<float>(),
                                       jt["scale"][2].get<float>()};
          }
          if (jt.contains("rotate") && jt["rotate"].is_array() &&
              jt["rotate"].size() >= 3) {
            config_.transform.rotate = {jt["rotate"][0].get<float>(),
                                        jt["rotate"][1].get<float>(),
                                        jt["rotate"][2].get<float>()};
          }
        });

        JsonConfigHelper::ReadSection(j, "movement", [&](const JsonManager::json &jm) {
          JsonConfigHelper::ReadValue(jm, "moveSpeed", config_.movement.moveSpeed);
          JsonConfigHelper::ReadValue(jm, "gravity", config_.movement.gravity);
          JsonConfigHelper::ReadValue(jm, "gravityScale", config_.movement.gravityScale);
          JsonConfigHelper::ReadValue(jm, "turnCooldown", config_.movement.turnCooldown);
          JsonConfigHelper::ReadValue(jm, "heightOffset", config_.movement.heightOffset);
        });

        JsonConfigHelper::ReadSection(j, "combat", [&](const JsonManager::json &jc) {
          JsonConfigHelper::ReadValue(jc, "maxHP", config_.combat.maxHP);
          JsonConfigHelper::ReadValue(jc, "hitInvincibilityDuration", config_.combat.hitInvincibilityDuration);
          JsonConfigHelper::ReadValue(jc, "knockbackDuration", config_.combat.knockbackDuration);
          JsonConfigHelper::ReadValue(jc, "knockbackSpeed", config_.combat.knockbackSpeed);
          JsonConfigHelper::ReadValue(jc, "knockbackJumpForce", config_.combat.knockbackJumpForce);
        });

        JsonConfigHelper::ReadSection(j, "hitFeedback", [&](const JsonManager::json &jh) {
          JsonConfigHelper::ReadValue(jh, "meleeHitStop", config_.hitFeedback.meleeHitStop);
          JsonConfigHelper::ReadValue(jh, "meleeShakeDuration", config_.hitFeedback.meleeShakeDuration);
          JsonConfigHelper::ReadValue(jh, "meleeShakeIntensity", config_.hitFeedback.meleeShakeIntensity);
          JsonConfigHelper::ReadValue(jh, "meleeDamagePopup", config_.hitFeedback.meleeDamagePopup);
          JsonConfigHelper::ReadValue(jh, "rocketPunchHitStop", config_.hitFeedback.rocketPunchHitStop);
          JsonConfigHelper::ReadValue(jh, "rocketPunchShakeDuration", config_.hitFeedback.rocketPunchShakeDuration);
          JsonConfigHelper::ReadValue(jh, "rocketPunchShakeIntensity", config_.hitFeedback.rocketPunchShakeIntensity);
          JsonConfigHelper::ReadValue(jh, "defaultBulletDamage", config_.hitFeedback.defaultBulletDamage);
          JsonConfigHelper::ReadValue(jh, "defaultBulletPopup", config_.hitFeedback.defaultBulletPopup);
          JsonConfigHelper::ReadValue(jh, "popupOffsetY", config_.hitFeedback.popupOffsetY);
          JsonConfigHelper::ReadValue(jh, "bulletKnockbackDuration", config_.hitFeedback.bulletKnockbackDuration);
          JsonConfigHelper::ReadValue(jh, "bulletKnockbackTilt", config_.hitFeedback.bulletKnockbackTilt);
          JsonConfigHelper::ReadValue(jh, "deadlyKnockbackTilt", config_.hitFeedback.deadlyKnockbackTilt);
          JsonConfigHelper::ReadValue(jh, "deadlyFlashDuration", config_.hitFeedback.deadlyFlashDuration);
          JsonConfigHelper::ReadValue(jh, "hitFlashDuration", config_.hitFeedback.hitFlashDuration);
          JsonConfigHelper::ReadValue(jh, "flashInterval", config_.hitFeedback.flashInterval);
          JsonConfigHelper::ReadValue(jh, "deathRollSpeed", config_.hitFeedback.deathRollSpeed);
          JsonConfigHelper::ReadValue(jh, "knockbackTiltReturnSpeed", config_.hitFeedback.knockbackTiltReturnSpeed);
          JsonConfigHelper::ReadValue(jh, "knockbackLandEndRatio", config_.hitFeedback.knockbackLandEndRatio);
          JsonConfigHelper::ReadValue(jh, "stanDuration", config_.hitFeedback.stanDuration);
        });

        JsonConfigHelper::ReadSection(j, "collider", [&](const JsonManager::json &jc) {
          JsonConfigHelper::ReadValue(jc, "radius", config_.collider.radius);
        });
      });
}

void Enemy::SaveConfig(const std::string &filePath) {
  nlohmann::json j;

  j["paths"] = {{"modelDir", config_.paths.modelDir},
                {"modelFile", config_.paths.modelFile},
                {"texture", config_.paths.texture}};

  j["transform"] = {{"scale",
                     {config_.transform.scale.x, config_.transform.scale.y,
                      config_.transform.scale.z}},
                    {"rotate",
                     {config_.transform.rotate.x, config_.transform.rotate.y,
                      config_.transform.rotate.z}}};

  j["movement"] = {{"moveSpeed", config_.movement.moveSpeed},
                   {"gravity", config_.movement.gravity},
                   {"gravityScale", config_.movement.gravityScale},
                   {"turnCooldown", config_.movement.turnCooldown},
                   {"heightOffset", config_.movement.heightOffset}};

  j["combat"] = {
      {"maxHP", config_.combat.maxHP},
      {"hitInvincibilityDuration", config_.combat.hitInvincibilityDuration},
      {"knockbackDuration", config_.combat.knockbackDuration},
      {"knockbackSpeed", config_.combat.knockbackSpeed},
      {"knockbackJumpForce", config_.combat.knockbackJumpForce}};

  j["hitFeedback"] = {
      {"meleeHitStop", config_.hitFeedback.meleeHitStop},
      {"meleeShakeDuration", config_.hitFeedback.meleeShakeDuration},
      {"meleeShakeIntensity", config_.hitFeedback.meleeShakeIntensity},
      {"meleeDamagePopup", config_.hitFeedback.meleeDamagePopup},
      {"rocketPunchHitStop", config_.hitFeedback.rocketPunchHitStop},
      {"rocketPunchShakeDuration", config_.hitFeedback.rocketPunchShakeDuration},
      {"rocketPunchShakeIntensity", config_.hitFeedback.rocketPunchShakeIntensity},
      {"defaultBulletDamage", config_.hitFeedback.defaultBulletDamage},
      {"defaultBulletPopup", config_.hitFeedback.defaultBulletPopup},
      {"popupOffsetY", config_.hitFeedback.popupOffsetY},
      {"bulletKnockbackDuration", config_.hitFeedback.bulletKnockbackDuration},
      {"bulletKnockbackTilt", config_.hitFeedback.bulletKnockbackTilt},
      {"deadlyKnockbackTilt", config_.hitFeedback.deadlyKnockbackTilt},
      {"deadlyFlashDuration", config_.hitFeedback.deadlyFlashDuration},
      {"hitFlashDuration", config_.hitFeedback.hitFlashDuration},
      {"flashInterval", config_.hitFeedback.flashInterval},
      {"deathRollSpeed", config_.hitFeedback.deathRollSpeed},
      {"knockbackTiltReturnSpeed", config_.hitFeedback.knockbackTiltReturnSpeed},
      {"knockbackLandEndRatio", config_.hitFeedback.knockbackLandEndRatio},
      {"stanDuration", config_.hitFeedback.stanDuration}};

  j["collider"] = {{"radius", config_.collider.radius}};

  JsonManager::GetInstance()->Save(filePath, j);
}

void Enemy::ApplyColliderConfig() {
  radius_ = config_.collider.radius;
  hitPoints_ = Gauge<int32_t>{config_.combat.maxHP};
  if (auto *col = GetCollider()) {
    col->Initialize(this, radius_);
  }
}

void Enemy::Initialize() {
  // JSON設定の読み込み
  LoadConfig();

  object_ = std::make_unique<Object3d>();
  ModelManager::GetInstance()->CreateSphereModel("Enemy");
  ModelManager::GetInstance()->LoadModel(config_.paths.modelDir,
                                         config_.paths.modelFile);

  // 敵モデルに左右の足メッシュを合成したモデルを生成・共有登録（コンピュートシェーダー変形対応）
  const std::string footModelName = config_.paths.modelFile + "_WithFeet";
  if (!ModelManager::GetInstance()->findModel(footModelName)) {
    if (auto baseModel = ModelManager::GetInstance()->findModel(config_.paths.modelFile)) {
      auto footModel = Model::CreateWithAddedFootSubParts(*baseModel);
      ModelManager::GetInstance()->RegisterModel(footModelName, std::move(footModel));
    }
  }

  object_->Initialize();
  if (ModelManager::GetInstance()->findModel(footModelName)) {
    object_->SetModel(footModelName);
    object_->EnableGpuSubPartAnimation();
  } else {
    object_->SetModel(config_.paths.modelFile);
  }
  animator_.Reset();
  object_->SetTexture(config_.paths.texture);
  object_->SetScale(config_.transform.scale);
  object_->SetRotate(config_.transform.rotate);

  moveSpeed_ = config_.movement.moveSpeed;
  gravityScale_ = config_.movement.gravityScale;
  radius_ = config_.collider.radius;
  hitPoints_ = Gauge<int32_t>{config_.combat.maxHP};

  railMover_ = std::make_unique<RailMover>();
  ChangeBehavior(std::make_unique<EnemyBehaviorPatrol>());
  ChangeState(std::make_unique<StateEnemyNormal>());
  hitParticle_ = std::make_unique<ParticleEmitter>(
      "GameEffects", "", object_->GetTransform(), 3, 10.0f, 0.0f);

  auto collider = std::make_unique<Collider>();
  collider->Initialize(this, radius_);
  SetCollider(std::move(collider));

  object_->Update();
}

void Enemy::Update() {
  movedThisFrame_ = false;

  if (turnCooldownTimer_ > 0.0f) {
    turnCooldownTimer_ -= deltaTime_;
    if (turnCooldownTimer_ < 0.0f) {
      turnCooldownTimer_ = 0.0f;
    }
  }

  if (hitInvincibilityTimer_ > 0.0f) {
    hitInvincibilityTimer_ -= deltaTime_; // 60FPSを想定した減算

    if (hitInvincibilityTimer_ <= 0.0f) {
      hitInvincibilityTimer_ = 0.0f;
      isDamaged_ = false; // クールダウン終了
    }
  }
  if (damageFlashTimer_ > 0.0f) {
    damageFlashTimer_ -= deltaTime_;
    if (damageFlashTimer_ <= 0.0f) {
      damageFlashTimer_ = 0.0f;
      if (object_) {
        object_->SetModelColor({1.0f, 1.0f, 1.0f, 1.0f});
      }
    } else if (object_) {
      // 設定間隔で鮮やかな赤と通常色を高速点滅
      const float flashInterval = (std::max)(0.005f, config_.hitFeedback.flashInterval);
      bool isRedPhase =
          std::fmod(damageFlashTimer_, flashInterval * 2.0f) > flashInterval;
      object_->SetModelColor(isRedPhase ? Vector4{1.0f, 0.15f, 0.15f, 1.0f}
                                        : Vector4{1.0f, 1.0f, 1.0f, 1.0f});
    }
  }
  RayCastUpdate();

  if (isKnockback_) {
    HandleKnockback();
  } else {
    // 1. ノックバック中でない場合のみ現在の状態を更新
    stateHolder_.Update(this);
  }

  // 3. ステージめり込み自動修正と足アニメーション・物理・レール座標の更新
  ResolveStagePenetration();
  UpdateFootAnimation();
  UpdatePhysics();

  if (auto *col = GetCollider()) {
    col->Update();
  }
}

void Enemy::UpdateTransform() {
  RayCastUpdate();
  if (IsRayHit()) {
    worldY_ = GetRayHitPoint().y + config_.movement.heightOffset;
  }
  ResolveStagePenetration();
  UpdatePhysics();
  if (auto *col = GetCollider()) {
    col->Update();
  }
}

void Enemy::ImGuiDrawDebugInfo() {
#ifdef USE_IMGUI
  std::string enemyId = std::format("Enemy_{:x}", reinterpret_cast<uintptr_t>(this));
  std::string enemyLabel = std::format("Enemy ({})", behaviorHolder_ ? behaviorHolder_.GetName() : "Normal");
  EditorManager::GetInstance()->RegisterInspectorItem(enemyId, enemyLabel, "Enemies", [this]() {
    // 敵の基本情報 & Transform編集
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

    // レールの進捗
    if (railMover_) {
      ImGui::Text("Rail Progress: %.2f", railMover_->GetProgress());
      Vector3 dir = railMover_->GetCurrentDirection();
      ImGui::Text("Direction: (%.2f, %.2f, %.2f)", dir.x, dir.y, dir.z);
    }

    ImGui::Separator();
    ImGui::Text("--- Config File Actions ---");
    if (ImGui::Button("Save Enemy Config to JSON")) {
      SaveConfig();
    }
    ImGui::SameLine();
    if (ImGui::Button("Reload from JSON")) {
      LoadConfig();
      ApplyColliderConfig();
    }

    ImGui::Separator();
    ImGui::Text("--- Movement Parameters ---");
    if (ImGui::SliderFloat("Move Speed", &config_.movement.moveSpeed, 0.5f, 30.0f,
                           "%.1f m/s")) {
      moveSpeed_ = config_.movement.moveSpeed;
    }
    ImGui::SliderFloat("Gravity", &config_.movement.gravity, -120.0f, -10.0f,
                       "%.1f");
    ImGui::SliderFloat("Gravity Scale", &config_.movement.gravityScale, 0.1f,
                       5.0f, "%.2f");
    ImGui::SliderFloat("Turn Cooldown", &config_.movement.turnCooldown, 0.05f,
                       2.0f, "%.2f s");
    ImGui::SliderFloat("Height Offset", &config_.movement.heightOffset, -0.5f,
                       2.0f, "%.2f m");

    ImGui::Separator();
    ImGui::Text("--- Combat Parameters ---");
    ImGui::SliderInt("Max HP (Bullets to Kill)", &config_.combat.maxHP, 1, 20);
    ImGui::SliderFloat("Invincibility Duration",
                       &config_.combat.hitInvincibilityDuration, 0.1f, 3.0f,
                       "%.2f s");
    ImGui::SliderFloat("Knockback Duration", &config_.combat.knockbackDuration,
                       0.1f, 2.0f, "%.2f s");
    ImGui::SliderFloat("Knockback Speed", &config_.combat.knockbackSpeed, 1.0f,
                       25.0f, "%.1f m/s");
    ImGui::SliderFloat("Knockback Jump Force", &config_.combat.knockbackJumpForce,
                       1.0f, 30.0f, "%.1f");

    ImGui::Separator();
    ImGui::Text("--- Collider Parameters ---");
    if (ImGui::SliderFloat("Collider Radius", &config_.collider.radius, 0.1f,
                           3.0f, "%.2f m")) {
      ApplyColliderConfig();
    }

    ImGui::Separator();
    ImGui::Text("--- Enemy States ---");

    // 敵の状態表示
    if (stateHolder_) {
      ImGui::TextColored(ImVec4(0.0f, 1.0f, 1.0f, 1.0f), "State: %s",
                         stateHolder_.GetName());
    } else {
      ImGui::Text("State: None");
    }

    // 敵の行動表示
    if (behaviorHolder_) {
      ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "Behavior: %s",
                         behaviorHolder_.GetName());
    } else {
      ImGui::Text("Behavior: None");
    }

    ImGui::Separator();

    // 物理情報
    ImGui::Text("IsGrounded: %s", isGrounded_ ? "True" : "False");
    ImGui::Text("WorldY: %.2f", worldY_);
    ImGui::Text("Velocity: (%.2f, %.2f, %.2f)", velocity_.x, velocity_.y,
                velocity_.z);

    ImGui::Separator();
    if (isDamaged_) {
      ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f),
                         "Status: CoolDown (Hit!)");
    } else {
      ImGui::Text("Status: Ready");
    }
    ImGui::ProgressBar(hitInvincibilityTimer_ /
                           config_.combat.hitInvincibilityDuration,
                       ImVec2(0, 0), "CD Timer");
  },
  [this]() { return object_ ? object_->IsVisible() : true; },
  [this](bool v) { if (object_) object_->SetVisible(v); });
#endif // USE_IMGUI
}

void Enemy::Draw() {
  if (object_) {
    object_->Draw();
  }
  if (auto *col = GetCollider()) {
    col->Draw();
  }

  ImGuiDrawDebugInfo();
}

void Enemy::SetRailPosition(const Vector2 &position) {
  if (railMover_) {
    railMover_->SetProgress(position.x);
    worldY_ = position.y;

    // 2. 物理座標の同期
    UpdatePhysics();

    // 3. 地面へのレイキャスト判定と高度補正（※シーンが設定済みの場合）
    if (scene_) {
      RayCastUpdate();
      if (IsRayHit()) {
        worldY_ = GetRayHitPoint().y + config_.movement.heightOffset;
      }
      ResolveStagePenetration();
      UpdatePhysics(); // 重力・めり込み補正後の位置で再度トランスフォーム更新
      object_->Update();
    }
  }
}

void Enemy::SetRail(RailPath *rail) {
  if (rail && railMover_) {
    railMover_->SetPath(rail);
  }
}

void Enemy::Move(float ratio) {
  if (railMover_) {
    // 毎フレームの移動量を計算して進める（進行方向 moveDirection_ を適用）
    if (isTutorialDummy_ || isStationary_) {
    // チュートリアル中は定位置で待機（被弾リアクション・ノックバックは有効）
    return;
  }
  railMover_->Advance(ratio * moveDirection_ * (moveSpeed_ * deltaTime_));
  if (std::abs(ratio) > 0.001f && moveSpeed_ > 0.01f) {
    movedThisFrame_ = true;
  }
  }
}
void Enemy::ChangeBehavior(std::unique_ptr<IEnemyBehavior> newBehavior) {
  behaviorHolder_.Change(this, std::move(newBehavior));
}

void Enemy::ChangeState(std::unique_ptr<IEnemyState> newState) {
  stateHolder_.Change(this, std::move(newState));
}

void Enemy::UpdateFootAnimation() {
  if (!object_) {
    return;
  }
  EnemyAnimator::UpdateContext ctx{};
  ctx.object = object_.get();
  ctx.deltaTime = deltaTime_;
  ctx.isGrounded = isGrounded_;
  ctx.isMoving = movedThisFrame_;
  ctx.isHovering = IsHoverAnimation();
  ctx.isKnockback = isKnockback_;
  ctx.isDead = IsDead();
  ctx.moveSpeed = moveSpeed_;
  ctx.velocityY = velocity_.y;
  animator_.Update(ctx);
}

void Enemy::UpdatePhysics() {
  Vector3 railPos = railMover_->GetCurrentPosition();
  Vector3 finalPos = {railPos.x, worldY_ + animator_.GetBounceOffsetY(), railPos.z};
  object_->SetTranslate(finalPos);

  // 回転処理（逆走時は進行方向を反転）
  Vector3 dir = railMover_->GetCurrentDirection();
  if (moveDirection_ < 0.0f) {
    dir = Multiply(-1.0f, dir);
  }
  float angle = atan2f(dir.x, dir.z);

  // 進行方向の向きに加えて、のけぞり角度（ピッチ）・回転（ロール）・歩行揺れを合成
  Vector3 currentRot =
      initialRotationOffset_ + Vector3{knockbackTilt_ + animator_.GetPitchOffset(),
                                       angle,
                                       knockbackRoll_ + animator_.GetRollOffset()};
  object_->SetRotate(currentRot);
  object_->Update();
}

void Enemy::TakeDamage(float knockbackDirection, bool isDeadly) {
  if (isDamaged_ || isDeathFinished_)
    return;

  if (isTutorialDummy_) {
    // 無敵ダミーは死なず、赤フラッシュ・のけぞり・ノックバックのリアクションのみ行う
    isDeadly = false;
  }

  isDamaged_ = true;
  hitInvincibilityTimer_ = config_.combat.hitInvincibilityDuration;
  isKnockback_ = true;
  knockbackDirection_ = knockbackDirection;
  knockbackTimer_ = config_.combat.knockbackDuration;

  // 上方向に初速を与えて放物線ジャンプを開始
  velocity_.y = config_.combat.knockbackJumpForce;
  isGrounded_ = false;

  // 後ろへののけぞり姿勢を設定（仰け反る角度）
  knockbackTilt_ = config_.hitFeedback.deadlyKnockbackTilt;
  knockbackRoll_ = 0.0f;

  damageFlashTimer_ = isDeadly ? config_.hitFeedback.deadlyFlashDuration
                               : config_.hitFeedback.hitFlashDuration;
  if (object_) {
    object_->SetModelColor({1.0f, 0.15f, 0.15f, 1.0f});
  }

  if (isDeadly) {
    PlayHitEffect();
    ChangeState(std::make_unique<StateEnemyDead>());
  } else {
    PlayDamagedEffect(knockbackDirection);
  }
}

void Enemy::HandleKnockback() {
  if (!isKnockback_)
    return;

  // 残り時間に応じた速度減衰でレール沿いに後退
  float ratio = (config_.combat.knockbackDuration > 0.0f)
                    ? (knockbackTimer_ / config_.combat.knockbackDuration)
                    : 0.0f;
  float moveAmount =
      knockbackDirection_ * config_.combat.knockbackSpeed * ratio * deltaTime_;
  if (railMover_) {
    railMover_->Advance(moveAmount);
  }

  // 重力計算（放物線を描いて落下）
  UpdateGravity();

  // 死亡時はきりもみ回転、生存時は徐々にのけぞり姿勢から復帰
  if (stateHolder_ && stateHolder_.Get()->IsDead()) {
    knockbackRoll_ += config_.hitFeedback.deathRollSpeed * deltaTime_;
  } else {
    knockbackTilt_ += (0.0f - knockbackTilt_) *
                      (config_.hitFeedback.knockbackTiltReturnSpeed * deltaTime_);
  }

  knockbackTimer_ -= deltaTime_;

  // 地面に着地したか、または滞空時間が終了したらノックバック完了
  if (knockbackTimer_ <= 0.0f ||
      (isGrounded_ && velocity_.y <= 0.0f &&
       knockbackTimer_ < config_.combat.knockbackDuration *
                             config_.hitFeedback.knockbackLandEndRatio)) {
    isKnockback_ = false;
    knockbackTilt_ = 0.0f;
    if (stateHolder_ && stateHolder_.Get()->IsDead()) {
      isDeathFinished_ = true; // 演出完了により消滅可能フラグON
      if (!hasDroppedWeapon_) {
        PlayerDisposableWeaponType dropType = PlayerDisposableWeaponType::None;
        int dropAmmo = 0;
        if (GetWeaponDropInfo(dropType, dropAmmo) &&
            dropType != PlayerDisposableWeaponType::None) {
          if (auto *gameScene = dynamic_cast<GameScene *>(scene_)) {
            Vector3 railPos = railMover_ ? railMover_->GetCurrentPosition()
                                         : GetWorldPosition();
            Vector3 dropPos = {railPos.x, worldY_, railPos.z};
            gameScene->SpawnWeaponDrop(dropPos, dropType, dropAmmo);
            hasDroppedWeapon_ = true;
          }
        }
      }
    }
  }
}
// Enemy.cpp
void Enemy::OnCollision(GameObject *other) {

  // ぶつかった相手の有効性チェック（被弾中・ノックバック中・死亡演出後はスキップ）
  if (!other || isDeathFinished_ || (stateHolder_ && stateHolder_.Get()->IsDead()))
    return;

  if (other->GetCategory() == CollisionCategory::kPlayer ||
      other->GetCategory() == CollisionCategory::kPlayerAttack) {
    Player *player = dynamic_cast<Player *>(other);
    if (!player) {
      return;
    }

    // プレイヤーの前方攻撃ヒットボックス（AABB /
    // Sphere）と敵コライダーが実際に交差しているかを厳密に判定
    bool isHitByAttack =
        player->IsAttackHitboxActive() && player->GetAttackCollider() &&
        GetCollider() &&
        player->GetAttackCollider()->Intersects(*GetCollider());

    if (isHitByAttack) {
      if (!player->TryConsumeMeleeHit(this)) {
        return; // 今回の近接攻撃で既に別の1体にヒット済み
      }

      // シーンのポリモーフィックなヒットストップとシェイクを要求
      if (scene_) {
        scene_->TriggerHitStop(config_.hitFeedback.meleeHitStop);
        scene_->RequestCameraShake(config_.hitFeedback.meleeShakeDuration,
                                   config_.hitFeedback.meleeShakeIntensity);
      }

      // プレイヤー側に攻撃ヒット（突進停止＆硬直解除）を通知
      player->OnAttackHit(this);

      // ダメージポップアップ要求をキューに追加
      DamagePopupManager::GetInstance()->AddDamagePopupFromWorld(
          config_.hitFeedback.meleeDamagePopup,
          GetWorldPosition() +
              Vector3{0.0f, config_.hitFeedback.popupOffsetY, 0.0f},
          camera_);

      // プレイヤーから見て後ろへ吹き飛ぶ向きを計算
      float hitDir = -1.0f;
      if (railMover_ && player->GetRailMover()) {
        float enemyDist = railMover_->GetCurrentDistance();
        float playerDist = player->GetRailMover()->GetCurrentDistance();
        hitDir = (enemyDist >= playerDist) ? 1.0f : -1.0f;
      }

      isDamaged_ = false;
      TakeDamage(hitDir, true);
      return;
    }

    // プレイヤーの攻撃以外での接触（体当たりなど）
    if (!isDamaged_ && !isKnockback_) {
      OnCollideWithPlayer(player);
    }
  }
  // 弾カテゴリの判定
  if (other->GetCategory() == CollisionCategory::kPlayerProjectile) {
    float hitDir = -moveDirection_;
    int damage = config_.hitFeedback.defaultBulletDamage;
    int popupValue = config_.hitFeedback.defaultBulletPopup;
    if (auto *proj = dynamic_cast<Projectile *>(other)) {
      damage = proj->GetDamage();
      popupValue = proj->GetDamagePopupValue();
      if (!proj->IsFree3DMove() && railMover_ && proj->GetRailMover()) {
        hitDir = (railMover_->GetCurrentDistance() >=
                  proj->GetRailMover()->GetCurrentDistance())
                     ? 1.0f
                     : -1.0f;
      } else if (railMover_) {
        Vector3 diff = Subtract(GetWorldPosition(), proj->GetWorldPosition());
        Vector3 railDir = railMover_->GetCurrentDirection();
        hitDir = (Dot(diff, railDir) >= 0.0f) ? 1.0f : -1.0f;
      }
      if (proj->IsRocketPunch() && scene_) {
        scene_->TriggerHitStop(config_.hitFeedback.rocketPunchHitStop);
        scene_->RequestCameraShake(config_.hitFeedback.rocketPunchShakeDuration,
                                   config_.hitFeedback.rocketPunchShakeIntensity);
      }
    }
    TakeBulletDamage(hitDir, damage, popupValue);
  }
}

void Enemy::TakeBulletDamage(float knockbackDirection, int damage, int popupValue) {
  if (isDeathFinished_ || (stateHolder_ && stateHolder_.Get()->IsDead()))
    return;

  hitPoints_.Consume((std::max)(1, damage));
  damageFlashTimer_ = config_.hitFeedback.hitFlashDuration;
  if (object_) {
    object_->SetModelColor({1.0f, 0.15f, 0.15f, 1.0f});
  }

  // 弾被弾時のダメージ要求をキューに追加
  DamagePopupManager::GetInstance()->AddDamagePopupFromWorld(
      popupValue,
      GetWorldPosition() + Vector3{0.0f, config_.hitFeedback.popupOffsetY, 0.0f},
      camera_);

  // 耐久値が0になったら大吹き飛ばしで撃破！
  if (hitPoints_.IsEmpty()) {
    isDamaged_ = false;
    TakeDamage(knockbackDirection, true);
    return;
  }

  // まだHPが残っている間は無敵時間を貼らず、地上で小刻みに怯ませて次弾を連続ヒットさせる（ストッピングパワー）
  PlayDamagedEffect(knockbackDirection);
  isKnockback_ = true;
  knockbackDirection_ = knockbackDirection;
  knockbackTimer_ = config_.hitFeedback.bulletKnockbackDuration;
  knockbackTilt_ = config_.hitFeedback.bulletKnockbackTilt;
}

void Enemy::OnCollideWithPlayer(Player *player) {
  (void)player; // 基底クラスでは何もしない
}

void Enemy::RayCastUpdate() {
  if (!scene_)
    return;

  const std::vector<Triangle> &triangles = scene_->GetTriangle();
  if (triangles.empty()) {
    SetRayHit(false);
    SetRayHitDistance(FLT_MAX);
    return;
  }

  // 始点を敵の位置から少し高めに持ち上げる（めり込み時でも確実に地面の上から下向きに照射）
  Vector3 rayOrigin = object_->GetTranslate();
  rayOrigin.y += 2.0f;
  Vector3 rayDiff = {0.0f, -25.0f, 0.0f};
  SetRay({rayOrigin, rayDiff});

  // 毎フレーム初期化
  SetRayHit(false);
  SetRayHitDistance(FLT_MAX);
  SetRayCollisionResult(RayTriangleCollisionResult::NoCollision);
  SetRayHitPoint({0.0f, 0.0f, 0.0f});
  SetRayHitTriangle(Triangle{});

  for (const auto &tri : triangles) {
    Vector3 tmpHit = {};
    float dist = 0.0f;
    RayTriangleCollisionResult result;

    if (CheckRayTriangle(GetRay(), tri, &dist, &tmpHit, &result)) {
      // FrontFace と BackFace
      // の両方を対象にする（左手系・モデルの巻き順差異への対応）
      if (result == RayTriangleCollisionResult::FrontFace ||
          result == RayTriangleCollisionResult::BackFace) {

        // 面法線を計算して上向き（床面）であることを確認（垂直な壁や急崖は除外）
        Vector3 v01 = Subtract(tri.vertices[1], tri.vertices[0]);
        Vector3 v12 = Subtract(tri.vertices[2], tri.vertices[1]);
        Vector3 normal = Cross(v01, v12);
        float nLen = Length(normal);
        if (nLen > 0.0001f) {
          normal = Normalize(normal);
          if (result == RayTriangleCollisionResult::BackFace) {
            normal = Multiply(-1.0f, normal);
          }
          if (normal.y < 0.2f) {
            continue; // 壁や天井面は床判定から除外
          }
        }

        // 最も近い（最も高い位置にある）床を選択
        if (dist < GetRayHitDistance()) {
          SetRayHitDistance(dist);
          SetRayHitTriangle(tri);
          SetRayHitPoint(tmpHit);
          SetRayCollisionResult(result);
          SetRayHit(true);
        }
      }
    }
  }

  // デバッグ描画
  PrimitiveDrawer::GetInstance()->DrawLine(
      GetRay().origin, Add(GetRay().origin, GetRay().diff),
      IsRayHit() ? Vector4{1, 0, 0, 1} : Vector4{0, 1, 0, 1});
  if (IsRayHit()) {
    PrimitiveDrawer::GetInstance()->DrawSphere({GetRayHitPoint(), 0.05f, {}},
                                               {0, 0, 1, 1});
  }

  // ─── 前方壁の判定と押し戻し・反転処理 ───
  isWallHit_ = false;
  wallRayDistance_ = FLT_MAX;

  if (railMover_) {
    // 1.
    // 壁レイの発射方向は坂道レールでも地面を撃たないよう水平面（XZ平面）に投影
    Vector3 railDir = railMover_->GetCurrentDirection();
    Vector3 horizDir = {railDir.x, 0.0f, railDir.z};
    Vector3 forwardDir = (Length(horizDir) > 0.001f)
                             ? Normalize(horizDir)
                             : Vector3{0.0f, 0.0f, 1.0f};
    if (moveDirection_ < 0.0f) {
      forwardDir = Multiply(-1.0f, forwardDir);
    }

    // 2.
    // レイの発射位置をエネミーの胴体中心（腰高さ）に設定（足元の微小な段差やポリゴン境界を拾わないよう+0.1m）
    Vector3 center = object_->GetTranslate();
    float wallLength = config_.collider.radius + 0.2f;
    Ray wallRay;
    wallRay.origin = {center.x, center.y + 0.1f, center.z};
    wallRay.diff = Multiply(wallLength, forwardDir);

    Vector3 wallHitPoint = {};
    float closestWallDist = FLT_MAX;
    bool hitWall = false;

    for (const auto &tri : triangles) {
      // すり抜け足場（Oneway）は壁判定から除外
      if (tri.isOneway) {
        continue;
      }

      Vector3 tmpHit = {};
      float dist = 0.0f;
      RayTriangleCollisionResult result;
      if (CheckRayTriangle(wallRay, tri, &dist, &tmpHit, &result)) {
        if (result == RayTriangleCollisionResult::FrontFace ||
            result == RayTriangleCollisionResult::BackFace) {
          Vector3 v01 = Subtract(tri.vertices[1], tri.vertices[0]);
          Vector3 v12 = Subtract(tri.vertices[2], tri.vertices[1]);
          Vector3 normal = Normalize(Cross(v01, v12));
          if (result == RayTriangleCollisionResult::BackFace) {
            normal = Multiply(-1.0f, normal);
          }
          // 垂直に近い面のみ壁とする（床や緩やかな坂は除外）
          if (std::abs(normal.y) < 0.7f) {
            // 進行方向に対面している壁面のみを対象とする（横面やかすっただけの面、背後を向いた面は除外）
            float dotForwardNormal = Dot(forwardDir, normal);
            if (dotForwardNormal < -0.3f && dist < closestWallDist) {
              closestWallDist = dist;
              wallHitPoint = tmpHit;
              hitWall = true;
            }
          }
        }
      }
    }

    isWallHit_ = hitWall;
    wallRayDistance_ = closestWallDist;

    // 壁レイのデバッグ描画
    Vector3 wallEnd = Add(wallRay.origin, wallRay.diff);
    PrimitiveDrawer::GetInstance()->DrawLine(
        wallRay.origin, wallEnd,
        hitWall ? Vector4{1.0f, 0.0f, 0.0f, 1.0f}
                : Vector4{0.0f, 1.0f, 1.0f, 1.0f});
    if (hitWall) {
      PrimitiveDrawer::GetInstance()->DrawSphere({wallHitPoint, 0.08f, {}},
                                                 {1.0f, 0.5f, 0.0f, 1.0f});

      // めり込み防止（押し戻し補正）: コライダー半径に接近した時のみ適用
      float targetWallDist = config_.collider.radius + 0.05f;
      float penetration = targetWallDist - closestWallDist;
      if (penetration > 0.0f) {
        float currentDist = railMover_->GetCurrentDistance();
        float targetDist = currentDist - (penetration * moveDirection_);
        const RailPath *path = railMover_->GetRailPath();
        if (path) {
          float targetT = path->GetTFromDistance(targetDist);
          railMover_->SetProgress(targetT);
        }
      }

      // 壁衝突時の自動反転（クールダウン付き）
      if (turnCooldownTimer_ <= 0.0f) {
        Turn();
      }
    }
  }
}

void Enemy::UpdateGravity() {
  if (IsRayHit()) {
    rayHitParam_.groundY = GetRayHitPoint().y;
    float targetY = rayHitParam_.groundY + config_.movement.heightOffset;
    float enemyBottomY = worldY_ - config_.movement.heightOffset;

    // 1. 上昇中（ジャンプ中 velocity_.y > 0.0f）の処理
    if (velocity_.y > 0.0f) {
      isGrounded_ = false;
      velocity_.y +=
          (config_.movement.gravity * config_.movement.gravityScale) *
          deltaTime_;
      worldY_ += velocity_.y * deltaTime_;
    } else {
      // 2. 下降中または静止中（velocity_.y <= 0.0f）の着地・吸着処理
      // 地面以下に達した場合、または接地中の下り坂吸着範囲内にある場合
      if (worldY_ <= targetY + 0.05f ||
          (isGrounded_ && enemyBottomY <= rayHitParam_.groundY + 0.5f)) {
        isGrounded_ = true;
        worldY_ = targetY; // 地面に確実にスナップ
        velocity_.y = 0.0f;
      } else {
        // 空中から落下中の場合
        isGrounded_ = false;
        velocity_.y +=
            (config_.movement.gravity * config_.movement.gravityScale) *
            deltaTime_;
        worldY_ += velocity_.y * deltaTime_;

        // 落下した結果、地面を突き抜けた場合は地面で止める
        if (worldY_ <= targetY) {
          worldY_ = targetY;
          velocity_.y = 0.0f;
          isGrounded_ = true;
        }
      }
    }
  } else {
    // 地面が検出されない場合（落下中または奈落）
    isGrounded_ = false;
    velocity_.y +=
        (config_.movement.gravity * config_.movement.gravityScale) * deltaTime_;
    worldY_ += velocity_.y * deltaTime_;

    // 奈落の最低保証
    if (worldY_ <= rayHitParam_.minY + config_.movement.heightOffset) {
      worldY_ = rayHitParam_.minY + config_.movement.heightOffset;
      velocity_.y = 0.0f;
      isGrounded_ = true;
    }
  }
}

void Enemy::ResolveStagePenetration() {
  if (!scene_ || !railMover_ || isDeathFinished_) {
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

  // コライダー半径の球体でステージ三角形とのめり込みを反復解消
  const float r = (std::max)(0.1f, config_.collider.radius * 0.96f);
  const int kMaxIterations = 3;

  for (int iter = 0; iter < kMaxIterations; ++iter) {
    bool resolvedAny = false;
    Vector3 railPos = railMover_->GetCurrentPosition();
    Vector3 center = {railPos.x, worldY_, railPos.z};

    for (const Triangle &tri : triangles) {
      // すり抜け足場(Oneway)は側面押し出し対象外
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

      // 接地中の足元床との微小な接触（ガタつき）は無視
      if (isGrounded_ && pushDir.y >= 0.7f && penetration < 0.03f) {
        continue;
      }

      // 1. 垂直方向（床・天井）の自動押し出し
      if (std::abs(pushDir.y) > 0.35f) {
        worldY_ += pushDir.y * penetration;
        if (pushDir.y > 0.35f && velocity_.y < 0.0f) {
          velocity_.y = 0.0f;
          isGrounded_ = true;
        } else if (pushDir.y < -0.35f && velocity_.y > 0.0f) {
          velocity_.y = 0.0f;
        }
        center.y = worldY_;
        resolvedAny = true;
      }

      // 2. 水平方向（壁・ブロック側面・角）のレール方向への自動押し出し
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
const char *Enemy::GetStateName() const {
  return stateHolder_.GetName("None");
}

const char *Enemy::GetBehaviorName() const {
  return behaviorHolder_.GetName("None");
}

bool Enemy::IsDead() const {
  return isDeathFinished_ || (stateHolder_ && stateHolder_.Get()->IsDead());
}

void Enemy::ApplyProperties(const std::unordered_map<std::string, std::string> &properties) {
  auto it = properties.find("tutorial_dummy");
  if (it != properties.end() && (it->second == "true" || it->second == "1")) {
    isTutorialDummy_ = true;
  }
}

bool Enemy::CanDamagePlayer() const {
  if (isTutorialDummy_) {
    return false;
  }
  return stateHolder_ ? stateHolder_.Get()->CanDamagePlayer() : false;
}

void Enemy::PlayHitEffect() {
  if (object_) {
    GpuParticleManager::GetInstance()->Emit("EnemyDefeat", object_->GetTranslate());
  }
}

void Enemy::PlayDamagedEffect(float knockbackDirection) {
  if (!object_) return;
  Vector3 dir = railMover_ ? railMover_->GetCurrentDirection() * knockbackDirection : Vector3{ 0.0f, 0.0f, 1.0f };
  GpuParticleManager::GetInstance()->Emit("EnemyHit", object_->GetTranslate(), dir);
}

float Enemy::GetCurrentDistance() const {
  return railMover_ ? railMover_->GetCurrentDistance() : 0.0f;
}

const RailMover *Enemy::GetRailMover() const { return railMover_.get(); }
