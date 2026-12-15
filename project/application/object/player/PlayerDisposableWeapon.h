#pragma once
#include "Object3d.h"
#include "PlayerConfig.h"
#include "Transform.h"
#include "Vector3.h"
#include <memory>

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

  std::unique_ptr<F9Engine::Object3d> weaponObject_;
  std::unique_ptr<F9Engine::Object3d> discardedObject_;
  WeaponState state_;
  DiscardedVisual discarded_;
  float discardAnimTimer_ = 0.0f;
  float acquireAnimTimer_ = 0.0f;
  F9Engine::Vector3 baseScale_ = {0.17f, 0.19f, 0.52f};
  bool isVisualReady_ = false;
};
