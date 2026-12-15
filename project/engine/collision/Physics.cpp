#include "Physics.h"
#include "ColliderComponent.h"
#include "CollisionSystem.h"
#include "MathFunction.h"
#include <algorithm>
#include <cmath>

namespace F9Engine {

const std::vector<Triangle> *Physics::sTriangles_ = nullptr;
const std::vector<ColliderComponent *> *Physics::sColliders_ = nullptr;

void Physics::SetTriangles(const std::vector<Triangle> *triangles) {
  sTriangles_ = triangles;
}

void Physics::SetColliders(const std::vector<ColliderComponent *> *colliders) {
  sColliders_ = colliders;
}

void Physics::Clear() {
  sTriangles_ = nullptr;
  sColliders_ = nullptr;
}

const std::vector<ColliderComponent *> &Physics::GetActiveColliders() {
  if (sColliders_) {
    return *sColliders_;
  }
  return CollisionSystem::GetInstance()->GetColliders();
}

uint32_t Physics::GetTriangleLayer(const Triangle &tri, const Vector3 &normal) {
  if (tri.isOneway) {
    return CollisionLayer::OneWay;
  }
  if (normal.y >= 0.7f) {
    return CollisionLayer::Ground;
  }
  return CollisionLayer::Wall;
}

Vector3 Physics::ClosestPointOnTriangle(const Vector3 &p, const Triangle &tri) {
  const Vector3 &a = tri.vertices[0];
  const Vector3 &b = tri.vertices[1];
  const Vector3 &c = tri.vertices[2];

  Vector3 ab = Subtract(b, a);
  Vector3 ac = Subtract(c, a);
  Vector3 ap = Subtract(p, a);

  float d1 = Dot(ab, ap);
  float d2 = Dot(ac, ap);
  if (d1 <= 0.0f && d2 <= 0.0f) {
    return a;
  }

  Vector3 bp = Subtract(p, b);
  float d3 = Dot(ab, bp);
  float d4 = Dot(ac, bp);
  if (d3 >= 0.0f && d4 <= d3) {
    return b;
  }

  float vc = d1 * d4 - d3 * d2;
  if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
    float v = d1 / (d1 - d3);
    return Add(a, Multiply(v, ab));
  }

  Vector3 cp = Subtract(p, c);
  float d5 = Dot(ab, cp);
  float d6 = Dot(ac, cp);
  if (d6 >= 0.0f && d5 <= d6) {
    return c;
  }

  float vb = d5 * d2 - d1 * d6;
  if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
    float w = d2 / (d2 - d6);
    return Add(a, Multiply(w, ac));
  }

  float va = d3 * d6 - d5 * d4;
  if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
    float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
    return Add(b, Multiply(w, Subtract(c, b)));
  }

  float denom = 1.0f / (va + vb + vc);
  float v = vb * denom;
  float w = vc * denom;
  return Add(a, Add(Multiply(v, ab), Multiply(w, ac)));
}

// ─── 幾何形状交差判定 ──────────────────────────────────────────

bool Physics::Intersect(const Sphere &a, const Sphere &b) {
  Vector3 diff = Subtract(a.center, b.center);
  float distSq = Dot(diff, diff);
  float r = a.radius + b.radius;
  return distSq <= (r * r);
}

bool Physics::Intersect(const AABB &a, const AABB &b) {
  if (a.max.x < b.min.x || a.min.x > b.max.x)
    return false;
  if (a.max.y < b.min.y || a.min.y > b.max.y)
    return false;
  if (a.max.z < b.min.z || a.min.z > b.max.z)
    return false;
  return true;
}

bool Physics::Intersect(const Sphere &sphere, const AABB &aabb) {
  Vector3 closestPoint = {
      (std::max)(aabb.min.x, (std::min)(sphere.center.x, aabb.max.x)),
      (std::max)(aabb.min.y, (std::min)(sphere.center.y, aabb.max.y)),
      (std::max)(aabb.min.z, (std::min)(sphere.center.z, aabb.max.z))};
  Vector3 diff = Subtract(sphere.center, closestPoint);
  return Dot(diff, diff) <= (sphere.radius * sphere.radius);
}

bool Physics::Intersect(const AABB &aabb, const Sphere &sphere) {
  return Intersect(sphere, aabb);
}

