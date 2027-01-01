#pragma once
#include "Enemy.h"
#include "EnemyBehavior.h"
#include <memory>
#include <string>

using namespace F9Engine;

class Player;

class CannonEnemy : public Enemy {
public:
    struct CannonConfig {
        std::string texture = "resources/models/enemy/taru3.png";
        float patrolSpeed = 2.0f;           // 左右移動速度 (m/s)
        float ledgeCheckForward = 0.65f;    // 崖検知の前方チェック距離 (m)
        float ledgeDropThreshold = 0.8f;    // この深さ以上落ちるなら崖とみなして反転 (m)
        float detectRadius = 14.0f;         // プレイヤー検知・射撃距離 (m)
        float telegraphDuration = 0.6f;     // 発射前の予兆時間 (秒)
        float recoilDuration = 0.35f;       // 発射後の反動硬直時間 (秒)
        float fireCooldown = 2.2f;          // 次の発射までのクールダウン (秒)
        float initialCooldown = 0.8f;       // 初期射撃クールダウン (秒)
        float ledgeTurnCooldown = 0.25f;    // 崖反転後の連続反転防止 (秒)
        float bulletSpeed = 0.24f;          // 弾の速度（レール移動量/frame）
        float muzzleOffset = 0.85f;         // 砲口の前方オフセット (m)
        float muzzleHeightOffset = 0.62f;   // 砲身の高さオフセット (m)
        float bulletRadius = 0.30f;         // 敵弾の当たり判定半径
        int bulletLifeTimer = 180;          // 敵弾の寿命（フレーム）
        float shakePosAmplitude = 0.08f;    // 予兆時の揺れ幅
        float shakeFrequency = 48.0f;       // 予兆時の揺れ周波数
        int dropAmmo = 1;                   // 撃破時ドロップ弾数
    };

    static void LoadGlobalConfig(const std::string& filePath = "resources/config/enemy_types.json");
    static void SaveGlobalConfig(const std::string& filePath = "resources/config/enemy_types.json");
    static CannonConfig& GetGlobalConfig() { return sConfig; }

    CannonEnemy();
    ~CannonEnemy() override;

    void Initialize() override;
    void Update() override;
    void UpdateMatrix() override;
    void Draw() override;
    bool GetWeaponDropInfo(PlayerDisposableWeaponType& outType, int& outAmmo) const override;

private:
    void InitializeTurretParts();
    void UpdateTurretParts();

    std::unique_ptr<Object3d> turretMount_;  // 樽の上に乗る台座
    std::unique_ptr<Object3d> turretBarrel_; // 水平に突き出す砲身
    std::unique_ptr<Object3d> turretMuzzle_; // 砲口リング（予兆時に発光）

    static inline CannonConfig sConfig;
};

class EnemyBehaviorCannon : public IEnemyBehavior {
public:
    enum class CannonPhase {
        Patrol,    // 左右移動（段差・壁で反転）
        Telegraph, // プレイヤー方向を向いて発射予兆
        Recoil     // 発射後の反動硬直
    };

    EnemyBehaviorCannon() = default;
    ~EnemyBehaviorCannon() override = default;

    void Initialize(Enemy* enemy) override;
    void Update(Enemy* enemy) override;
    void Finalize(Enemy* enemy) override;

    const char* GetName() const override { return "Cannon"; }

    CannonPhase GetPhase() const { return phase_; }
    const Vector3& GetVisualPosOffset() const { return visualPosOffset_; }
    const Vector3& GetVisualScaleFactor() const { return visualScaleFactor_; }
    float GetBarrelRecoilOffset() const { return barrelRecoilOffset_; }
    const Vector4& GetMuzzleColor() const { return muzzleColor_; }

private:
    bool IsLedgeAhead(Enemy* enemy) const;
    void FaceToPlayer(Enemy* enemy, Player* player);
    void FireHorizontalBullet(Enemy* enemy);

    CannonPhase phase_ = CannonPhase::Patrol;
    float phaseTimer_ = 0.0f;
    float cooldownTimer_ = 0.8f;
    float ledgeTurnCooldown_ = 0.0f;
    float shakeTime_ = 0.0f;

    Vector3 visualPosOffset_ = { 0.0f, 0.0f, 0.0f };
    Vector3 visualScaleFactor_ = { 1.0f, 1.0f, 1.0f };
    float barrelRecoilOffset_ = 0.0f;
    Vector4 muzzleColor_ = { 0.18f, 0.18f, 0.22f, 1.0f };
};
