#include "PlayerDisposableWeapon.h"
#include "Enemy.h"
#include "GameScene.h"
#include "JsonConfigHelper.h"
#include "MathFunction.h"
#include "Player.h"
#include "Projectile.h"
#include "RailPath.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>

using namespace F9Engine;

namespace {

void ReadVec3(const JsonManager::json &obj, const char *key, Vector3 &out) {
  if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 3) {
    out.x = obj[key][0].get<float>();
    out.y = obj[key][1].get<float>();
    out.z = obj[key][2].get<float>();
  }
}

void ReadVec4(const JsonManager::json &obj, const char *key, Vector4 &out) {
  if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 4) {
    out.x = obj[key][0].get<float>();
    out.y = obj[key][1].get<float>();
    out.z = obj[key][2].get<float>();
    out.w = obj[key][3].get<float>();
  }
}

} // namespace

void PlayerDisposableWeapon::LoadConfig(const std::string &filePath) {
  JsonConfigHelper::LoadConfig(
      "DisposableWeaponConfig", filePath, "PlayerDisposableWeapon",
      [this](const JsonManager::json &root) {
        JsonConfigHelper::ReadSection(
            root, "machineGun", [this](const JsonManager::json &s) {
              JsonConfigHelper::ReadValue(s, "defaultAmmo", config_.mgDefaultAmmo);
              ReadVec3(s, "scale", config_.mgScale);
              ReadVec4(s, "color", config_.mgColor);
              JsonConfigHelper::ReadValue(s, "fireIntervalMult", config_.mgFireIntervalMult);
              JsonConfigHelper::ReadValue(s, "recoilDuration", config_.mgRecoilDuration);
              JsonConfigHelper::ReadValue(s, "bulletSpeedMult", config_.mgBulletSpeedMult);
              JsonConfigHelper::ReadValue(s, "muzzleOffsetDist", config_.mgMuzzleOffsetDist);
              JsonConfigHelper::ReadValue(s, "spreadPhaseFactor", config_.mgSpreadPhaseFactor);
              JsonConfigHelper::ReadValue(s, "spreadOffset", config_.mgSpreadOffset);
              JsonConfigHelper::ReadValue(s, "squashIntensity", config_.mgSquashIntensity);
              JsonConfigHelper::ReadValue(s, "squashDuration", config_.mgSquashDuration);
            });

        JsonConfigHelper::ReadSection(
            root, "rocketPunch", [this](const JsonManager::json &s) {
              ReadVec3(s, "scale", config_.rpScale);
              ReadVec4(s, "color", config_.rpColor);
              ReadVec3(s, "projectileScale", config_.rpProjectileScale);
              JsonConfigHelper::ReadValue(s, "radius", config_.rpRadius);
              JsonConfigHelper::ReadValue(s, "lifeTimer", config_.rpLifeTimer);
              JsonConfigHelper::ReadValue(s, "damage", config_.rpDamage);
              JsonConfigHelper::ReadValue(s, "damagePopup", config_.rpDamagePopup);
              JsonConfigHelper::ReadValue(s, "homingMuzzleOffset", config_.rpHomingMuzzleOffset);
              JsonConfigHelper::ReadValue(s, "speed3D", config_.rpSpeed3D);
              JsonConfigHelper::ReadValue(s, "homingTurnRate", config_.rpHomingTurnRate);
              JsonConfigHelper::ReadValue(s, "homingAccel", config_.rpHomingAccel);
              JsonConfigHelper::ReadValue(s, "homingMaxSpeed", config_.rpHomingMaxSpeed);
              JsonConfigHelper::ReadValue(s, "straightMuzzleDist", config_.rpStraightMuzzleDist);
              JsonConfigHelper::ReadValue(s, "straightOffsetY", config_.rpStraightOffsetY);
              JsonConfigHelper::ReadValue(s, "straightSpeed", config_.rpStraightSpeed);
              JsonConfigHelper::ReadValue(s, "squashIntensity", config_.rpSquashIntensity);
              JsonConfigHelper::ReadValue(s, "squashDuration", config_.rpSquashDuration);
              JsonConfigHelper::ReadValue(s, "cameraShakeDuration", config_.rpCameraShakeDuration);
              JsonConfigHelper::ReadValue(s, "cameraShakeIntensity", config_.rpCameraShakeIntensity);
            });

        JsonConfigHelper::ReadSection(
            root, "discard", [this](const JsonManager::json &s) {
              JsonConfigHelper::ReadValue(s, "backSpeed", config_.discardBackSpeed);
              JsonConfigHelper::ReadValue(s, "upSpeed", config_.discardUpSpeed);
              JsonConfigHelper::ReadValue(s, "gravity", config_.discardGravity);
              ReadVec3(s, "angularVelocity", config_.discardAngularVel);
              JsonConfigHelper::ReadValue(s, "duration", config_.discardDuration);
              JsonConfigHelper::ReadValue(s, "discardAnimDuration", config_.discardAnimDuration);
              JsonConfigHelper::ReadValue(s, "clearAnimDuration", config_.clearAnimDuration);
            });
      });
}