bool Physics::Intersect(const Sphere &sphere, const Triangle &triangle,
                        Vector3 *outClosestPoint) {
  Vector3 closest = ClosestPointOnTriangle(sphere.center, triangle);
  if (outClosestPoint) {
    *outClosestPoint = closest;
  }
  Vector3 diff = Subtract(sphere.center, closest);
  return Dot(diff, diff) <= (sphere.radius * sphere.radius);
}

bool Physics::Intersect(const AABB &aabb, const Triangle &triangle) {
  Vector3 boxCenter = Multiply(0.5f, Add(aabb.min, aabb.max));
  Vector3 boxExtents = Multiply(0.5f, Subtract(aabb.max, aabb.min));

  Vector3 v0 = Subtract(triangle.vertices[0], boxCenter);
  Vector3 v1 = Subtract(triangle.vertices[1], boxCenter);
  Vector3 v2 = Subtract(triangle.vertices[2], boxCenter);

  Vector3 f0 = Subtract(v1, v0);
  Vector3 f1 = Subtract(v2, v1);
  Vector3 f2 = Subtract(v0, v2);

  Vector3 triMin = {(std::min)({v0.x, v1.x, v2.x}),
                    (std::min)({v0.y, v1.y, v2.y}),
                    (std::min)({v0.z, v1.z, v2.z})};
  Vector3 triMax = {(std::max)({v0.x, v1.x, v2.x}),
                    (std::max)({v0.y, v1.y, v2.y}),
                    (std::max)({v0.z, v1.z, v2.z})};
  if (triMin.x > boxExtents.x || triMax.x < -boxExtents.x)
    return false;
  if (triMin.y > boxExtents.y || triMax.y < -boxExtents.y)
    return false;
  if (triMin.z > boxExtents.z || triMax.z < -boxExtents.z)
    return false;

  Vector3 normal = Normalize(Cross(f0, f1));
  if (Length(normal) > 0.0001f) {
    float r = boxExtents.x * std::abs(normal.x) +
              boxExtents.y * std::abs(normal.y) +
              boxExtents.z * std::abs(normal.z);
    float s = Dot(normal, v0);
    if (std::abs(s) > r)
      return false;
  }

  float rad = boxExtents.y * std::abs(f0.z) + boxExtents.z * std::abs(f0.y);
  float p0 = v0.z * f0.y - v0.y * f0.z;
  float p2 = v2.z * f0.y - v2.y * f0.z;
  if ((std::min)(p0, p2) > rad || (std::max)(p0, p2) < -rad)
    return false;

  rad = boxExtents.y * std::abs(f1.z) + boxExtents.z * std::abs(f1.y);
  p0 = v0.z * f1.y - v0.y * f1.z;
  float p1 = v1.z * f1.y - v1.y * f1.z;
  if ((std::min)(p0, p1) > rad || (std::max)(p0, p1) < -rad)
    return false;

  rad = boxExtents.y * std::abs(f2.z) + boxExtents.z * std::abs(f2.y);
  p0 = v0.z * f2.y - v0.y * f2.z;
  p1 = v1.z * f2.y - v1.y * f2.z;
  if ((std::min)(p0, p1) > rad || (std::max)(p0, p1) < -rad)
    return false;

  rad = boxExtents.x * std::abs(f0.z) + boxExtents.z * std::abs(f0.x);
  p0 = -v0.z * f0.x + v0.x * f0.z;
  p2 = -v2.z * f0.x + v2.x * f0.z;
  if ((std::min)(p0, p2) > rad || (std::max)(p0, p2) < -rad)
    return false;

  rad = boxExtents.x * std::abs(f1.z) + boxExtents.z * std::abs(f1.x);
  p0 = -v0.z * f1.x + v0.x * f1.z;
  p1 = -v1.z * f1.x + v1.x * f1.z;
  if ((std::min)(p0, p1) > rad || (std::max)(p0, p1) < -rad)
    return false;

  rad = boxExtents.x * std::abs(f2.z) + boxExtents.z * std::abs(f2.x);
  p0 = -v0.z * f2.x + v0.x * f2.z;
  p1 = -v1.z * f2.x + v1.x * f2.z;
  if ((std::min)(p0, p1) > rad || (std::max)(p0, p1) < -rad)
    return false;

  rad = boxExtents.x * std::abs(f0.y) + boxExtents.y * std::abs(f0.x);
  p0 = v0.y * f0.x - v0.x * f0.y;
  p2 = v2.y * f0.x - v2.x * f0.y;
  if ((std::min)(p0, p2) > rad || (std::max)(p0, p2) < -rad)
    return false;

  rad = boxExtents.x * std::abs(f1.y) + boxExtents.y * std::abs(f1.x);
  p0 = v0.y * f1.x - v0.x * f1.y;
  p1 = v1.y * f1.x - v1.x * f1.y;
  if ((std::min)(p0, p1) > rad || (std::max)(p0, p1) < -rad)
    return false;

  rad = boxExtents.x * std::abs(f2.y) + boxExtents.y * std::abs(f2.x);
  p0 = v0.y * f2.x - v0.x * f2.y;
  p1 = v1.y * f2.x - v1.x * f2.y;
  if ((std::min)(p0, p1) > rad || (std::max)(p0, p1) < -rad)
    return false;

  return true;
}

