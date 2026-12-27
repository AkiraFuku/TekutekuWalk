#pragma once
#include "Enemy.h"
#include "Vector3.h"
#include "Vector4.h"

class Boss;
struct BossPhaseParams;

/// <summary>
/// ボスの右手・左手パーツ（Enemy継承によりロックオン・攻撃判定・被弾リアクションを共有）
/// 円形レール上を周回移動しながら敵をスポーンさせ、攻撃を受けるとスタン状態に遷移する
/// </summary>
class BossHand : public Enemy {
public:
    enum class HandSide {
        Left,
        Right
    };

    enum class HandState {
        Orbiting,   // 円形レール上を周回移動
        Spawning,   // 敵スポーン溜め・生成演出
        Stunned,    // 攻撃でスタン状態（行動不能・カバー開放トリガー）
        Recovering  // スタン終了後の復帰演出
    };

    BossHand();
    ~BossHand() override;

    /// <summary>
    /// ボス手パーツの初期化（レール・初期レール比率・高さ・コライダー半径を設定）
    /// </summary>
    void InitializeHand(Boss* owner, HandSide side, RailPath* rail, float initRailRatio, float heightY, float radius);

    /// <summary>
    /// 戦闘フェーズパラメータの適用（速度・スタン耐久・スポーン間隔など）
    /// </summary>
    void ApplyPhaseParams(const BossPhaseParams& params, bool resetState = false);

    /// <summary>
    /// 外部（ボス本体）から強制的に復帰させる（弱点被弾後のフェーズ移行時など）
    /// </summary>
    void ForceRecover();

    /// <summary>
    /// ボス撃破演出開始・終了時の制御
    /// </summary>
    void SetDefeatedMode(bool defeated);
    void SetVisible(bool visible);

    void Update() override;
    void Draw() override;
    void OnCollision(GameObject* other) override;
    bool IsLockable() const override {
        return !IsDead() && !isDefeatedMode_ &&
               handState_ != HandState::Stunned && handState_ != HandState::Recovering;
    }
    bool CanDamagePlayer() const override {
        return !IsDead() && !isDefeatedMode_ &&
               handState_ != HandState::Stunned && handState_ != HandState::Recovering;
    }

    HandSide GetSide() const { return side_; }
    HandState GetHandState() const { return handState_; }
    Boss* GetOwner() const { return owner_; }
    bool IsStunned() const { return handState_ == HandState::Stunned; }
    int GetHandHP() const { return handHP_; }
    int GetMaxHandHP() const { return maxHandHP_; }

private:
    void UpdatePositionFromOrbit(float yOffset);
    void ApplyHandDamage(int damage, int popupValue);
    void EnterStun();
    void UpdateVisual(float dt);
    void UpdateColliderActive();

    Boss* owner_ = nullptr;
    HandSide side_ = HandSide::Left;
    HandState handState_ = HandState::Orbiting;

    // 周回移動パラメータ
    float orbitDistance_ = 0.0f;
    float orbitSpeed_ = 4.5f;
    float orbitDirection_ = 1.0f;
    float avoidTurnCooldown_ = 0.0f;
    float baseHeightY_ = 0.95f;
    float currentHeightY_ = 0.95f;
    float bobbingTimer_ = 0.0f;

    // スポーン制御
    float spawnInterval_ = 6.0f;
    float spawnTimer_ = 3.0f;
    float spawnAnimTimer_ = 0.0f;
    float spawnAnimDuration_ = 0.55f;
    bool hasSpawnedThisCycle_ = false;

    // スタン・耐久制御
    int maxHandHP_ = 4;
    int handHP_ = 4;
    float stunDuration_ = 8.0f;
    float stunTimer_ = 0.0f;
    float recoverTimer_ = 0.0f;
    float recoverDuration_ = 0.55f;

    // 見た目・フィードバック
    F9Engine::Vector3 currentPosition_ = { 0.0f, 0.95f, 0.0f };
    F9Engine::Vector4 baseColor_ = { 0.90f, 0.30f, 0.25f, 1.0f };
    float hitFlashTimer_ = 0.0f;
    float damageCooldownTimer_ = 0.0f;
    bool isDefeatedMode_ = false;
    bool isVisible_ = true;
};
