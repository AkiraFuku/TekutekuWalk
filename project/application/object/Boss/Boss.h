#pragma once
#include "BossClothCover.h"
#include "BossHand.h"
#include "BossWeakPoint.h"
#include "Enemy.h"
#include "GameObject.h"
#include "Object3d.h"
#include "Vector3.h"
#include "Vector4.h"
#include <array>
#include <memory>
#include <vector>

class GameScene;
namespace F9Engine { class Camera; }

/// <summary>
/// ボス戦闘フェーズ（HP 3 -> 2 -> 1）ごとの行動パラメータ
/// </summary>
struct BossPhaseParams {
    float handOrbitSpeed = 4.5f;   // 手の周回速度 (m/s)
    int handStunHP = 4;            // 手をスタンさせるのに必要な耐久値
    float stunDuration = 8.0f;     // スタン継続時間（カバー開放時間）
    float spawnInterval = 6.5f;    // 敵スポーン間隔 (秒)
    int maxMinions = 2;            // 同時存在できる雑魚敵の上限
    std::vector<Enemy::EnemyType> spawnPool; // スポーン候補（Cannonは供給保証あり）
};

/// <summary>
/// ステージ2 円形ステージ中央に配置されるボスの統括・本体クラス
/// </summary>
class Boss : public GameObject {
public:
    enum class BattlePhase {
        Phase1 = 0,
        Phase2 = 1,
        Phase3 = 2
    };

    Boss();
    ~Boss() override;

    void Initialize(GameScene* gameScene, F9Engine::Camera* camera);
    void Update(float deltaTime);
    void UpdateMatrix();
    void Draw();

    void SetCamera(F9Engine::Camera* camera);

    // GameObject インターフェース
    void OnCollision(GameObject* other) override;
    F9Engine::Vector3 GetWorldPosition() const override { return position_; }
    CollisionCategory GetCategory() const override { return CollisionCategory::kCollisionObject; }

    // ─── パーツからの通知・問い合わせ ───
    bool CanSpawnMoreMinions() const;
    void RequestMinionSpawn(float railT, float worldY);
    void OnHandStunned(BossHand::HandSide side);
    void OnHandRecovered(BossHand::HandSide side);
    void OnWeakPointHit(int damage);

    // 状態・パーツ参照
    BossHand* GetLeftHand() const { return leftHand_; }
    BossHand* GetRightHand() const { return rightHand_; }
    BossWeakPoint* GetWeakPoint() const { return weakPoint_; }
    BattlePhase GetBattlePhase() const { return battlePhase_; }
    bool IsAnyHandStunned() const;
    bool IsDefeatFinished() const { return isDefeatFinished_; }
    int GetHP() const { return hp_; }
    int GetMaxHP() const { return maxHP_; }

private:
    struct PendingMinionSpawn {
        float railT = 0.0f;
        float worldY = 0.95f;
    };

    void InitPhaseTable();
    BossHand* SpawnHand(BossHand::HandSide side, float railRatio);
    BossWeakPoint* SpawnWeakPoint();
    void ProcessPendingMinionSpawns();
    int CountAliveMinions(int* outCannonCount = nullptr) const;
    Enemy::EnemyType ChooseNextMinionType() const;

    GameScene* gameScene_ = nullptr;
    F9Engine::Camera* camera_ = nullptr;

    std::unique_ptr<F9Engine::Object3d> bodyObject_;
    std::unique_ptr<BossClothCover> clothCover_;
    F9Engine::Vector3 centerPosition_ = { 0.0f, 3.2f, 0.0f };
    F9Engine::Vector3 position_ = { 0.0f, 3.2f, 0.0f };
    F9Engine::Vector3 bodyScale_ = { 3.2f, 3.6f, 3.2f };
    F9Engine::Vector4 bodyColor_ = { 0.42f, 0.18f, 0.52f, 1.0f };
    F9Engine::Vector4 exposedBodyColor_ = { 0.78f, 0.26f, 0.36f, 1.0f };
    float bodyRadius_ = 3.2f;

    // 向き・弱点・布カバーの配置オフセット
    float currentYaw_ = 0.0f;
    float turnSpeed_ = 3.5f;
    float weakOffsetDist_ = 3.1f;
    float weakRadius_ = 1.35f;
    float clothOffsetDist_ = 4.25f;

    // 手の配置設定（1段ジャンプで飛び越え可能なサイズ・高さ）
    float handHeightY_ = 0.95f;
    float handRadius_ = 0.90f;
    float leftHandRailRatio_ = 0.12f;
    float rightHandRailRatio_ = 0.62f; // 180度対向配置

    // GameScene::enemies_ が所有するパーツへの非所有ポインタ
    BossHand* leftHand_ = nullptr;
    BossHand* rightHand_ = nullptr;
    BossWeakPoint* weakPoint_ = nullptr;

    // 戦闘フェーズ・スポーン管理
    std::array<BossPhaseParams, 3> phaseTable_{};
    BattlePhase battlePhase_ = BattlePhase::Phase1;
    std::vector<PendingMinionSpawn> pendingSpawns_;
    mutable size_t spawnPoolCursor_ = 0;

    int maxHP_ = 3;
    int hp_ = 3;
    bool isDefeatFinished_ = false;
};
