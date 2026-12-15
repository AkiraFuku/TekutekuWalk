#pragma once
#include "DrawFunction.h"
#include "Quaternion.h"
#include "Vector3.h"
#include <cfloat>
#include <cstdint>
#include <string>

namespace F9Engine {

class ColliderComponent;

/// <summary>
/// エンジン側の衝突レイヤーID（ゲーム固有の意味付けはアプリ側で行う）
/// </summary>
using CollisionLayerId = uint32_t;

/// <summary>
/// 衝突レイヤービットマスク（Unityの LayerMask に準拠）
/// </summary>
namespace CollisionLayer {
constexpr uint32_t None = 0;
constexpr uint32_t Default = 1 << 0;
constexpr uint32_t Ground = 1 << 1;     // 地面・歩行可能斜面 (normal.y >= 0.7f)
constexpr uint32_t Wall = 1 << 2;       // 垂直壁・急斜面 (|normal.y| < 0.7f)
constexpr uint32_t OneWay = 1 << 3;     // すり抜け足場 (triangle.isOneway == true)
constexpr uint32_t Player = 1 << 4;
constexpr uint32_t Enemy = 1 << 5;
constexpr uint32_t Projectile = 1 << 6;
constexpr uint32_t All = 0xFFFFFFFF;
} // namespace CollisionLayer

/// <summary>
/// 衝突応答タイプ
/// </summary>
enum class CollisionResponseType {
  kIgnore,  // 判定しない（完全無視）
  kOverlap, // 重なる（検知・イベント通知のみ。トリガー）
  kBlock,   // 重ならない（めり込みを押し出して位置補正）
};

/// <summary>
/// コライダーを構成する球体パーツの定義
/// </summary>
struct CollisionSphereDef {
  std::string name;
  Vector3 offset = {0.0f, 0.0f, 0.0f};
  float radius = 1.0f;
  Quaternion localRotate = {0.0f, 0.0f, 0.0f, 1.0f};
};

/// <summary>
/// コライダーを構成するAABB（箱型）パーツの定義
/// </summary>
struct CollisionAABBDef {
  std::string name;
  Vector3 offset = {0.0f, 0.0f, 0.0f};
  Vector3 halfSize = {0.5f, 0.5f, 0.5f};
};

/// <summary>
/// 衝突イベント通知時に渡される詳細情報（Unityの Collision 相当）
/// </summary>
struct CollisionInfo {
  ColliderComponent *self = nullptr;
  ColliderComponent *other = nullptr;
  void *otherOwner = nullptr;
  CollisionResponseType response = CollisionResponseType::kOverlap;
  Vector3 contactPoint = {0.0f, 0.0f, 0.0f};
  Vector3 normal = {0.0f, 1.0f, 0.0f};
  float penetrationDepth = 0.0f;

  template <typename T> T *GetOtherOwnerAs() const {
    return static_cast<T *>(otherOwner);
  }
};

/// <summary>
/// Unityスタイルの RaycastHit 構造体（ゲーム非依存）
/// </summary>
struct RaycastHit {
  bool hit = false;
  Vector3 point = {0.0f, 0.0f, 0.0f};
  Vector3 normal = {0.0f, 1.0f, 0.0f};
  float distance = FLT_MAX;
  Triangle triangle = {};
  ColliderComponent *collider = nullptr;
  void *owner = nullptr;
  uint32_t layer = CollisionLayer::Default;
  RayTriangleCollisionResult faceResult =
      RayTriangleCollisionResult::NoCollision;

  template <typename T> T *GetOwnerAs() const {
    return static_cast<T *>(owner);
  }
};

} // namespace F9Engine