bool Physics::Intersect(const Ray &ray, const Sphere &sphere,
                        float *outDistance, Vector3 *outHitPoint) {
  Vector3 m = Subtract(ray.origin, sphere.center);
  Vector3 dir =
      (Length(ray.diff) > 0.0001f) ? Normalize(ray.diff) : Vector3{0, 0, 1};
  float b = Dot(m, dir);
  float c = Dot(m, m) - (sphere.radius * sphere.radius);

  if (c > 0.0f && b > 0.0f)
    return false;
  float discr = b * b - c;
  if (discr < 0.0f)
    return false;

  float t = -b - std::sqrt(discr);
  if (t < 0.0f)
    t = 0.0f;

  if (outDistance)
    *outDistance = t;
  if (outHitPoint)
    *outHitPoint = Add(ray.origin, Multiply(t, dir));
  return true;
}

bool Physics::Intersect(const Ray &ray, const AABB &aabb, float *outDistance,
                        Vector3 *outHitPoint) {
  Vector3 dir =
      (Length(ray.diff) > 0.0001f) ? Normalize(ray.diff) : Vector3{0, 0, 1};
  float tmin = 0.0f;
  float tmax = FLT_MAX;

  if (std::abs(dir.x) < 1e-6f) {
    if (ray.origin.x < aabb.min.x || ray.origin.x > aabb.max.x)
      return false;
  } else {
    float invD = 1.0f / dir.x;
    float t1 = (aabb.min.x - ray.origin.x) * invD;
    float t2 = (aabb.max.x - ray.origin.x) * invD;
    if (t1 > t2)
      std::swap(t1, t2);
    tmin = (std::max)(tmin, t1);
    tmax = (std::min)(tmax, t2);
    if (tmin > tmax)
      return false;
  }

  if (std::abs(dir.y) < 1e-6f) {
    if (ray.origin.y < aabb.min.y || ray.origin.y > aabb.max.y)
      return false;
  } else {
    float invD = 1.0f / dir.y;
    float t1 = (aabb.min.y - ray.origin.y) * invD;
    float t2 = (aabb.max.y - ray.origin.y) * invD;
    if (t1 > t2)
      std::swap(t1, t2);
    tmin = (std::max)(tmin, t1);
    tmax = (std::min)(tmax, t2);
    if (tmin > tmax)
      return false;
  }

  if (std::abs(dir.z) < 1e-6f) {
    if (ray.origin.z < aabb.min.z || ray.origin.z > aabb.max.z)
      return false;
  } else {
    float invD = 1.0f / dir.z;
    float t1 = (aabb.min.z - ray.origin.z) * invD;
    float t2 = (aabb.max.z - ray.origin.z) * invD;
    if (t1 > t2)
      std::swap(t1, t2);
    tmin = (std::max)(tmin, t1);
    tmax = (std::min)(tmax, t2);
    if (tmin > tmax)
      return false;
  }

  if (outDistance)
    *outDistance = tmin;
  if (outHitPoint)
    *outHitPoint = Add(ray.origin, Multiply(tmin, dir));
  return true;
}