void PlayerDisposableWeapon::Initialize() {
  LoadConfig();
  state_.maxAmmo = config_.mgDefaultAmmo;
  baseScale_ = config_.mgScale;
  discarded_.duration = config_.discardDuration;

  weaponObject_ = std::make_unique<Object3d>();
  weaponObject_->Initialize();
  weaponObject_->SetModel("PlayerMachineGunBox");
  weaponObject_->SetTexture("resources/textures/common/white.png");
  weaponObject_->SetEnableLighting(true);
  weaponObject_->SetModelColor(config_.mgColor);
  weaponObject_->SetScale(config_.mgScale);

  discardedObject_ = std::make_unique<Object3d>();
  discardedObject_->Initialize();
  discardedObject_->SetModel("PlayerMachineGunBox");
  discardedObject_->SetTexture("resources/textures/common/white.png");
  discardedObject_->SetEnableLighting(true);
  discardedObject_->SetModelColor(config_.mgColor);
  discardedObject_->SetScale(config_.mgScale);
}

void PlayerDisposableWeapon::SetCamera(Camera *camera) {
  if (weaponObject_) {
    weaponObject_->SetCamera(camera);
  }
  if (discardedObject_) {
    discardedObject_->SetCamera(camera);
  }
}

void PlayerDisposableWeapon::Acquire(PlayerDisposableWeaponType type, int ammo) {
  state_.type = type;
  if (type == PlayerDisposableWeaponType::RocketPunchMissile) {
    state_.maxAmmo = 1; // 一発限り
  } else {
    state_.maxAmmo = (std::max)(1, ammo);
  }
  state_.ammo = state_.maxAmmo;
  state_.fireCooldown = 0.0f;
  state_.recoilTimer = 0.0f;
  state_.shotCount = 0;
  acquireAnimTimer_ = kAcquireAnimDuration;
  isVisualReady_ = false;

  if (weaponObject_) {
    if (type == PlayerDisposableWeaponType::MachineGun) {
      baseScale_ = config_.mgScale;
      weaponObject_->SetModelColor(config_.mgColor);
      weaponObject_->SetScale(baseScale_);
    } else if (type == PlayerDisposableWeaponType::RocketPunchMissile) {
      baseScale_ = config_.rpScale;
      weaponObject_->SetModelColor(config_.rpColor);
      weaponObject_->SetScale(baseScale_);
    }
  }
}

void PlayerDisposableWeapon::ClearWithoutDiscard() {
  discardAnimTimer_ = config_.clearAnimDuration;
  acquireAnimTimer_ = 0.0f;
  state_.type = PlayerDisposableWeaponType::None;
  state_.ammo = 0;
  state_.fireCooldown = 0.0f;
  state_.recoilTimer = 0.0f;
  isVisualReady_ = false;
}

