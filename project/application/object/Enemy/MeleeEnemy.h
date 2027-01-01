#pragma once
#include "Enemy.h"
#include "EnemyBehavior.h"
#include <memory>
#include <string>

using namespace F9Engine;

class Player;

class MeleeEnemy : public Enemy {
public:
    struct MeleeConfig {
        std::string texture = "resources/models/enemy/taru3.png";
        float patrolSpeed = 2.2f;           // 巡回時の移動速度 (m/s)
        float ledgeCheckForward = 0.65f;    // 崖検知の前方チェック距離 (m)
        float ledgeDropThreshold = 0.8f;    // この深さ以上落ちるなら崖とみなして反転 (m)
        float detectRadius = 4.5f;          // プレイヤー検知・ため開始距離 (m)
        float telegraphDuration = 0.65f;    // パンチ前のため時間 (秒)
        float attackDuration = 0.25f;       // パンチ攻撃の持続時間 (秒)
        float recoveryDuration = 0.50f;     // 攻撃後の硬直（隙）時間 (秒)
        float attackCooldown = 1.50f;       // 次の攻撃までのクールダウン (秒)
        float initialCooldown = 0.50f;      // 初期攻撃クールダウン (秒)
        float ledgeTurnCooldown = 0.25f;    // 崖反転後の連続反転防止 (秒)
        float lungeSpeed = 7.5f;            // パンチ時の前方踏み込み初速 (m/s)
        float punchReach = 1.45f;           // パンチ時の握りこぶし最大突き出し距離 (m)
        float attackHitOffset = 1.25f;      // 近接攻撃判定の前方オフセット (m)
        float attackHitHeightOffset = 0.35f;// 近接攻撃判定の高さオフセット (m)
        float attackHitRadius = 0.85f;      // 近接攻撃判定の半径 (m)
        float shakePosAmplitude = 0.09f;    // ため時の揺れ幅
        float shakeFrequency = 50.0f;       // ため時の揺れ周波数
    };

    static void LoadGlobalConfig(const std::string& filePath = "resources/config/enemy_types.json");
    static void SaveGlobalConfig(const std::string& filePath = "resources/config/enemy_types.json");
    static MeleeConfig& GetGlobalConfig() { return sConfig; }

    MeleeEnemy();
    ~MeleeEnemy() override;

    void Initialize() override;
    void Update() override;
    void UpdateMatrix() override;
    void Draw() override;

private:
    void InitializeFistParts();
    void UpdateFistParts();

    std::unique_ptr<Object3d> fistArm_;     // 腕・手首
    std::unique_ptr<Object3d> fistCore_;    // 握りこぶし本体
    std::unique_ptr<Object3d> fistKnuckle_; // ナックル（指関節・ため＆攻撃時に発光）
    std::unique_ptr<Object3d> fistThumb_;   // 折り畳んだ親指

    static inline MeleeConfig sConfig;
};

class EnemyBehaviorMelee : public IEnemyBehavior {
public:
    enum class MeleePhase {
        Patrol,    // 左右巡回（崖・壁で反転）
        Telegraph, // プレイヤー接近時のため行動（こぶしを引いて予兆）
        Attack,    // 握りこぶしを前方へ突き出す近接パンチ攻撃
        Recovery   // 攻撃後の硬直（隙）
    };

    EnemyBehaviorMelee() = default;
    ~EnemyBehaviorMelee() override = default;

    void Initialize(Enemy* enemy) override;
    void Update(Enemy* enemy) override;
    void Finalize(Enemy* enemy) override;

    const char* GetName() const override { return "Melee"; }

    MeleePhase GetPhase() const { return phase_; }
    const Vector3& GetVisualPosOffset() const { return visualPosOffset_; }
    const Vector3& GetVisualScaleFactor() const { return visualScaleFactor_; }
    float GetFistForwardOffset() const { return fistForwardOffset_; }
    float GetFistScaleFactor() const { return fistScaleFactor_; }
    const Vector4& GetKnuckleColor() const { return knuckleColor_; }

private:
    bool IsLedgeAhead(Enemy* enemy) const;
    void FaceToPlayer(Enemy* enemy, Player* player);
    void CheckMeleeHit(Enemy* enemy, Player* player);

    MeleePhase phase_ = MeleePhase::Patrol;
    float phaseTimer_ = 0.0f;
    float cooldownTimer_ = 0.5f;
    float ledgeTurnCooldown_ = 0.0f;
    float shakeTime_ = 0.0f;
    bool hasHitPlayerThisAttack_ = false;

    Vector3 visualPosOffset_ = { 0.0f, 0.0f, 0.0f };
    Vector3 visualScaleFactor_ = { 1.0f, 1.0f, 1.0f };
    float fistForwardOffset_ = 0.25f;
    float fistScaleFactor_ = 1.0f;
    Vector4 knuckleColor_ = { 0.78f, 0.24f, 0.18f, 1.0f };
};