namespace {

inline bool FastRayAABBIntersect(const Ray &normRay, const AABB &aabb,
                                 float maxDist, float *outTmin = nullptr) {
  float tmin = 0.0f;
  float tmax = maxDist;

  if (std::abs(normRay.diff.x) < 1e-6f) {
    if (normRay.origin.x < aabb.min.x || normRay.origin.x > aabb.max.x)
      return false;
  } else {
    float invD = 1.0f / normRay.diff.x;
    float t1 = (aabb.min.x - normRay.origin.x) * invD;
    float t2 = (aabb.max.x - normRay.origin.x) * invD;
    if (t1 > t2)
      std::swap(t1, t2);
    tmin = (std::max)(tmin, t1);
    tmax = (std::min)(tmax, t2);
    if (tmin > tmax)
      return false;
  }

  if (std::abs(normRay.diff.y) < 1e-6f) {
    if (normRay.origin.y < aabb.min.y || normRay.origin.y > aabb.max.y)
      return false;
  } else {
    float invD = 1.0f / normRay.diff.y;
    float t1 = (aabb.min.y - normRay.origin.y) * invD;
    float t2 = (aabb.max.y - normRay.origin.y) * invD;
    if (t1 > t2)
      std::swap(t1, t2);
    tmin = (std::max)(tmin, t1);
    tmax = (std::min)(tmax, t2);
    if (tmin > tmax)
      return false;
  }

  if (std::abs(normRay.diff.z) < 1e-6f) {
    if (normRay.origin.z < aabb.min.z || normRay.origin.z > aabb.max.z)
      return false;
  } else {
    float invD = 1.0f / normRay.diff.z;
    float t1 = (aabb.min.z - normRay.origin.z) * invD;
    float t2 = (aabb.max.z - normRay.origin.z) * invD;
    if (t1 > t2)
      std::swap(t1, t2);
    tmin = (std::max)(tmin, t1);
    tmax = (std::min)(tmax, t2);
    if (tmin > tmax)
      return false;
  }

  if (outTmin)
    *outTmin = tmin;
  return true;
}

AABB CalcRayAABB(const Ray &normRay, float maxDist) {
  Vector3 endPoint = Add(normRay.origin, Multiply(maxDist, normRay.diff));
  AABB box;
  box.min.x = (std::min)(normRay.origin.x, endPoint.x);
  box.min.y = (std::min)(normRay.origin.y, endPoint.y);
  box.min.z = (std::min)(normRay.origin.z, endPoint.z);
  box.max.x = (std::max)(normRay.origin.x, endPoint.x);
  box.max.y = (std::max)(normRay.origin.y, endPoint.y);
  box.max.z = (std::max)(normRay.origin.z, endPoint.z);
  return box;
}

} // namespace

// ─── 1. レイキャスト判定 (Raycast) ───────────────────────────

bool Physics::Raycast(const Ray &ray, RaycastHit *hitInfo, float maxDistance,
                      uint32_t layerMask) {
  if (!sTriangles_)
    return false;
  return Raycast(ray, *sTriangles_, hitInfo, maxDistance, layerMask);
}

bool Physics::Raycast(const Vector3 &origin, const Vector3 &direction,
                      RaycastHit *hitInfo, float maxDistance,
                      uint32_t layerMask) {
  Vector3 dir =
      (Length(direction) > 0.0001f) ? Normalize(direction) : Vector3{0, 0, 1};
  Ray ray;
  ray.origin = origin;
  ray.diff = dir;
  return Raycast(ray, hitInfo, maxDistance, layerMask);
}

