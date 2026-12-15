#include "ColliderComponent.h"
#include "CollisionSystem.h"
#include "MathFunction.h"
#include "Physics.h"
#include "PrimitiveDrawer.h"
#include "RotateFunction.h"
#include <algorithm>
#include <cmath>

namespace F9Engine {

ColliderComponent::ColliderComponent() {
  CollisionSystem::GetInstance()->Register(this);
}

ColliderComponent::~ColliderComponent() {
  CollisionSystem::GetInstance()->Unregister(this);
}

void ColliderComponent::Update() {
  if (positionGetter_) {
    position_ = Add(positionGetter_(), offset_);
  }
}

Vector3 ColliderComponent::GetWorldPosition() const {
  if (positionGetter_) {
    return Add(positionGetter_(), offset_);
  }
  return position_;
}

void ColliderComponent::ApplyPushOffset(const Vector3 &delta) {
  if (positionAdder_) {
    positionAdder_(delta);
  } else {
    position_ = Add(position_, delta);
  }
}

void ColliderComponent::AddSphere(const std::string &name,
                                  const Vector3 &offset, float radius,
                                  const Quaternion &localRotate) {
  for (CollisionSphereDef &def : sphereDefs_) {
    if (def.name == name) {
      def.offset = offset;
      def.radius = radius;
      def.localRotate = localRotate;
      return;
    }
  }
  sphereDefs_.push_back({name, offset, radius, localRotate});
}

bool ColliderComponent::SetSphereOffset(const std::string &name,
                                        const Vector3 &offset) {
  for (CollisionSphereDef &def : sphereDefs_) {
    if (def.name == name) {
      def.offset = offset;
      return true;
    }
  }
  return false;
}

bool ColliderComponent::SetSphereRadius(const std::string &name, float radius) {
  for (CollisionSphereDef &def : sphereDefs_) {
    if (def.name == name) {
      def.radius = radius;
      return true;
    }
  }
  return false;
}

std::vector<Sphere> ColliderComponent::GetWorldSpheres() const {
  std::vector<Sphere> result;
  Vector3 basePos = GetWorldPosition();

  if (sphereDefs_.empty()) {
    if (!aabbDefs_.empty()) {
      return result;
    }
    Sphere s;
    s.center = basePos;
    s.radius = radius_;
    s.rotate = rotation_;
    result.push_back(s);
  } else {
    for (const CollisionSphereDef &def : sphereDefs_) {
      Sphere s;
      Vector3 rotatedOffset = RotateVector(def.offset, rotation_);
      s.center = Add(basePos, rotatedOffset);
      s.radius = def.radius;
      s.rotate = rotation_ * def.localRotate;
      result.push_back(s);
    }
  }
  return result;
}

void ColliderComponent::AddAABB(const std::string &name, const Vector3 &offset,
                                const Vector3 &halfSize) {
  for (CollisionAABBDef &def : aabbDefs_) {
    if (def.name == name) {
      def.offset = offset;
      def.halfSize = halfSize;
      return;
    }
  }
  aabbDefs_.push_back({name, offset, halfSize});
}

bool ColliderComponent::SetAABBOffset(const std::string &name,
                                      const Vector3 &offset) {
  for (CollisionAABBDef &def : aabbDefs_) {
    if (def.name == name) {
      def.offset = offset;
      return true;
    }
  }
  return false;
}

bool ColliderComponent::SetAABBHalfSize(const std::string &name,
                                        const Vector3 &halfSize) {
  for (CollisionAABBDef &def : aabbDefs_) {
    if (def.name == name) {
      def.halfSize = halfSize;
      return true;
    }
  }
  return false;
}

std::vector<AABB> ColliderComponent::GetWorldAABBs() const {
  std::vector<AABB> result;
  if (aabbDefs_.empty()) {
    return result;
  }

  Vector3 basePos = GetWorldPosition();
  Vector3 axisX = RotateVector({1.0f, 0.0f, 0.0f}, rotation_);
  Vector3 axisY = RotateVector({0.0f, 1.0f, 0.0f}, rotation_);
  Vector3 axisZ = RotateVector({0.0f, 0.0f, 1.0f}, rotation_);

  for (const CollisionAABBDef &def : aabbDefs_) {
    Vector3 rotatedOffset = RotateVector(def.offset, rotation_);
    Vector3 center = Add(basePos, rotatedOffset);

    Vector3 worldHalf = {
        std::abs(axisX.x) * def.halfSize.x +
            std::abs(axisY.x) * def.halfSize.y +
            std::abs(axisZ.x) * def.halfSize.z,
        std::abs(axisX.y) * def.halfSize.x +
            std::abs(axisY.y) * def.halfSize.y +
            std::abs(axisZ.y) * def.halfSize.z,
        std::abs(axisX.z) * def.halfSize.x +
            std::abs(axisY.z) * def.halfSize.y +
            std::abs(axisZ.z) * def.halfSize.z};

    AABB box;
    box.min = Subtract(center, worldHalf);
    box.max = Add(center, worldHalf);
    result.push_back(box);
  }
  return result;
}

bool ColliderComponent::Intersects(const ColliderComponent &other) const {
  const std::vector<AABB> myAABBs = GetWorldAABBs();
  const std::vector<Sphere> mySpheres = GetWorldSpheres();
  const std::vector<AABB> otherAABBs = other.GetWorldAABBs();
  const std::vector<Sphere> otherSpheres = other.GetWorldSpheres();

  for (const AABB &box : myAABBs) {
    for (const Sphere &es : otherSpheres) {
      if (Physics::Intersect(box, es)) {
        return true;
      }
    }
    for (const AABB &ob : otherAABBs) {
      if (Physics::Intersect(box, ob)) {
        return true;
      }
    }
  }

  for (const Sphere &as : mySpheres) {
    for (const Sphere &es : otherSpheres) {
      if (Physics::Intersect(as, es)) {
        return true;
      }
    }
    for (const AABB &ob : otherAABBs) {
      if (Physics::Intersect(ob, as)) {
        return true;
      }
    }
  }

  return false;
}

void ColliderComponent::Draw() {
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
  for (const AABB &box : aabbs) {
    pd->DrawAABB(box, {0.2f, 1.0f, 0.2f, 1.0f});
  }
#endif
}

void ColliderComponent::NotifyTriggerEnter(const CollisionInfo &info) {
  if (onTriggerEnter_) {
    onTriggerEnter_(info);
  }
}

void ColliderComponent::NotifyTriggerStay(const CollisionInfo &info) {
  if (onTriggerStay_) {
    onTriggerStay_(info);
  }
}

void ColliderComponent::NotifyTriggerExit(const CollisionInfo &info) {
  if (onTriggerExit_) {
    onTriggerExit_(info);
  }
}

void ColliderComponent::NotifyCollisionEnter(const CollisionInfo &info) {
  if (onCollisionEnter_) {
    onCollisionEnter_(info);
  }
}

void ColliderComponent::NotifyCollisionStay(const CollisionInfo &info) {
  if (onCollisionStay_) {
    onCollisionStay_(info);
  }
}

void ColliderComponent::NotifyCollisionExit(const CollisionInfo &info) {
  if (onCollisionExit_) {
    onCollisionExit_(info);
  }
}

} // namespace F9Engine
