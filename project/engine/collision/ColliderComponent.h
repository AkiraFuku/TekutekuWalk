#pragma once
#include "CollisionTypes.h"
#include <functional>
#include <string>
#include <vector>

namespace F9Engine {

/// <summary>
/// Unity風の汎用コライダーコンポーネント（F9Engine エンジン機能）
/// コンストラクタ／デストラクタで CollisionSystem へ自動登録・自動解除される（RAII）
/// </summary>
class ColliderComponent {
public:
  using EventCallback = std::function<void(const CollisionInfo &)>;
  using PositionGetter = std::function<Vector3()>;
  using PositionAdder = std::function<void(const Vector3 &)>;

  ColliderComponent();
  virtual ~ColliderComponent();

  ColliderComponent(const ColliderComponent &) = delete;
  ColliderComponent &operator=(const ColliderComponent &) = delete;

  virtual void Update();
  virtual void Draw();

  // ─── 基本トランスフォーム ───
  void SetOffset(const Vector3 &offset) { offset_ = offset; }
  const Vector3 &GetOffset() const { return offset_; }

  void SetPosition(const Vector3 &position) { position_ = position; }
  virtual Vector3 GetWorldPosition() const;

  void SetRotation(const Quaternion &rotation) { rotation_ = rotation; }
  const Quaternion &GetRotation() const { return rotation_; }

  float GetRadius() const { return radius_; }
  void SetRadius(float radius) { radius_ = radius; }

  // ─── レイヤー・状態フラグ ───
  CollisionLayerId GetLayerId() const { return layerId_; }
  void SetLayerId(CollisionLayerId layerId) { layerId_ = layerId; }

  uint32_t GetLayerMask() const { return layerMask_; }
  void SetLayerMask(uint32_t mask) { layerMask_ = mask; }

  bool IsCollide() const { return isCollide_; }
  void SetCollide(bool collide) { isCollide_ = collide; }

  bool IsStatic() const { return isStatic_; }
  void SetStatic(bool isStatic) { isStatic_ = isStatic; }

  bool IsTrigger() const { return isTrigger_; }
  void SetTrigger(bool isTrigger) { isTrigger_ = isTrigger; }

  const std::string &GetTag() const { return tag_; }
  void SetTag(const std::string &tag) { tag_ = tag; }

  // ─── オーナー連携（ゲーム非依存） ───
  void SetRawOwner(void *owner) { rawOwner_ = owner; }
  void *GetRawOwner() const { return rawOwner_; }

  template <typename T> T *GetRawOwnerAs() const {
    return static_cast<T *>(rawOwner_);
  }

  void SetPositionGetter(PositionGetter getter) {
    positionGetter_ = std::move(getter);
  }
  void SetPositionAdder(PositionAdder adder) {
    positionAdder_ = std::move(adder);
  }
  void ApplyPushOffset(const Vector3 &delta);

  // ─── 形状（マルチスフィア / AABB） ───
  void ClearSpheres() { sphereDefs_.clear(); }
  void AddSphere(const std::string &name, const Vector3 &offset, float radius,
                 const Quaternion &localRotate = {0.0f, 0.0f, 0.0f, 1.0f});
  bool SetSphereOffset(const std::string &name, const Vector3 &offset);
  bool SetSphereRadius(const std::string &name, float radius);
  const std::vector<CollisionSphereDef> &GetSphereDefs() const {
    return sphereDefs_;
  }
  std::vector<Sphere> GetWorldSpheres() const;

  void ClearAABBs() { aabbDefs_.clear(); }
  void AddAABB(const std::string &name, const Vector3 &offset,
               const Vector3 &halfSize);
  bool SetAABBOffset(const std::string &name, const Vector3 &offset);
  bool SetAABBHalfSize(const std::string &name, const Vector3 &halfSize);
  const std::vector<CollisionAABBDef> &GetAABBDefs() const {
    return aabbDefs_;
  }
  std::vector<AABB> GetWorldAABBs() const;

  bool Intersects(const ColliderComponent &other) const;

  // ─── Unity風衝突イベントコールバック ───
  void SetOnTriggerEnter(EventCallback cb) { onTriggerEnter_ = std::move(cb); }
  void SetOnTriggerStay(EventCallback cb) { onTriggerStay_ = std::move(cb); }
  void SetOnTriggerExit(EventCallback cb) { onTriggerExit_ = std::move(cb); }
  void SetOnCollisionEnter(EventCallback cb) {
    onCollisionEnter_ = std::move(cb);
  }
  void SetOnCollisionStay(EventCallback cb) {
    onCollisionStay_ = std::move(cb);
  }
  void SetOnCollisionExit(EventCallback cb) {
    onCollisionExit_ = std::move(cb);
  }

  // CollisionSystem から呼び出されるディスパッチ用フック
  virtual void NotifyTriggerEnter(const CollisionInfo &info);
  virtual void NotifyTriggerStay(const CollisionInfo &info);
  virtual void NotifyTriggerExit(const CollisionInfo &info);
  virtual void NotifyCollisionEnter(const CollisionInfo &info);
  virtual void NotifyCollisionStay(const CollisionInfo &info);
  virtual void NotifyCollisionExit(const CollisionInfo &info);

protected:
  Vector3 position_ = {};
  Vector3 offset_ = {};
  Quaternion rotation_ = {0.0f, 0.0f, 0.0f, 1.0f};
  float radius_ = 1.0f;

  CollisionLayerId layerId_ = 0;
  uint32_t layerMask_ = CollisionLayer::Default;
  bool isCollide_ = true;
  bool isStatic_ = false;
  bool isTrigger_ = true;
  std::string tag_;

  void *rawOwner_ = nullptr;
  PositionGetter positionGetter_;
  PositionAdder positionAdder_;

  std::vector<CollisionSphereDef> sphereDefs_;
  std::vector<CollisionAABBDef> aabbDefs_;

  EventCallback onTriggerEnter_;
  EventCallback onTriggerStay_;
  EventCallback onTriggerExit_;
  EventCallback onCollisionEnter_;
  EventCallback onCollisionStay_;
  EventCallback onCollisionExit_;
};

} // namespace F9Engine