bool Physics::Raycast(const Ray &ray, const std::vector<Triangle> &triangles,
                      RaycastHit *hitInfo, float maxDistance,
                      uint32_t layerMask) {
  if (hitInfo) {
    hitInfo->hit = false;
    hitInfo->distance = FLT_MAX;
  }

  float rayLen = Length(ray.diff);
  Vector3 dir = (rayLen > 0.0001f) ? Normalize(ray.diff) : Vector3{0, 0, 1};

  Ray normRay;
  normRay.origin = ray.origin;
  normRay.diff = dir;

  bool found = false;
  float closestDist = maxDistance;
  RaycastHit bestHit;
  AABB rayAABB = CalcRayAABB(normRay, closestDist);

  for (const Triangle &tri : triangles) {
    AABB triAABB = GetTriangleAABB(tri);
    if (!IsOverlapAABB(rayAABB, triAABB)) {
      continue;
    }

    float boxDist = 0.0f;
    if (!FastRayAABBIntersect(normRay, triAABB, closestDist, &boxDist)) {
      continue;
    }
    if (boxDist > closestDist) {
      continue;
    }

    float t = 0.0f;
    Vector3 hitPoint = {};
    RayTriangleCollisionResult result = RayTriangleCollisionResult::NoCollision;

    if (CheckRayTriangle(normRay, tri, &t, &hitPoint, &result)) {
      if (t >= 0.0f && t <= closestDist) {
        Vector3 v01 = Subtract(tri.vertices[1], tri.vertices[0]);
        Vector3 v12 = Subtract(tri.vertices[2], tri.vertices[1]);
        Vector3 normal = Normalize(Cross(v01, v12));
        if (result == RayTriangleCollisionResult::BackFace) {
          normal = Multiply(-1.0f, normal);
        }

        uint32_t triLayer = GetTriangleLayer(tri, normal);
        if ((triLayer & layerMask) == 0) {
          continue;
        }

        closestDist = t;
        found = true;
        rayAABB = CalcRayAABB(normRay, closestDist);

        bestHit.hit = true;
        bestHit.distance = t;
        bestHit.point = hitPoint;
        bestHit.normal = normal;
        bestHit.triangle = tri;
        bestHit.layer = triLayer;
        bestHit.faceResult = result;
        bestHit.collider = nullptr;
        bestHit.owner = nullptr;
      }
    }
  }

  if (sColliders_) {
    for (ColliderComponent *col : *sColliders_) {
      if (!col || !col->IsCollide())
        continue;

      uint32_t colLayer = col->GetLayerMask();
      if ((colLayer & layerMask) == 0)
        continue;

      const std::vector<Sphere> spheres = col->GetWorldSpheres();
      for (const Sphere &sphere : spheres) {
        float dist = 0.0f;
        Vector3 hitPoint = {};
        if (Intersect(normRay, sphere, &dist, &hitPoint)) {
          if (dist >= 0.0f && dist < closestDist) {
            closestDist = dist;
            found = true;

            bestHit.hit = true;
            bestHit.distance = dist;
            bestHit.point = hitPoint;
            bestHit.normal = (dist > 0.0001f)
                                 ? Normalize(Subtract(hitPoint, sphere.center))
                                 : Vector3{0, 1, 0};
            bestHit.collider = col;
            bestHit.owner = col->GetRawOwner();
            bestHit.layer = colLayer;
            bestHit.faceResult = RayTriangleCollisionResult::FrontFace;
          }
        }
      }
    }
  }

  if (found && hitInfo) {
    *hitInfo = bestHit;
  }
  return found;
}

std::vector<RaycastHit> Physics::RaycastAll(const Ray &ray, float maxDistance,
                                            uint32_t layerMask) {
  if (!sTriangles_)
    return {};
  return RaycastAll(ray, *sTriangles_, maxDistance, layerMask);
}

std::vector<RaycastHit> Physics::RaycastAll(const Vector3 &origin,
                                            const Vector3 &direction,
                                            float maxDistance,
                                            uint32_t layerMask) {
  Vector3 dir =
      (Length(direction) > 0.0001f) ? Normalize(direction) : Vector3{0, 0, 1};
  Ray ray;
  ray.origin = origin;
  ray.diff = dir;
  return RaycastAll(ray, maxDistance, layerMask);
}

