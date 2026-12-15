#pragma once
#include "GameObject.h"
#include "Singleton.h"
#include "engine/collision/CollisionSystem.h"
#include <memory>
#include <vector>

class Collider;

/// <summary>
/// ゲーム固有の CollisionCategory と F9Engine::CollisionSystem を接続するマネージャー
/// </summary>
class CollisionManager : public F9Engine::Singleton<CollisionManager> {
  friend class F9Engine::Singleton<CollisionManager>;
  friend struct std::default_delete<CollisionManager>;

public:
  /// <summary>
  /// シーン等から渡されたコライダーリスト全体の衝突チェックを実行（F9Engine::CollisionSystem へ委譲）
  /// </summary>
  void CheckAllCollisions(const std::vector<Collider *> &colliders);

  /// <summary>
  /// 自動登録されている全コライダーの衝突チェックを実行
  /// </summary>
  void StepAllRegistered();

  F9Engine::CollisionResponseType
  GetCollisionResponse(CollisionCategory a, CollisionCategory b) const;

  void SetCollisionResponse(CollisionCategory a, CollisionCategory b,
                            F9Engine::CollisionResponseType response);

protected:
  CollisionManager();
  ~CollisionManager() override = default;

  void InitializeDefaultMatrix();
  void InitializeDefaultPriorities();
};