void PlayerDisposableWeapon::Discard(const Player &owner,
                                     const EulerTransform &leftHandAnim,
                                     float currentAngle) {
  if (state_.type == PlayerDisposableWeaponType::None) {
    return;
  }

  discarded_.isActive = true;
  discarded_.timer = 0.0f;
  if (Object3d *ownerObj = owner.GetObject3d()) {
    discarded_.position = ownerObj->GetSubPartWorldPosition("LeftHand");
  } else {
    discarded_.position = owner.GetWorldPosition();
  }

  Vector3 forward =
      owner.GetDirection() * static_cast<float>(owner.GetMoveDirection());
  float fLen = std::sqrt(forward.x * forward.x + forward.y * forward.y +
                         forward.z * forward.z);
  forward = (fLen > 1e-4f) ? (forward / fLen) : Vector3{0.0f, 0.0f, 1.0f};
  Vector3 backDir = {-forward.x, 0.0f, -forward.z};

  discarded_.velocity = backDir * config_.discardBackSpeed +
                        Vector3{0.0f, config_.discardUpSpeed, 0.0f};
  discarded_.rotate = {leftHandAnim.rotate.x, currentAngle,
                       leftHandAnim.rotate.z};
  discarded_.angularVel = config_.discardAngularVel;
  discarded_.duration = config_.discardDuration;

  discarded_.baseScale = baseScale_;

  if (discardedObject_) {
    Vector4 discardColor =
        (state_.type == PlayerDisposableWeaponType::RocketPunchMissile)
            ? config_.rpColor
            : config_.mgColor;
    discardedObject_->SetModelColor(discardColor);
    discardedObject_->SetTranslate(discarded_.position);
    discardedObject_->SetRotate(discarded_.rotate);
    discardedObject_->SetScale(discarded_.baseScale);
    discardedObject_->Update();
  }

  discardAnimTimer_ = config_.discardAnimDuration;
  acquireAnimTimer_ = 0.0f;

  state_.type = PlayerDisposableWeaponType::None;
  state_.ammo = 0;
  state_.fireCooldown = 0.0f;
  state_.recoilTimer = 0.0f;
  isVisualReady_ = false;
}

void PlayerDisposableWeapon::Use(Player &owner,
                                 const PlayerConfig::RapidFire &rfConfig,
                                 const EulerTransform &leftHandAnim,
                                 float currentAngle) {
  if (!HasWeapon() || state_.fireCooldown > 0.0f) {
    return;
  }

  GameScene *gameScene = owner.GetSceneAs<GameScene>();
  if (!gameScene) {
    return;
  }

  if (state_.type == PlayerDisposableWeaponType::MachineGun) {
    state_.fireCooldown = rfConfig.fireInterval * config_.mgFireIntervalMult;
    state_.recoilTimer = config_.mgRecoilDuration;
    state_.shotCount++;

    owner.PlayHitSE();
    if (!owner.IsLandingStaggered()) {
      owner.TriggerSquashStretch(config_.mgSquashIntensity,
                                 config_.mgSquashDuration);
    }

    float spreadPattern =
        std::sin(static_cast<float>(state_.shotCount) *
                 config_.mgSpreadPhaseFactor) *
            rfConfig.bulletSpreadY +
        config_.mgSpreadOffset;
    Vector2 finalDir = {static_cast<float>(owner.GetMoveDirection()),
                        spreadPattern};
    finalDir = Normalize(finalDir);

    float startProgress = owner.GetRailProgress();
    if (const RailPath *rail = owner.GetRailPath()) {
      float muzzleDist =
          owner.GetCurrentDistance() +
          static_cast<float>(owner.GetMoveDirection()) *
              config_.mgMuzzleOffsetDist;
      startProgress = rail->GetTFromDistance(muzzleDist);
    }

    Projectile::ProjectileSpawnParam param;
    param.position = {startProgress, owner.GetWorldY()};
    param.direction = finalDir;
    param.speed = rfConfig.bulletSpeed * config_.mgBulletSpeedMult;
    gameScene->AddProjectile(param, Projectile::ProjectileOwner::Player);

    state_.ammo--;
    if (state_.ammo <= 0) {
      Discard(owner, leftHandAnim, currentAngle);
    }
  } else if (state_.type == PlayerDisposableWeaponType::RocketPunchMissile) {
    Enemy *lockTarget = owner.GetLockedTarget();
    if (lockTarget && (lockTarget->IsDead() || lockTarget->IsDeathFinished())) {
      lockTarget = nullptr;
    }

    Vector3 muzzleWorldPos = owner.GetWorldPosition();
    if (Object3d *ownerObj = owner.GetObject3d()) {
      muzzleWorldPos = ownerObj->GetSubPartWorldPosition("LeftHand");
    }

    Vector3 forward3D =
        owner.GetDirection() * static_cast<float>(owner.GetMoveDirection());
    float fLen = std::sqrt(forward3D.x * forward3D.x +
                           forward3D.y * forward3D.y +
                           forward3D.z * forward3D.z);
    forward3D = (fLen > 1e-4f) ? (forward3D / fLen) : Vector3{0.0f, 0.0f, 1.0f};

    Projectile::ProjectileSpawnParam param;
    param.useCustomParams = true;
    param.modelPath = "PlayerMachineGunBox";
    param.scale = config_.rpProjectileScale;
    param.radius = config_.rpRadius;
    param.lifeTimer = config_.rpLifeTimer;
    param.gravity = 0.0f;
    param.drag = 1.0f;
    param.color = config_.rpColor;
    param.damage = config_.rpDamage;
    param.damagePopup = config_.rpDamagePopup;
    param.isRocketPunch = true;

    if (lockTarget != nullptr) {
      // ロックオン中：レールに縛られない3Dフリー移動＋3Dホーミング（レール外の敵にも対応）
      Vector3 safeMuzzlePos = muzzleWorldPos + forward3D * config_.rpHomingMuzzleOffset;
      // 地上発射時に弾コライダー下端が床にめり込んで即消滅するのを防ぐ
      safeMuzzlePos.y = (std::max)(safeMuzzlePos.y, owner.GetWorldPosition().y + 0.45f);

      // 初期発射方向をロックオン対象方向へ向け、少し上向きに打ち出して床擦りを防ぐ
      Vector3 toTarget = lockTarget->GetWorldPosition() - safeMuzzlePos;
      float targetDist = std::sqrt(toTarget.x * toTarget.x + toTarget.y * toTarget.y + toTarget.z * toTarget.z);
      Vector3 launchDir = forward3D;
      if (targetDist > 0.001f) {
        Vector3 dirToTarget = toTarget / targetDist;
        launchDir = dirToTarget + Vector3{0.0f, 0.22f, 0.0f};
        float lLen = std::sqrt(launchDir.x * launchDir.x + launchDir.y * launchDir.y + launchDir.z * launchDir.z);
        if (lLen > 0.001f) {
          launchDir = launchDir / lLen;
        }
      }

      param.useFree3DMove = true;
      param.worldStartPos = safeMuzzlePos;
      param.initialDirection3D = launchDir;
      param.speed3D = config_.rpSpeed3D;
      param.isHoming = true;
      param.homingTarget = lockTarget;
      param.homingTurnRate = config_.rpHomingTurnRate;
      param.homingAccel = config_.rpHomingAccel;
      param.homingMaxSpeed = config_.rpHomingMaxSpeed;
    } else {
      // 非ロックオン時：レールに沿って前方へ真っ直ぐ飛翔
      float startProgress = owner.GetRailProgress();
      if (const RailPath *rail = owner.GetRailPath()) {
        float muzzleDist =
            owner.GetCurrentDistance() +
            static_cast<float>(owner.GetMoveDirection()) *
                config_.rpStraightMuzzleDist;
        startProgress = rail->GetTFromDistance(muzzleDist);
      }
      param.useFree3DMove = false;
      param.position = {startProgress,
                        owner.GetWorldY() + config_.rpStraightOffsetY};
      param.direction = {static_cast<float>(owner.GetMoveDirection()), 0.0f};
      param.speed = config_.rpStraightSpeed;
    }

    gameScene->AddProjectile(param, Projectile::ProjectileOwner::Player);

    owner.PlayHitSE();
    if (!owner.IsLandingStaggered()) {
      owner.TriggerSquashStretch(config_.rpSquashIntensity,
                                 config_.rpSquashDuration);
    }
    gameScene->RequestCameraShake(config_.rpCameraShakeDuration,
                                  config_.rpCameraShakeIntensity);

    // 一発限り：拳本体がミサイルとして飛んだため、投げ捨て演出を出さず即座に装備解除
    ClearWithoutDiscard();
  }
}