std::vector<RaycastHit>
Physics::RaycastAll(const Ray &ray, const std::vector<Triangle> &triangles,
                    float maxDistance, uint32_t layerMask) {
  std::vector<RaycastHit> hits;

  Vector3 dir =
      (Length(ray.diff) > 0.0001f) ? Normalize(ray.diff) : Vector3{0, 0, 1};
  Ray normRay;
  normRay.origin = ray.origin;
  normRay.diff = dir;

  AABB rayAABB = CalcRayAABB(normRay, maxDistance);

  for (const Triangle &tri : triangles) {
    AABB triAABB = GetTriangleAABB(tri);
    if (!IsOverlapAABB(rayAABB, triAABB)) {
      continue;
    }

    float boxDist = 0.0f;
    if (!FastRayAABBIntersect(normRay, triAABB, maxDistance, &boxDist)) {
      continue;
    }
    if (boxDist > maxDistance) {
      continue;
    }

    float t = 0.0f;
    Vector3 hitPoint = {};
    RayTriangleCollisionResult result = RayTriangleCollisionResult::NoCollision;

    if (CheckRayTriangle(normRay, tri, &t, &hitPoint, &result)) {
      if (t >= 0.0f && t <= maxDistance) {
        Vector3 v01 = Subtract(tri.vertices[1], tri.vertices[0]);
        Vector3 v12 = Subtract(tri.vertices[2], tri.vertices[1]);
        Vector3 normal = Normalize(Cross(v01, v12));
        if (result == RayTriangleCollisionResult::BackFace) {
          normal = Multiply(-1.0f, normal);
        }

        uint32_t triLayer = GetTriangleLayer(tri, normal);
        if ((triLayer & layerMask) == 0)
          continue;

        RaycastHit hit;
        hit.hit = true;
        hit.distance = t;
        hit.point = hitPoint;
        hit.normal = normal;
        hit.triangle = tri;
        hit.layer = triLayer;
        hit.faceResult = result;
        hits.push_back(hit);
      }
    }
  }

  if (sColliders_) {
    for (ColliderComponent *col : *sColliders_) {
      if (!col || !col->IsCollide())
        continue;

      uint32_t colLayer = col->GetLayerMask();
      if ((colLayer & layerMask) == 0)
        continue;

      const std::vector<Sphere> spheres = col->GetWorldSpheres();
      for (const Sphere &sphere : spheres) {
        float dist = 0.0f;
        Vector3 hitPoint = {};
        if (Intersect(normRay, sphere, &dist, &hitPoint)) {
          if (dist >= 0.0f && dist <= maxDistance) {
            RaycastHit hit;
            hit.hit = true;
            hit.distance = dist;
            hit.point = hitPoint;
            hit.normal = (dist > 0.0001f)
                             ? Normalize(Subtract(hitPoint, sphere.center))
                             : Vector3{0, 1, 0};
            hit.collider = col;
            hit.owner = col->GetRawOwner();
            hit.layer = colLayer;
            hits.push_back(hit);
          }
        }
      }
    }
  }

  std::sort(hits.begin(), hits.end(),
            [](const RaycastHit &a, const RaycastHit &b) {
              return a.distance < b.distance;
            });

  return hits;
}

// ─── 2. 球体判定 (Sphere) ───────────────────────────────────

bool Physics::SphereCast(const Vector3 &origin, float radius,
                         const Vector3 &direction, RaycastHit *hitInfo,
                         float maxDistance, uint32_t layerMask) {
  if (!sTriangles_)
    return false;
  return SphereCast(origin, radius, direction, *sTriangles_, hitInfo,
                    maxDistance, layerMask);
}

bool Physics::SphereCast(const Vector3 &origin, float radius,
                         const Vector3 &direction,
                         const std::vector<Triangle> &triangles,
                         RaycastHit *hitInfo, float maxDistance,
                         uint32_t layerMask) {
  if (hitInfo) {
    hitInfo->hit = false;
    hitInfo->distance = FLT_MAX;
  }

  Vector3 dir =
      (Length(direction) > 0.0001f) ? Normalize(direction) : Vector3{0, 0, 1};
  bool found = false;
  float closestDist = maxDistance;
  RaycastHit bestHit;

  for (const Triangle &tri : triangles) {
    Vector3 v01 = Subtract(tri.vertices[1], tri.vertices[0]);
    Vector3 v12 = Subtract(tri.vertices[2], tri.vertices[1]);
    Vector3 normal = Normalize(Cross(v01, v12));
    if (Length(normal) < 0.0001f)
      continue;

    float dot = Dot(dir, normal);
    if (dot >= 0.0f) {
      normal = Multiply(-1.0f, normal);
      dot = Dot(dir, normal);
      if (dot >= 0.0f)
        continue;
    }

    uint32_t triLayer = GetTriangleLayer(tri, normal);
    if ((triLayer & layerMask) == 0)
      continue;

    float planeD = Dot(tri.vertices[0], normal) + radius;
    float t = (planeD - Dot(origin, normal)) / dot;

    if (t >= 0.0f && t < closestDist) {
      Vector3 sphereCenterAtT = Add(origin, Multiply(t, dir));
      Vector3 closest = ClosestPointOnTriangle(sphereCenterAtT, tri);
      Vector3 diff = Subtract(sphereCenterAtT, closest);

      if (Dot(diff, diff) <= (radius * radius * 1.05f)) {
        closestDist = t;
        found = true;

        bestHit.hit = true;
        bestHit.distance = t;
        bestHit.point = closest;
        bestHit.normal = (Length(diff) > 0.0001f) ? Normalize(diff) : normal;
        bestHit.triangle = tri;
        bestHit.layer = triLayer;
      }
    }
  }

  if (found && hitInfo) {
    *hitInfo = bestHit;
  }
  return found;
}

