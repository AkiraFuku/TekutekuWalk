#pragma once
#include "GameObject.h"
#include "engine/collision/ColliderComponent.h"

using namespace F9Engine;

/// <summary>
/// アプリケーション側の GameObject と F9Engine::ColliderComponent を接続する互換アダプタ
/// 既存の OnCollision(GameObject*) 挙動を維持しつつ、Unity風の Enter / Stay / Exit も利用可能
/// </summary>
class Collider : public F9Engine::ColliderComponent {
public:
  Collider() = default;
  ~Collider() override = default;

  void Initialize(GameObject *owner, float radius);
  void Draw() override;

  CollisionCategory GetCategory() const { return category_; }
  void SetCategory(CollisionCategory category);

  GameObject *GetOwner() const { return owner_; }

  // 互換用：直接衝突通知
  void OnCollision(Collider *other);

protected:
  void NotifyTriggerStay(const CollisionInfo &info) override;
  void NotifyCollisionStay(const CollisionInfo &info) override;

private:
  static uint32_t CategoryToLayerMask(CollisionCategory category);

  GameObject *owner_ = nullptr;
  CollisionCategory category_ = CollisionCategory::kPlayer;
};
