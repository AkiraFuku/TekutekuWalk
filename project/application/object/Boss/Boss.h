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
    float stunDuration = 8.0f;     // スタン継続時間（予備）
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

    void LoadConfig(const std::string& filePath = "resources/config/boss.json");
    void SaveConfig(const std::string& filePath = "resources/config/boss.json");
    void ImGuiDrawDebugInfo();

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
    bool IsBodyApproachingRail() const { return approachRatio_ > 0.05f || IsAnyHandStunned(); }
    bool IsAngleInsideApproachZone(const F9Engine::Vector3& worldPos) const;
    bool IsDefeating() const { return isDefeating_; }
    bool IsInDefeatPreDelay() const { return isDefeating_ && (defeatTimer_ < defeatPreDelay_); }
    bool IsDefeatFinished() const { return isDefeatFinished_; }
    int GetHP() const { return hp_; }
    int GetMaxHP() const { return maxHP_; }

    /// 資料撮影用：PBD布カバーの開閉を強制オーバーライド
    void SetClothCoverOverride(bool enabled, bool open);
    bool IsClothCoverOverrideEnabled() const { return clothCoverOverrideEnabled_; }
    bool IsClothCoverOverrideOpen() const { return clothCoverOverrideOpen_; }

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

    void EnterBattlePhase(BattlePhase nextPhase);
    void StartDefeatSequence();
    void UpdateDefeatSequence(float dt);
    void ClearAllMinions();
    float ResolveNonOverlappingApproachYaw(float desiredYaw) const;
    F9Engine::Vector4 GetCurrentPhaseBodyColor(bool isExposed) const;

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

    // 向き・接近演出・弱点・布カバーの配置オフセット
    float currentYaw_ = 0.0f;
    float approachYaw_ = 0.0f;
    float turnSpeed_ = 3.5f;
    float railRadius_ = 16.0f;
    float weakOffsetDist_ = 3.1f;
    float weakRadius_ = 1.35f;
    float approachRatio_ = 0.0f;     // 0.0: 中央待機 / 1.0: レール上へ弱点突き出し完了
    float approachSpeed_ = 0.60f;    // 前進スピード (約1.6秒かけてゆっくり接近)
    float retreatSpeed_ = 1.15f;     // 後退スピード
    float approachOffsetDist_ = 4.5f; // プレイヤーから円周上で少し離れた位置に出る距離 (m)
    float railBodyY_ = 1.85f;        // 接近時の本体高さ（身を乗り出す）
    float railWeakY_ = 1.25f;        // 接近時の弱点高さ（近接攻撃が届く高さ）
    bool wasExposed_ = false;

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
    float phaseTransitionTimer_ = 0.0f;
    std::vector<PendingMinionSpawn> pendingSpawns_;
    mutable size_t spawnPoolCursor_ = 0;

    // HP・撃破演出制御
    int maxHP_ = 3;
    int hp_ = 3;
    bool isDefeating_ = false;
    bool isDefeatFinished_ = false;
    float defeatTimer_ = 0.0f;
    float defeatPreDelay_ = 0.65f;   // 撃破ヒット時のシェイクが収まるまでの静かな「間（タメ）」
    float defeatDuration_ = 2.2f;    // タメ終了後の連続爆発＆消滅演出時間
    float defeatExplosionTimer_ = 0.0f;
    int defeatExplosionCount_ = 0;
    F9Engine::Vector3 defeatStartPos_ = { 0.0f, 3.2f, 0.0f };

    // 資料撮影用：布カバー強制開閉オーバーライド
    bool clothCoverOverrideEnabled_ = false;
    bool clothCoverOverrideOpen_ = false;
};
