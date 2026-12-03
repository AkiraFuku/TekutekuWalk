#pragma once
#include "Vector3.h"
#include "Object3d.h"
#include <memory>
#include "GameObject.h"
class RailMover;
class RailPath;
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
        F9Engine::Vector2 position;  // 生成位置 (RailProgress t, WorldY)
        F9Engine::Vector2 direction; // 飛んでいく方向ベクトル
        float speed;       // 弾の速さ
    };

    struct ProjectileConfig {
        std::string modelPath = "playerCursor.obj";
        F9Engine::Vector3 scale = { 0.16f, 0.16f, 0.55f }; // 細長い曳光弾（トレーサー）形状
        float radius = 0.20f;                    // 実弾サイズの当たり判定半径
        int lifeTimer = 28;                      // 有効射程寿命（約0.47秒 ≒ 15m）
        float gravity = -0.012f;                 // 実弾の重力落下（Bullet Drop）
        float drag = 0.985f;                     // 空気抵抗による速度減衰率
    };

    static void LoadGlobalConfig(const std::string& filePath = "resources/config/game_objects.json");
    static void SaveGlobalConfig(const std::string& filePath = "resources/config/game_objects.json");
    static ProjectileConfig& GetGlobalConfig() { return s_config; }

    Projectile();
    virtual ~Projectile();
    // コリジョン
    F9Engine::Vector3 GetWorldPosition() const override;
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

    void SetCamera(F9Engine::Camera* camera) {
        camera_ = camera;
        if (object_) {
            object_->SetCamera(camera);
        }
    }
    void SetScene(F9Engine::Scene* scene) { scene_ = scene; }
    ProjectileOwner GetOwner() const { return owner_; }
    const RailMover* GetRailMover() const { return railMover_.get(); }
protected:
    std::unique_ptr<RailMover> railMover_;
    std::unique_ptr<F9Engine::Object3d> object_;
    F9Engine::Camera* camera_ = nullptr;
    float worldY_ = 0.0f; // 追加：弾の高度を保持
    float velocityY_ = 0.0f;  // 追加：Y方向の移動速度
    float speed_ = 0.0f;
    float radius_ = 0.20f;
    bool isDead_ = false;
    int lifeTimer_ = 28; // 有効射程寿命
    F9Engine::Scene* scene_ = nullptr;

    // 地形・壁との衝突判定
    bool CheckMapCollision(const F9Engine::Vector3& prevPos, const F9Engine::Vector3& finalPos);

    static void ImGuiDrawDebugInfo();

private:
    ProjectileOwner owner_ = ProjectileOwner::Unknown; // 持ち主を保持
    static inline ProjectileConfig s_config;
};