void PlayerDisposableWeapon::Update(float deltaTime) {
  if (state_.fireCooldown > 0.0f) {
    state_.fireCooldown = (std::max)(0.0f, state_.fireCooldown - deltaTime);
  }
  if (state_.recoilTimer > 0.0f) {
    state_.recoilTimer = (std::max)(0.0f, state_.recoilTimer - deltaTime);
  }
  if (discardAnimTimer_ > 0.0f) {
    discardAnimTimer_ = (std::max)(0.0f, discardAnimTimer_ - deltaTime);
  }
  if (acquireAnimTimer_ > 0.0f) {
    acquireAnimTimer_ = (std::max)(0.0f, acquireAnimTimer_ - deltaTime);
  }

  if (discarded_.isActive) {
    discarded_.timer += deltaTime;
    discarded_.velocity.y += config_.discardGravity * deltaTime;
    discarded_.position = discarded_.position + discarded_.velocity * deltaTime;
    discarded_.rotate = discarded_.rotate + discarded_.angularVel * deltaTime;
    if (discarded_.timer >= discarded_.duration) {
      discarded_.isActive = false;
    }
  }
}

void PlayerDisposableWeapon::UpdateVisualTransform(
    const Object3d *ownerObject, const EulerTransform &leftHandAnim,
    float displayAngle, float lockOnLookPitch) {
  if (weaponObject_ && HasWeapon() && ownerObject) {
    Vector3 leftHandPos = ownerObject->GetSubPartWorldPosition("LeftHand");
    Vector3 forward = {std::sin(displayAngle), 0.0f, std::cos(displayAngle)};
    bool isFiringDisposable = (state_.recoilTimer > 0.0f);
    float forwardOffset = isFiringDisposable ? 0.26f : 0.16f;
    float verticalOffset = isFiringDisposable ? 0.02f : -0.04f;
    float scaleFactor = 1.0f;
    float spinZ = 0.0f;

    if (acquireAnimTimer_ > 0.0f) {
      float p = 1.0f - std::clamp(acquireAnimTimer_ / kAcquireAnimDuration,
                                  0.0f, 1.0f);
      if (p < 0.45f) {
        float t = p / 0.45f;
        float easeOut = 1.0f - std::pow(1.0f - t, 3.0f);
        scaleFactor = 0.35f + (1.22f - 0.35f) * easeOut;
      } else {
        float t = (p - 0.45f) / 0.55f;
        float smooth = t * t * (3.0f - 2.0f * t);
        scaleFactor = 1.22f + (1.0f - 1.22f) * smooth;
      }
      float spinProgress = std::clamp(p / 0.55f, 0.0f, 1.0f);
      float spinEaseOut = 1.0f - std::pow(1.0f - spinProgress, 3.0f);
      spinZ = (1.0f - spinEaseOut) * 2.2f;
    }

    weaponObject_->SetScale({baseScale_.x * scaleFactor,
                             baseScale_.y * scaleFactor,
                             baseScale_.z * scaleFactor});
    weaponObject_->SetTranslate(leftHandPos + forward * forwardOffset +
                                Vector3{0.0f, verticalOffset, 0.0f});
    weaponObject_->SetRotate(
        {leftHandAnim.rotate.x + lockOnLookPitch, displayAngle,
         leftHandAnim.rotate.z + spinZ});
    weaponObject_->Update();
    isVisualReady_ = true;
  } else {
    isVisualReady_ = false;
  }

  if (discardedObject_ && discarded_.isActive) {
    float t = std::clamp(
        discarded_.timer / (std::max)(discarded_.duration, 0.001f), 0.0f, 1.0f);
    float scaleFactor = (t > 0.6f) ? (1.0f - (t - 0.6f) / 0.4f) : 1.0f;
    discardedObject_->SetTranslate(discarded_.position);
    discardedObject_->SetRotate(discarded_.rotate);
    discardedObject_->SetScale({discarded_.baseScale.x * scaleFactor,
                                discarded_.baseScale.y * scaleFactor,
                                discarded_.baseScale.z * scaleFactor});
    discardedObject_->Update();
  }
}

