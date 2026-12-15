#include "Collider.h"
#include "GameObject.h"
#include "PrimitiveDrawer.h"

using namespace F9Engine;

uint32_t Collider::CategoryToLayerMask(CollisionCategory category) {
  switch (category) {
  case CollisionCategory::kPlayer:
  case CollisionCategory::kPlayerAttack:
    return CollisionLayer::Player;
  case CollisionCategory::kEnemy:
  case CollisionCategory::kInvincibleEnemy:
    return CollisionLayer::Enemy;
  case CollisionCategory::kPlayerProjectile:
  case CollisionCategory::kEnemyProjectile:
    return CollisionLayer::Projectile;
  default:
    return CollisionLayer::Default;
  }
}

void Collider::Initialize(GameObject *owner, float radius) {
  owner_ = owner;
  SetRawOwner(owner);
  radius_ = radius;
  offset_ = {0.0f, 0.0f, 0.0f};
  rotation_ = {0.0f, 0.0f, 0.0f, 1.0f};
  sphereDefs_.clear();
  aabbDefs_.clear();

  if (owner_) {
    SetCategory(owner_->GetCategory());
    GameObject *capturedOwner = owner_;
    SetPositionGetter(
        [capturedOwner]() { return capturedOwner->GetWorldPosition(); });
    SetPositionAdder(
        [capturedOwner](const Vector3 &delta) { capturedOwner->AddPosition(delta); });
    position_ = owner_->GetWorldPosition();
  }
}

void Collider::SetCategory(CollisionCategory category) {
  category_ = category;
  SetLayerId(static_cast<CollisionLayerId>(category));
  SetLayerMask(CategoryToLayerMask(category));
  SetStatic(category == CollisionCategory::kCollisionObject);
}

void Collider::Draw() {
#ifdef USE_LINE
  if (!isCollide_) {
    return;
  }

  PrimitiveDrawer *pd = PrimitiveDrawer::GetInstance();
  const std::vector<Sphere> spheres = GetWorldSpheres();
  for (const Sphere &sphere : spheres) {
    pd->DrawSphere(sphere, {1.0f, 1.0f, 1.0f, 1.0f});
  }

  const std::vector<AABB> aabbs = GetWorldAABBs();
  Vector4 col = (category_ == CollisionCategory::kPlayerAttack)
                    ? Vector4{1.0f, 0.1f, 0.1f, 1.0f}
                    : Vector4{0.2f, 1.0f, 0.2f, 1.0f};
  for (const AABB &box : aabbs) {
    pd->DrawAABB(box, col);
    if (category_ == CollisionCategory::kPlayerAttack) {
      const Vector3 &mn = box.min;
      const Vector3 &mx = box.max;
      pd->DrawLine({mn.x, mn.y, mn.z}, {mn.x, mx.y, mx.z}, col);
      pd->DrawLine({mn.x, mx.y, mn.z}, {mn.x, mn.y, mx.z}, col);
      pd->DrawLine({mx.x, mn.y, mn.z}, {mx.x, mx.y, mx.z}, col);
      pd->DrawLine({mx.x, mx.y, mn.z}, {mx.x, mn.y, mx.z}, col);
      pd->DrawLine({mn.x, mx.y, mn.z}, {mx.x, mx.y, mx.z}, col);
      pd->DrawLine({mx.x, mx.y, mn.z}, {mx.x, mx.y, mx.z}, col);
      pd->DrawLine({mn.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, col);
      pd->DrawLine({mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, col);
    }
  }
#endif
}

void Collider::OnCollision(Collider *other) {
  if (owner_ && other && other->GetOwner()) {
    owner_->OnCollision(other->GetOwner());
  }
}

void Collider::NotifyTriggerStay(const CollisionInfo &info) {
  ColliderComponent::NotifyTriggerStay(info);
  if (owner_ && info.otherOwner) {
    owner_->OnCollision(static_cast<GameObject *>(info.otherOwner));
  }
}

void Collider::NotifyCollisionStay(const CollisionInfo &info) {
  ColliderComponent::NotifyCollisionStay(info);
  if (owner_ && info.otherOwner) {
    owner_->OnCollision(static_cast<GameObject *>(info.otherOwner));
  }
}
