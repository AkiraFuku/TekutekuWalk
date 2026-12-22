#pragma once
#include "GameObject.h"
#include "Object3d.h"
#include "PlayerDisposableWeapon.h"
#include "Vector3.h"
#include <memory>

namespace F9Engine {
class Camera;
class Scene;
} // namespace F9Engine

/// <summary>
/// エネミー撃破時にフィールドへドロップされる使い捨て武器アイテム
/// ポップアップ後に着地して回転・浮遊し、プレイヤー接触で使い捨て武器を付与する
/// </summary>
class DisposableWeaponDrop : public GameObject {
public:
  DisposableWeaponDrop();
  ~DisposableWeaponDrop() override;

  void Initialize(PlayerDisposableWeaponType type, int ammo,
                  const F9Engine::Vector3 &worldPos, F9Engine::Scene *scene,
                  F9Engine::Camera *camera);
  void Update(float deltaTime);
  void Draw();

  void SetCamera(F9Engine::Camera *camera);

  // ─── GameObjectインターフェース ───
  void OnCollision(GameObject *other) override;
  F9Engine::Vector3 GetWorldPosition() const override { return position_; }
  CollisionCategory GetCategory() const override {
    return CollisionCategory::kCollectible;
  }

  // ─── 状態取得 ───
  bool IsCollected() const { return isCollected_; }
  bool IsDead() const { return isDead_; }
  PlayerDisposableWeaponType GetWeaponType() const { return weaponType_; }
  int GetAmmo() const { return ammo_; }

private:
  bool FindGroundY(float &outGroundY) const;

  std::unique_ptr<F9Engine::Object3d> object_;
  F9Engine::Scene *scene_ = nullptr;

  PlayerDisposableWeaponType weaponType_ = PlayerDisposableWeaponType::MachineGun;
  int ammo_ = 30;

  F9Engine::Vector3 position_ = {0.0f, 0.0f, 0.0f};
  F9Engine::Vector3 basePosition_ = {0.0f, 0.0f, 0.0f};
  F9Engine::Vector3 velocity_ = {0.0f, 0.0f, 0.0f};
  F9Engine::Vector3 baseScale_ = {0.26f, 0.29f, 0.78f};

  float radius_ = 0.75f;
  float heightOffset_ = 0.55f;
  float gravity_ = -24.0f;
  bool isGrounded_ = false;

  float currentRotationY_ = 0.0f;
  float rotateSpeed_ = 2.6f;
  float bobbingTimer_ = 0.0f;
  float bobbingSpeed_ = 3.8f;
  float bobbingHeight_ = 0.16f;

  bool isCollected_ = false;
  bool isDead_ = false;
  float collectAnimTimer_ = 0.0f;
  float collectAnimDuration_ = 0.28f;
  float popupVelocityY_ = 6.5f;
  float collectRiseSpeed_ = 3.5f;
  float collectRotateMult_ = 4.0f;
  float despawnMinY_ = -15.0f;
  float tiltPitch_ = 0.25f;
  F9Engine::Vector3 machineGunScale_ = {0.26f, 0.29f, 0.78f};
  F9Engine::Vector3 rocketPunchScale_ = {0.42f, 0.42f, 0.78f};
};