bool Physics::CheckSphere(const Vector3 &position, float radius,
                          uint32_t layerMask) {
  Sphere s = {position, radius};

  if (sTriangles_) {
    for (const Triangle &tri : *sTriangles_) {
      Vector3 v01 = Subtract(tri.vertices[1], tri.vertices[0]);
      Vector3 v12 = Subtract(tri.vertices[2], tri.vertices[1]);
      Vector3 normal = Normalize(Cross(v01, v12));
      uint32_t triLayer = GetTriangleLayer(tri, normal);
      if ((triLayer & layerMask) == 0)
        continue;

      if (Intersect(s, tri))
        return true;
    }
  }

  for (ColliderComponent *col : GetActiveColliders()) {
    if (!col || !col->IsCollide())
      continue;
    if ((col->GetLayerMask() & layerMask) == 0)
      continue;

    const std::vector<Sphere> spheres = col->GetWorldSpheres();
    for (const Sphere &cs : spheres) {
      if (Intersect(s, cs))
        return true;
    }
  }

  return false;
}

std::vector<ColliderComponent *>
Physics::OverlapSphere(const Vector3 &position, float radius,
                       uint32_t layerMask) {
  std::vector<ColliderComponent *> result;
  Sphere s = {position, radius};

  for (ColliderComponent *col : GetActiveColliders()) {
    if (!col || !col->IsCollide())
      continue;
    if ((col->GetLayerMask() & layerMask) == 0)
      continue;

    const std::vector<Sphere> spheres = col->GetWorldSpheres();
    for (const Sphere &cs : spheres) {
      if (Intersect(s, cs)) {
        result.push_back(col);
        break;
      }
    }
  }
  return result;
}

// ─── 3. ボックス・AABB判定 (Box / AABB) ──────────────────────

bool Physics::CheckBox(const Vector3 &center, const Vector3 &halfExtents,
                       uint32_t layerMask) {
  AABB aabb = {Subtract(center, halfExtents), Add(center, halfExtents)};
  return CheckAABB(aabb, layerMask);
}

bool Physics::CheckAABB(const AABB &aabb, uint32_t layerMask) {
  if (sTriangles_) {
    for (const Triangle &tri : *sTriangles_) {
      Vector3 v01 = Subtract(tri.vertices[1], tri.vertices[0]);
      Vector3 v12 = Subtract(tri.vertices[2], tri.vertices[1]);
      Vector3 normal = Normalize(Cross(v01, v12));
      uint32_t triLayer = GetTriangleLayer(tri, normal);
      if ((triLayer & layerMask) == 0)
        continue;

      if (Intersect(aabb, tri))
        return true;
    }
  }

  for (ColliderComponent *col : GetActiveColliders()) {
    if (!col || !col->IsCollide())
      continue;
    if ((col->GetLayerMask() & layerMask) == 0)
      continue;

    Sphere colSphere = {col->GetWorldPosition(), col->GetRadius()};
    if (Intersect(aabb, colSphere))
      return true;
  }

  return false;
}

std::vector<ColliderComponent *>
Physics::OverlapBox(const Vector3 &center, const Vector3 &halfExtents,
                    uint32_t layerMask) {
  AABB aabb = {Subtract(center, halfExtents), Add(center, halfExtents)};
  return OverlapAABB(aabb, layerMask);
}

std::vector<ColliderComponent *> Physics::OverlapAABB(const AABB &aabb,
                                                      uint32_t layerMask) {
  std::vector<ColliderComponent *> result;
  for (ColliderComponent *col : GetActiveColliders()) {
    if (!col || !col->IsCollide())
      continue;
    if ((col->GetLayerMask() & layerMask) == 0)
      continue;

    Sphere colSphere = {col->GetWorldPosition(), col->GetRadius()};
    if (Intersect(aabb, colSphere)) {
      result.push_back(col);
    }
  }
  return result;
}

} // namespace F9Engine
