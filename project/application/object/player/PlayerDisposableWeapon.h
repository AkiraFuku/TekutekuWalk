#pragma once
#include "Object3d.h"
#include "PlayerConfig.h"
#include "Transform.h"
#include "Vector3.h"
#include "Vector4.h"
#include <memory>
#include <string>

class Player;
namespace F9Engine { class Camera; }

enum class PlayerDisposableWeaponType {
  None = 0,
  MachineGun,         // メインマシンガンベースの使い捨てマシンガン
  RocketPunchMissile, // ロックオン誘導付き・一発限りのロケットパンチミサイル
};

/// <summary>
/// プレイヤーの左手用・使い捨て武器（装備・弾数・発射・投げ捨て演出・描画）を担当するコンポーネント
/// </summary>
class PlayerDisposableWeapon {
public:
  void Initialize();
  void SetCamera(F9Engine::Camera *camera);

  void Acquire(PlayerDisposableWeaponType type, int ammo = 30);
  void Discard(const Player &owner, const F9Engine::EulerTransform &leftHandAnim,
               float currentAngle);
  void Use(Player &owner, const PlayerConfig::RapidFire &rfConfig,
           const F9Engine::EulerTransform &leftHandAnim, float currentAngle);
  void Update(float deltaTime);

  void UpdateVisualTransform(const F9Engine::Object3d *ownerObject,
                             const F9Engine::EulerTransform &leftHandAnim,
                             float displayAngle, float lockOnLookPitch);
  void Draw();
  void DrawDebugUI(const Player &owner,
                   const F9Engine::EulerTransform &leftHandAnim,
                   float currentAngle);

  bool HasWeapon() const {
    return state_.type != PlayerDisposableWeaponType::None && state_.ammo > 0;
  }
  PlayerDisposableWeaponType GetType() const { return state_.type; }
  int GetAmmo() const { return state_.ammo; }
  int GetMaxAmmo() const { return state_.maxAmmo; }
  float GetRecoilTimer() const { return state_.recoilTimer; }
  float GetDiscardAnimTimer() const { return discardAnimTimer_; }
  float GetAcquireAnimTimer() const { return acquireAnimTimer_; }
  static constexpr float kAcquireAnimDuration = 0.42f;

private:
  struct DisposableConfig {
    // MachineGun
    int mgDefaultAmmo = 30;
    F9Engine::Vector3 mgScale = {0.17f, 0.19f, 0.52f};
    F9Engine::Vector4 mgColor = {0.95f, 0.55f, 0.15f, 1.0f};
    float mgFireIntervalMult = 0.85f;
    float mgRecoilDuration = 0.08f;
    float mgBulletSpeedMult = 1.05f;
    float mgMuzzleOffsetDist = 0.65f;
    float mgSpreadPhaseFactor = 2.7f;
    float mgSpreadOffset = 0.015f;
    float mgSquashIntensity = -0.04f;
    float mgSquashDuration = 0.05f;

    // RocketPunch
    F9Engine::Vector3 rpScale = {0.30f, 0.30f, 0.56f};
    F9Engine::Vector4 rpColor = {1.0f, 0.25f, 0.12f, 1.0f};
    F9Engine::Vector3 rpProjectileScale = {0.38f, 0.38f, 0.72f};
    float rpRadius = 0.55f;
    int rpLifeTimer = 180;
    int rpDamage = 4;
    int rpDamagePopup = 100;
    float rpHomingMuzzleOffset = 0.45f;
    float rpSpeed3D = 0.38f;
    float rpHomingTurnRate = 0.14f;
    float rpHomingAccel = 0.015f;
    float rpHomingMaxSpeed = 0.72f;
    float rpStraightMuzzleDist = 0.75f;
    float rpStraightOffsetY = 0.15f;
    float rpStraightSpeed = 0.50f;
    float rpSquashIntensity = -0.10f;
    float rpSquashDuration = 0.14f;
    float rpCameraShakeDuration = 0.06f;
    float rpCameraShakeIntensity = 1.2f;

    // Discard
    float discardBackSpeed = 4.5f;
    float discardUpSpeed = 5.5f;
    float discardGravity = -22.0f;
    F9Engine::Vector3 discardAngularVel = {9.0f, 5.5f, -7.0f};
    float discardDuration = 0.75f;
    float discardAnimDuration = 0.28f;
    float clearAnimDuration = 0.22f;
  };

  void LoadConfig(const std::string &filePath = "resources/config/disposable_weapon.json");
  void ClearWithoutDiscard();

  struct WeaponState {
    PlayerDisposableWeaponType type = PlayerDisposableWeaponType::None;
    int ammo = 0;
    int maxAmmo = 30;
    float fireCooldown = 0.0f;
    float recoilTimer = 0.0f;
    int shotCount = 0;
  };

  struct DiscardedVisual {
    bool isActive = false;
    F9Engine::Vector3 position = {0.0f, 0.0f, 0.0f};
    F9Engine::Vector3 velocity = {0.0f, 0.0f, 0.0f};
    F9Engine::Vector3 rotate = {0.0f, 0.0f, 0.0f};
    F9Engine::Vector3 angularVel = {0.0f, 0.0f, 0.0f};
    F9Engine::Vector3 baseScale = {0.17f, 0.19f, 0.52f};
    float timer = 0.0f;
    float duration = 0.75f;
  };

  DisposableConfig config_;
  std::unique_ptr<F9Engine::Object3d> weaponObject_;
  std::unique_ptr<F9Engine::Object3d> discardedObject_;
  WeaponState state_;
  DiscardedVisual discarded_;
  float discardAnimTimer_ = 0.0f;
  float acquireAnimTimer_ = 0.0f;
  F9Engine::Vector3 baseScale_ = {0.17f, 0.19f, 0.52f};
  bool isVisualReady_ = false;
};
