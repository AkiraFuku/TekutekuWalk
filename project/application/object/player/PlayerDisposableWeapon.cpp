#include "PlayerDisposableWeapon.h"
#include "Enemy.h"
#include "GameScene.h"
#include "MathFunction.h"
#include "Player.h"
#include "Projectile.h"
#include "RailPath.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>

using namespace F9Engine;

void PlayerDisposableWeapon::Initialize() {
  weaponObject_ = std::make_unique<Object3d>();
  weaponObject_->Initialize();
  weaponObject_->SetModel("PlayerMachineGunBox");
  weaponObject_->SetTexture("resources/white.png");
  weaponObject_->SetEnableLighting(true);
  weaponObject_->SetModelColor({0.95f, 0.55f, 0.15f, 1.0f});
  weaponObject_->SetScale({0.17f, 0.19f, 0.52f});

  discardedObject_ = std::make_unique<Object3d>();
  discardedObject_->Initialize();
  discardedObject_->SetModel("PlayerMachineGunBox");
  discardedObject_->SetTexture("resources/white.png");
  discardedObject_->SetEnableLighting(true);
  discardedObject_->SetModelColor({0.95f, 0.55f, 0.15f, 1.0f});
  discardedObject_->SetScale({0.17f, 0.19f, 0.52f});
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
      baseScale_ = {0.17f, 0.19f, 0.52f};
      weaponObject_->SetModelColor({0.95f, 0.55f, 0.15f, 1.0f});
      weaponObject_->SetScale(baseScale_);
    } else if (type == PlayerDisposableWeaponType::RocketPunchMissile) {
      baseScale_ = {0.30f, 0.30f, 0.56f};
      weaponObject_->SetModelColor({1.0f, 0.25f, 0.12f, 1.0f});
      weaponObject_->SetScale(baseScale_);
    }
  }
}

void PlayerDisposableWeapon::ClearWithoutDiscard() {
  discardAnimTimer_ = 0.22f;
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

  discarded_.velocity = backDir * 4.5f + Vector3{0.0f, 5.5f, 0.0f};
  discarded_.rotate = {leftHandAnim.rotate.x, currentAngle,
                       leftHandAnim.rotate.z};
  discarded_.angularVel = {9.0f, 5.5f, -7.0f};

  discarded_.baseScale = baseScale_;

  if (discardedObject_) {
    Vector4 discardColor =
        (state_.type == PlayerDisposableWeaponType::RocketPunchMissile)
            ? Vector4{1.0f, 0.25f, 0.12f, 1.0f}
            : Vector4{0.95f, 0.55f, 0.15f, 1.0f};
    discardedObject_->SetModelColor(discardColor);
    discardedObject_->SetTranslate(discarded_.position);
    discardedObject_->SetRotate(discarded_.rotate);
    discardedObject_->SetScale(discarded_.baseScale);
    discardedObject_->Update();
  }

  discardAnimTimer_ = 0.28f;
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
    state_.fireCooldown = rfConfig.fireInterval * 0.85f;
    state_.recoilTimer = 0.08f;
    state_.shotCount++;

    owner.PlayHitSE();
    if (!owner.IsLandingStaggered()) {
      owner.TriggerSquashStretch(-0.04f, 0.05f);
    }

    float spreadPattern =
        std::sin(static_cast<float>(state_.shotCount) * 2.7f) *
            rfConfig.bulletSpreadY +
        0.015f;
    Vector2 finalDir = {static_cast<float>(owner.GetMoveDirection()),
                        spreadPattern};
    finalDir = Normalize(finalDir);

    float startProgress = owner.GetRailProgress();
    if (const RailPath *rail = owner.GetRailPath()) {
      float muzzleDist = owner.GetCurrentDistance() +
                         static_cast<float>(owner.GetMoveDirection()) * 0.65f;
      startProgress = rail->GetTFromDistance(muzzleDist);
    }

    Projectile::ProjectileSpawnParam param;
    param.position = {startProgress, owner.GetWorldY()};
    param.direction = finalDir;
    param.speed = rfConfig.bulletSpeed * 1.05f;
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
    param.scale = {0.38f, 0.38f, 0.72f};
    param.radius = 0.55f;
    param.lifeTimer = 180;
    param.gravity = 0.0f;
    param.drag = 1.0f;
    param.color = {1.0f, 0.25f, 0.12f, 1.0f};
    param.damage = 4;
    param.damagePopup = 100;
    param.isRocketPunch = true;

    if (lockTarget != nullptr) {
      // ロックオン中：レールに縛られない3Dフリー移動＋3Dホーミング（レール外の敵にも対応）
      param.useFree3DMove = true;
      param.worldStartPos = muzzleWorldPos + forward3D * 0.45f;
      param.initialDirection3D = forward3D;
      param.speed3D = 0.38f;
      param.isHoming = true;
      param.homingTarget = lockTarget;
      param.homingTurnRate = 0.14f;
      param.homingAccel = 0.015f;
      param.homingMaxSpeed = 0.72f;
    } else {
      // 非ロックオン時：レールに沿って前方へ真っ直ぐ飛翔
      float startProgress = owner.GetRailProgress();
      if (const RailPath *rail = owner.GetRailPath()) {
        float muzzleDist =
            owner.GetCurrentDistance() +
            static_cast<float>(owner.GetMoveDirection()) * 0.75f;
        startProgress = rail->GetTFromDistance(muzzleDist);
      }
      param.useFree3DMove = false;
      param.position = {startProgress, owner.GetWorldY() + 0.15f};
      param.direction = {static_cast<float>(owner.GetMoveDirection()), 0.0f};
      param.speed = 0.50f;
    }

    gameScene->AddProjectile(param, Projectile::ProjectileOwner::Player);

    owner.PlayHitSE();
    if (!owner.IsLandingStaggered()) {
      owner.TriggerSquashStretch(-0.10f, 0.14f);
    }
    gameScene->RequestCameraShake(0.06f, 1.2f);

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
    discarded_.velocity.y += -22.0f * deltaTime;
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