void PlayerDisposableWeapon::Draw() {
  if (weaponObject_ && HasWeapon() && isVisualReady_) {
    weaponObject_->Draw();
  }
  if (discardedObject_ && discarded_.isActive) {
    discardedObject_->Draw();
  }
}

void PlayerDisposableWeapon::DrawDebugUI(const Player &owner,
                                         const EulerTransform &leftHandAnim,
                                         float currentAngle) {
#ifdef USE_IMGUI
  const char *dispWeaponName = "None";
  if (state_.type == PlayerDisposableWeaponType::MachineGun) {
    dispWeaponName = "MachineGun";
  } else if (state_.type == PlayerDisposableWeaponType::RocketPunchMissile) {
    dispWeaponName = "RocketPunchMissile";
  }
  ImGui::Text("Equipped: %s (Ammo: %d / %d)", dispWeaponName, state_.ammo,
              state_.maxAmmo);

  static int grantAmmo = 30;
  ImGui::SliderInt("Grant Ammo", &grantAmmo, 1, 100);
  if (ImGui::Button("Acquire Disposable MachineGun")) {
    Acquire(PlayerDisposableWeaponType::MachineGun, grantAmmo);
  }
  ImGui::SameLine();
  if (ImGui::Button("Acquire RocketPunch (1 shot)")) {
    Acquire(PlayerDisposableWeaponType::RocketPunchMissile, 1);
  }
  ImGui::SameLine();
  if (ImGui::Button("Discard Weapon (Q)")) {
    Discard(owner, leftHandAnim, currentAngle);
  }
#else
  (void)owner;
  (void)leftHandAnim;
  (void)currentAngle;
#endif
}
