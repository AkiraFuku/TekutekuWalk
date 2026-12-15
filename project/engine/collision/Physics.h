#pragma once
#include "CollisionTypes.h"
#include "DrawFunction.h"
#include "Vector3.h"
#include <cstdint>
#include <vector>

namespace F9Engine {

class ColliderComponent;

/// <summary>
/// Unityの Physics クラスに準拠した統合物理・レイキャスト・衝突判定クラス（F9Engine エンジン機能）
/// </summary>
class Physics {
public:
  // シーンのジオメトリ・コライダーリストの登録（静的API用）
  static void SetTriangles(const std::vector<Triangle> *triangles);
  static void SetColliders(const std::vector<ColliderComponent *> *colliders);
  static void Clear();

  // ─── 1. レイキャスト判定 (Raycast) ───────────────────────────
  static bool Raycast(const Ray &ray, RaycastHit *hitInfo,
                      float maxDistance = 1000.0f,
                      uint32_t layerMask = CollisionLayer::All);
  static bool Raycast(const Vector3 &origin, const Vector3 &direction,
                      RaycastHit *hitInfo, float maxDistance = 1000.0f,
                      uint32_t layerMask = CollisionLayer::All);
  static bool Raycast(const Ray &ray, const std::vector<Triangle> &triangles,
                      RaycastHit *hitInfo, float maxDistance = 1000.0f,
                      uint32_t layerMask = CollisionLayer::All);

  static std::vector<RaycastHit>
  RaycastAll(const Ray &ray, float maxDistance = 1000.0f,
             uint32_t layerMask = CollisionLayer::All);
  static std::vector<RaycastHit>
  RaycastAll(const Vector3 &origin, const Vector3 &direction,
             float maxDistance = 1000.0f,
             uint32_t layerMask = CollisionLayer::All);
  static std::vector<RaycastHit>
  RaycastAll(const Ray &ray, const std::vector<Triangle> &triangles,
             float maxDistance = 1000.0f,
             uint32_t layerMask = CollisionLayer::All);

  // ─── 2. 球体判定 (Sphere) ───────────────────────────────────
  static bool SphereCast(const Vector3 &origin, float radius,
                         const Vector3 &direction, RaycastHit *hitInfo,
                         float maxDistance = 1000.0f,
                         uint32_t layerMask = CollisionLayer::All);
  static bool SphereCast(const Vector3 &origin, float radius,
                         const Vector3 &direction,
                         const std::vector<Triangle> &triangles,
                         RaycastHit *hitInfo, float maxDistance = 1000.0f,
                         uint32_t layerMask = CollisionLayer::All);

  static bool CheckSphere(const Vector3 &position, float radius,
                          uint32_t layerMask = CollisionLayer::All);

  static std::vector<ColliderComponent *>
  OverlapSphere(const Vector3 &position, float radius,
                uint32_t layerMask = CollisionLayer::All);

  // ─── 3. ボックス・AABB判定 (Box / AABB) ──────────────────────
  static bool CheckBox(const Vector3 &center, const Vector3 &halfExtents,
                       uint32_t layerMask = CollisionLayer::All);
  static bool CheckAABB(const AABB &aabb,
                        uint32_t layerMask = CollisionLayer::All);

  static std::vector<ColliderComponent *>
  OverlapBox(const Vector3 &center, const Vector3 &halfExtents,
             uint32_t layerMask = CollisionLayer::All);
  static std::vector<ColliderComponent *>
  OverlapAABB(const AABB &aabb, uint32_t layerMask = CollisionLayer::All);

  // ─── 4. 幾何形状交差判定ユーティリティ ─────────────────────────
  static bool Intersect(const Sphere &a, const Sphere &b);
  static bool Intersect(const AABB &a, const AABB &b);
  static bool Intersect(const Sphere &sphere, const AABB &aabb);
  static bool Intersect(const AABB &aabb, const Sphere &sphere);
  static bool Intersect(const Sphere &sphere, const Triangle &triangle,
                        Vector3 *outClosestPoint = nullptr);
  static bool Intersect(const AABB &aabb, const Triangle &triangle);
  static bool Intersect(const Ray &ray, const Sphere &sphere,
                        float *outDistance = nullptr,
                        Vector3 *outHitPoint = nullptr);
  static bool Intersect(const Ray &ray, const AABB &aabb,
                        float *outDistance = nullptr,
                        Vector3 *outHitPoint = nullptr);

  // 補助関数: 三角形の法線とプロパティからレイヤーを自動判定
  static uint32_t GetTriangleLayer(const Triangle &tri, const Vector3 &normal);

  // 補助関数: 点から三角形への最近接点を計算
  static Vector3 ClosestPointOnTriangle(const Vector3 &point,
                                        const Triangle &triangle);

private:
  static const std::vector<ColliderComponent *> &GetActiveColliders();

  static const std::vector<Triangle> *sTriangles_;
  static const std::vector<ColliderComponent *> *sColliders_;
};

} // namespace F9Engine
