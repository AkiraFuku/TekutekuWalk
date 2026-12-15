#pragma once
#include "Vector3.h"
#include "Object3d.h"
#include <memory>
#include "GameObject.h"

using namespace F9Engine;
class RailMover;
class RailPath;
class Enemy;
namespace F9Engine { class Camera; }
namespace F9Engine { class Scene; }
/// <summary>
/// プレイヤーが射出する弾の基底クラス
/// </summary>
class Projectile : public GameObject {
public:
    enum class ProjectileOwner {
        Unknown,
        Player,
        Enemy
    };
    // Projectile.h 辺りに追加
    struct ProjectileSpawnParam {
        Vector2 position;  // 生成位置 (RailProgress t, WorldY)
        Vector2 direction; // 飛んでいく方向ベクトル
        float speed;       // 弾の速さ

        // 砲台弾などの個別カスタマイズ用（false の場合はグローバル設定 sConfig を使用）
        bool useCustomParams = false;
        std::string modelPath = "";
        Vector3 scale = { 0.32f, 0.32f, 0.32f };
        float radius = 0.32f;
        int lifeTimer = 180;
        float gravity = 0.0f;
        float drag = 1.0f;
        Vector4 color = { 1.0f, 0.32f, 0.1f, 1.0f };

        // 3Dフリー移動・誘導ミサイル用（レール外の敵にも対応）
        bool useFree3DMove = false;
        Vector3 worldStartPos = { 0.0f, 0.0f, 0.0f };
        Vector3 initialDirection3D = { 0.0f, 0.0f, 1.0f };
        float speed3D = 0.0f;
        bool isHoming = false;
        Enemy* homingTarget = nullptr;
        float homingTurnRate = 0.14f;
        float homingAccel = 0.0f;
        float homingMaxSpeed = 0.0f;

        // 威力・演出カスタマイズ用
        int damage = 1;
        int damagePopup = 25;
        bool isRocketPunch = false;
    };

    struct ProjectileConfig {
        std::string modelPath = "playerCursor.obj";
        Vector3 scale = { 0.16f, 0.16f, 0.55f }; // 細長い曳光弾（トレーサー）形状
        float radius = 0.20f;                    // 実弾サイズの当たり判定半径
        int lifeTimer = 28;                      // 有効射程寿命（約0.47秒 ≒ 15m）
        float gravity = -0.012f;                 // 実弾の重力落下（Bullet Drop）
        float drag = 0.985f;                     // 空気抵抗による速度減衰率
    };

    static void LoadGlobalConfig(const std::string& filePath = "resources/config/game_objects.json");
    static void SaveGlobalConfig(const std::string& filePath = "resources/config/game_objects.json");
    static ProjectileConfig& GetGlobalConfig() { return sConfig; }

    Projectile();
    virtual ~Projectile();
    // コリジョン
    Vector3 GetWorldPosition() const override;
    float GetRadius() const {
        return radius_;
    }
    void OnCollision(GameObject* other) override;
    CollisionCategory GetCategory() const override;

    // 初期化: 走行するレール、開始地点(t)、速度(正なら終点方向、負なら始点方向)
    virtual void Initialize(const RailPath* path, const ProjectileSpawnParam& param, ProjectileOwner owner);
    virtual void Update();
    virtual void Draw();

    bool IsDead() const {
        return isDead_;
    }

    void SetCamera(Camera* camera) {
        camera_ = camera;
        if (object_) {
            object_->SetCamera(camera);
        }
    }
    void SetScene(Scene* scene) { scene_ = scene; }
    void SetTimeScale(float timeScale) { timeScale_ = timeScale; }
    ProjectileOwner GetOwner() const { return owner_; }
    const RailMover* GetRailMover() const { return railMover_.get(); }
    int GetDamage() const { return damage_; }
    int GetDamagePopupValue() const { return damagePopup_; }
    bool IsRocketPunch() const { return isRocketPunch_; }
    bool IsFree3DMove() const { return useFree3DMove_; }
protected:
    std::unique_ptr<RailMover> railMover_;
    std::unique_ptr<Object3d> object_;
    Camera* camera_ = nullptr;
    float worldY_ = 0.0f; // 追加：弾の高度を保持
    float velocityY_ = 0.0f;  // 追加：Y方向の移動速度
    float speed_ = 0.0f;
    float radius_ = 0.20f;
    Vector3 baseScale_ = { 0.16f, 0.16f, 0.55f };
    float gravity_ = -0.012f;
    float drag_ = 0.985f;
    bool isDead_ = false;
    int lifeTimer_ = 28; // 有効射程寿命
    float timeScale_ = 1.0f;
    float lifeAccum_ = 0.0f;
    Scene* scene_ = nullptr;

    // 3Dフリー移動・誘導ミサイル用状態
    bool useFree3DMove_ = false;
    Vector3 worldPos_ = { 0.0f, 0.0f, 0.0f };
    Vector3 velocity3D_ = { 0.0f, 0.0f, 0.0f };
    bool isHoming_ = false;
    Enemy* homingTarget_ = nullptr;
    float homingTurnRate_ = 0.14f;
    float homingAccel_ = 0.0f;
    float homingMaxSpeed_ = 0.0f;

    // 威力・演出フラグ
    int damage_ = 1;
    int damagePopup_ = 25;
    bool isRocketPunch_ = false;

    // 地形・壁との衝突判定
    bool CheckMapCollision(const Vector3& prevPos, const Vector3& finalPos);

    static void ImGuiDrawDebugInfo();

private:
    ProjectileOwner owner_ = ProjectileOwner::Unknown; // 持ち主を保持
    static inline ProjectileConfig sConfig;
};
