#include "CollisionSystem.h"
#include "ColliderComponent.h"
#include "MathFunction.h"
#include "Physics.h"
#include <algorithm>
#include <cmath>

namespace F9Engine {

CollisionSystem::ColliderPair
CollisionSystem::MakeOrderedPair(ColliderComponent *a, ColliderComponent *b) {
  return (a < b) ? ColliderPair{a, b} : ColliderPair{b, a};
}

void CollisionSystem::Register(ColliderComponent *collider) {
  if (!collider) {
    return;
  }
  if (std::find(registeredColliders_.begin(), registeredColliders_.end(),
                collider) == registeredColliders_.end()) {
    registeredColliders_.push_back(collider);
  }
}

void CollisionSystem::Unregister(ColliderComponent *collider) {
  if (!collider) {
    return;
  }
  registeredColliders_.erase(
      std::remove(registeredColliders_.begin(), registeredColliders_.end(),
                  collider),
      registeredColliders_.end());

  // 破棄されたコライダーを含む前フレームペアを安全に掃除
  for (std::set<ColliderPair>::iterator it = prevPairs_.begin();
       it != prevPairs_.end();) {
    if (it->first == collider || it->second == collider) {
      it = prevPairs_.erase(it);
    } else {
      ++it;
    }
  }
}

void CollisionSystem::SetLayerResponse(CollisionLayerId a, CollisionLayerId b,
                                       CollisionResponseType response) {
  std::pair<CollisionLayerId, CollisionLayerId> key =
      std::make_pair((std::min)(a, b), (std::max)(a, b));
  if (response == CollisionResponseType::kIgnore) {
    responseMatrix_.erase(key);
  } else {
    responseMatrix_[key] = response;
  }
}

CollisionResponseType
CollisionSystem::GetLayerResponse(CollisionLayerId a,
                                  CollisionLayerId b) const {
  if (a == b) {
    return CollisionResponseType::kIgnore;
  }
  std::pair<CollisionLayerId, CollisionLayerId> key =
      std::make_pair((std::min)(a, b), (std::max)(a, b));
  std::map<std::pair<CollisionLayerId, CollisionLayerId>,
           CollisionResponseType>::const_iterator it =
      responseMatrix_.find(key);
  if (it != responseMatrix_.end()) {
    return it->second;
  }
  return CollisionResponseType::kIgnore;
}

void CollisionSystem::ClearLayerMatrix() { responseMatrix_.clear(); }

void CollisionSystem::SetLayerPriority(CollisionLayerId layer, int priority) {
  priorityTable_[layer] = priority;
}

int CollisionSystem::GetLayerPriority(CollisionLayerId layer) const {
  std::unordered_map<CollisionLayerId, int>::const_iterator it =
      priorityTable_.find(layer);
  return (it != priorityTable_.end()) ? it->second : 0;
}

bool CollisionSystem::ShouldCheckCollision(CollisionLayerId a,
                                           CollisionLayerId b) const {
  return GetLayerResponse(a, b) != CollisionResponseType::kIgnore;
}

void CollisionSystem::Step() { CheckAllCollisions(registeredColliders_); }

void CollisionSystem::CheckAllCollisions(
    const std::vector<ColliderComponent *> &colliders) {
  std::set<ColliderPair> currentPairs;
  const size_t count = colliders.size();

  if (count >= 2) {
    for (size_t i = 0; i < count; ++i) {
      ColliderComponent *colA = colliders[i];
      if (!colA) {
        continue;
      }

      for (size_t j = i + 1; j < count; ++j) {
        ColliderComponent *colB = colliders[j];
        if (!colB) {
          continue;
        }

        if (!ShouldCheckCollision(colA->GetLayerId(), colB->GetLayerId())) {
          continue;
        }

        Vector3 posA = colA->GetWorldPosition();
        Vector3 posB = colB->GetWorldPosition();
        Vector3 diff = Subtract(posA, posB);
        float distSq = Dot(diff, diff);
        if (distSq > broadPhaseMaxDistanceSq_) {
          continue;
        }

        int priorityA = GetLayerPriority(colA->GetLayerId());
        int priorityB = GetLayerPriority(colB->GetLayerId());

        ColliderComponent *first = colA;
        ColliderComponent *second = colB;
        if (priorityB > priorityA) {
          first = colB;
          second = colA;
        }

        CheckPair(first, second, currentPairs);
      }
    }
  }

  // 前フレームで接触していたが今フレームで離れたペアに対して Exit を通知
  for (const ColliderPair &prevPair : prevPairs_) {
    if (currentPairs.find(prevPair) == currentPairs.end()) {
      ColliderComponent *a = prevPair.first;
      ColliderComponent *b = prevPair.second;
      CollisionResponseType response =
          GetLayerResponse(a->GetLayerId(), b->GetLayerId());

      CollisionInfo infoA;
      infoA.self = a;
      infoA.other = b;
      infoA.otherOwner = b->GetRawOwner();
      infoA.response = response;

      CollisionInfo infoB;
      infoB.self = b;
      infoB.other = a;
      infoB.otherOwner = a->GetRawOwner();
      infoB.response = response;

      if (response == CollisionResponseType::kBlock) {
        a->NotifyCollisionExit(infoA);
        b->NotifyCollisionExit(infoB);
      } else {
        a->NotifyTriggerExit(infoA);
        b->NotifyTriggerExit(infoB);
      }
    }
  }

  prevPairs_ = std::move(currentPairs);
}

void CollisionSystem::CheckPair(ColliderComponent *a, ColliderComponent *b,
                                std::set<ColliderPair> &currentPairs) {
  if (!a->IsCollide() || !b->IsCollide()) {
    return;
  }

  CollisionResponseType response =
      GetLayerResponse(a->GetLayerId(), b->GetLayerId());
  if (response == CollisionResponseType::kIgnore) {
    return;
  }

  const std::vector<Sphere> spheresA = a->GetWorldSpheres();
  const std::vector<Sphere> spheresB = b->GetWorldSpheres();
  const std::vector<AABB> aabbsA = a->GetWorldAABBs();
  const std::vector<AABB> aabbsB = b->GetWorldAABBs();

  bool isHit = false;
  Vector3 totalPushA = {0.0f, 0.0f, 0.0f};
  Vector3 totalPushB = {0.0f, 0.0f, 0.0f};
  Vector3 contactPoint = {0.0f, 0.0f, 0.0f};
  Vector3 contactNormal = {0.0f, 1.0f, 0.0f};
  float maxPenetration = 0.0f;

  // 1. Sphere vs Sphere
  for (const Sphere &sa : spheresA) {
    for (const Sphere &sb : spheresB) {
      if (Physics::Intersect(sa, sb)) {
        isHit = true;
        Vector3 diff = Subtract(sa.center, sb.center);
        float dist = Length(diff);
        float rSum = sa.radius + sb.radius;
        float penetration = rSum - dist;
        Vector3 pushDir =
            (dist > 0.0001f) ? Multiply(1.0f / dist, diff) : Vector3{0.0f, 1.0f, 0.0f};

        if (penetration > maxPenetration) {
          maxPenetration = penetration;
          contactNormal = pushDir;
          contactPoint = Add(sb.center, Multiply(sb.radius, pushDir));
        }

        if (response == CollisionResponseType::kBlock && penetration > 0.0f) {
          bool aIsStatic = a->IsStatic();
          bool bIsStatic = b->IsStatic();
          if (aIsStatic && !bIsStatic) {
            totalPushB = Add(totalPushB, Multiply(-penetration, pushDir));
          } else if (!aIsStatic && bIsStatic) {
            totalPushA = Add(totalPushA, Multiply(penetration, pushDir));
          } else {
            totalPushA = Add(totalPushA, Multiply(penetration * 0.5f, pushDir));
            totalPushB = Add(totalPushB, Multiply(-penetration * 0.5f, pushDir));
          }
        }
      }
    }
  }

  // 2. AABB vs Sphere
  for (const AABB &ba : aabbsA) {
    for (const Sphere &sb : spheresB) {
      if (Physics::Intersect(ba, sb)) {
        isHit = true;
      }
    }
  }

  // 3. Sphere vs AABB
  for (const Sphere &sa : spheresA) {
    for (const AABB &bb : aabbsB) {
      if (Physics::Intersect(sa, bb)) {
        isHit = true;
      }
    }
  }

  // 4. AABB vs AABB
  for (const AABB &ba : aabbsA) {
    for (const AABB &bb : aabbsB) {
      if (Physics::Intersect(ba, bb)) {
        isHit = true;
      }
    }
  }

  if (!isHit) {
    return;
  }

  // Block応答時の押し出し補正
  if (response == CollisionResponseType::kBlock) {
    if (Dot(totalPushA, totalPushA) > 1e-6f) {
      a->ApplyPushOffset(totalPushA);
      a->Update();
    }
    if (Dot(totalPushB, totalPushB) > 1e-6f) {
      b->ApplyPushOffset(totalPushB);
      b->Update();
    }
  }

  const ColliderPair pairKey = MakeOrderedPair(a, b);
  currentPairs.insert(pairKey);
  const bool isNewContact = (prevPairs_.find(pairKey) == prevPairs_.end());

  CollisionInfo infoA;
  infoA.self = a;
  infoA.other = b;
  infoA.otherOwner = b->GetRawOwner();
  infoA.response = response;
  infoA.contactPoint = contactPoint;
  infoA.normal = contactNormal;
  infoA.penetrationDepth = maxPenetration;

  CollisionInfo infoB;
  infoB.self = b;
  infoB.other = a;
  infoB.otherOwner = a->GetRawOwner();
  infoB.response = response;
  infoB.contactPoint = contactPoint;
  infoB.normal = Multiply(-1.0f, contactNormal);
  infoB.penetrationDepth = maxPenetration;

  if (response == CollisionResponseType::kBlock) {
    if (isNewContact) {
      a->NotifyCollisionEnter(infoA);
      b->NotifyCollisionEnter(infoB);
    }
    a->NotifyCollisionStay(infoA);
    b->NotifyCollisionStay(infoB);
  } else {
    if (isNewContact) {
      a->NotifyTriggerEnter(infoA);
      b->NotifyTriggerEnter(infoB);
    }
    a->NotifyTriggerStay(infoA);
    b->NotifyTriggerStay(infoB);
  }
}

} // namespace F9Engine
