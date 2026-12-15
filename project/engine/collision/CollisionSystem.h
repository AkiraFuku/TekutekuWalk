#pragma once
#include "CollisionTypes.h"
#include "Singleton.h"
#include <map>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>

namespace F9Engine {

class ColliderComponent;

/// <summary>
/// Unity風の衝突判定システム（F9Engine エンジン機能）
/// - ColliderComponent の自動登録／自動解除（RAII）
/// - LayerId マトリクス＆優先度によるゲーム非依存のフィルタリング
/// - Block 押し出し補正と Enter / Stay / Exit イベント発火
/// </summary>
class CollisionSystem : public Singleton<CollisionSystem> {
  friend class Singleton<CollisionSystem>;
  friend struct std::default_delete<CollisionSystem>;

public:
  void Register(ColliderComponent *collider);
  void Unregister(ColliderComponent *collider);
  const std::vector<ColliderComponent *> &GetColliders() const {
    return registeredColliders_;
  }

  void SetLayerResponse(CollisionLayerId a, CollisionLayerId b,
                        CollisionResponseType response);
  CollisionResponseType GetLayerResponse(CollisionLayerId a,
                                         CollisionLayerId b) const;
  void ClearLayerMatrix();

  void SetLayerPriority(CollisionLayerId layer, int priority);
  int GetLayerPriority(CollisionLayerId layer) const;

  void SetBroadPhaseMaxDistanceSq(float distSq) {
    broadPhaseMaxDistanceSq_ = distSq;
  }

  /// <summary>
  /// 自動登録されている全コライダーの衝突判定を1ステップ進める
  /// </summary>
  void Step();

  /// <summary>
  /// 明示的に渡されたコライダーリストに対して衝突判定を実行する（互換API）
  /// </summary>
  void CheckAllCollisions(const std::vector<ColliderComponent *> &colliders);

protected:
  CollisionSystem() = default;
  ~CollisionSystem() override = default;

private:
  using ColliderPair = std::pair<ColliderComponent *, ColliderComponent *>;

  static ColliderPair MakeOrderedPair(ColliderComponent *a,
                                      ColliderComponent *b);
  bool ShouldCheckCollision(CollisionLayerId a, CollisionLayerId b) const;
  void CheckPair(ColliderComponent *a, ColliderComponent *b,
                 std::set<ColliderPair> &currentPairs);

  std::vector<ColliderComponent *> registeredColliders_;
  std::map<std::pair<CollisionLayerId, CollisionLayerId>, CollisionResponseType>
      responseMatrix_;
  std::unordered_map<CollisionLayerId, int> priorityTable_;

  std::set<ColliderPair> prevPairs_;
  float broadPhaseMaxDistanceSq_ = 2500.0f;
};

} // namespace F9Engine
