#include "DisposableWeaponDrop.h"
#include "Camera.h"
#include "Collider.h"
#include "MathFunction.h"
#include "Player.h"
#include "Scene.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

using namespace F9Engine;

DisposableWeaponDrop::DisposableWeaponDrop() = default;
DisposableWeaponDrop::~DisposableWeaponDrop() = default;

void DisposableWeaponDrop::Initialize(PlayerDisposableWeaponType type, int ammo,
                                      const Vector3 &worldPos, Scene *scene,
                                      Camera *camera) {
  weaponType_ = type;
  ammo_ = (std::max)(1, ammo);
  scene_ = scene;

  position_ = worldPos;
  basePosition_ = worldPos;
  // 撃破位置から上方向へ軽くポップアップして着地させる
  velocity_ = {0.0f, 6.5f, 0.0f};
  isGrounded_ = false;
  isCollected_ = false;
  isDead_ = false;
  collectAnimTimer_ = 0.0f;
  bobbingTimer_ = 0.0f;

  object_ = std::make_unique<Object3d>();
  object_->Initialize();
  object_->SetModel("PlayerMachineGunBox");
  object_->SetTexture("resources/white.png");
  object_->SetEnableLighting(true);
  if (weaponType_ == PlayerDisposableWeaponType::RocketPunchMissile) {
    baseScale_ = {0.42f, 0.42f, 0.78f};
    object_->SetModelColor({1.0f, 0.25f, 0.12f, 1.0f});
  } else {
    baseScale_ = {0.26f, 0.29f, 0.78f};
    object_->SetModelColor({0.95f, 0.55f, 0.15f, 1.0f});
  }
  object_->SetScale(baseScale_);
  object_->SetTranslate(position_);
  object_->SetRotate({0.25f, currentRotationY_, 0.0f});
  if (camera) {
    object_->SetCamera(camera);
  }
  object_->Update();

  auto collider = std::make_unique<Collider>();
  collider->Initialize(this, radius_);
  collider->SetCategory(CollisionCategory::kCollectible);
  collider->SetPosition(position_);
  SetCollider(std::move(collider));
}

void DisposableWeaponDrop::SetCamera(Camera *camera) {
  if (object_) {
    object_->SetCamera(camera);
  }
}

bool DisposableWeaponDrop::FindGroundY(float &outGroundY) const {
  if (!scene_) {
    return false;
  }
  const std::vector<Triangle> &triangles = scene_->GetTriangle();
  if (triangles.empty()) {
    return false;
  }

  Ray ray;
  ray.origin = {position_.x, position_.y + 1.5f, position_.z};
  ray.diff = {0.0f, -25.0f, 0.0f};

  float closestDist = FLT_MAX;
  bool hit = false;
  float bestGroundY = 0.0f;

  for (const auto &tri : triangles) {
    Vector3 tmpHit = {};
    float dist = 0.0f;
    RayTriangleCollisionResult result;
    if (CheckRayTriangle(ray, tri, &dist, &tmpHit, &result)) {
      if (result == RayTriangleCollisionResult::FrontFace ||
          result == RayTriangleCollisionResult::BackFace) {
        Vector3 v01 = Subtract(tri.vertices[1], tri.vertices[0]);
        Vector3 v12 = Subtract(tri.vertices[2], tri.vertices[1]);
        Vector3 normal = Cross(v01, v12);
        if (Length(normal) > 0.0001f) {
          normal = Normalize(normal);
          if (result == RayTriangleCollisionResult::BackFace) {
            normal = Multiply(-1.0f, normal);
          }
          if (normal.y < 0.2f) {
            continue;
          }
        }
        if (dist < closestDist) {
          closestDist = dist;
          bestGroundY = tmpHit.y;
          hit = true;
        }
      }
    }
  }

  if (hit) {
    outGroundY = bestGroundY;
  }
  return hit;
}

void DisposableWeaponDrop::Update(float deltaTime) {
  if (isDead_) {
    return;
  }

  // ─── 取得後の上昇・縮小演出 ───
  if (isCollected_) {
    collectAnimTimer_ += deltaTime;
    float progress = (collectAnimDuration_ > 0.0f)
                         ? (collectAnimTimer_ / collectAnimDuration_)
                         : 1.0f;
    if (progress >= 1.0f) {
      isDead_ = true;
      return;
    }

    position_.y += 3.5f * deltaTime;
    currentRotationY_ += rotateSpeed_ * 4.0f * deltaTime;
    float scaleFactor = (std::max)(0.0f, 1.0f - progress);

    if (object_) {
      object_->SetScale({baseScale_.x * scaleFactor, baseScale_.y * scaleFactor,
                         baseScale_.z * scaleFactor});
      object_->SetRotate({0.25f, currentRotationY_, 0.0f});
      object_->SetTranslate(position_);
      object_->Update();
    }
    return;
  }

  // ─── 落下・接地・浮遊処理 ───
  if (!isGrounded_) {
    velocity_.y += gravity_ * deltaTime;
    position_.y += velocity_.y * deltaTime;

    float groundY = 0.0f;
    if (velocity_.y <= 0.0f && FindGroundY(groundY)) {
      float targetY = groundY + heightOffset_;
      if (position_.y <= targetY) {
        position_.y = targetY;
        velocity_.y = 0.0f;
        basePosition_ = position_;
        isGrounded_ = true;
      }
    }

    // 奈落へ落ちた場合は自動消滅
    if (position_.y < -15.0f) {
      isDead_ = true;
      return;
    }
  } else {
    bobbingTimer_ += bobbingSpeed_ * deltaTime;
    position_ = basePosition_;
    position_.y += std::sin(bobbingTimer_) * bobbingHeight_;
  }

  currentRotationY_ += rotateSpeed_ * deltaTime;

  if (object_) {
    object_->SetTranslate(position_);
    object_->SetRotate({0.25f, currentRotationY_, 0.0f});
    object_->Update();
  }

  if (auto *col = GetCollider()) {
    col->SetPosition(position_);
  }
}

void DisposableWeaponDrop::Draw() {
  if (isDead_) {
    return;
  }
  if (object_) {
    object_->Draw();
  }
}

void DisposableWeaponDrop::OnCollision(GameObject *other) {
  if (!other || isCollected_ || isDead_) {
    return;
  }

  if (other->GetCategory() == CollisionCategory::kPlayer) {
    if (auto *player = dynamic_cast<Player *>(other)) {
      player->AcquireDisposableWeapon(weaponType_, ammo_);
      isCollected_ = true;
      if (auto *col = GetCollider()) {
        col->SetCollide(false);
      }
    }
  }
}
