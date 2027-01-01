#pragma once
#include <memory>
#include <string>
#include <unordered_map>
#include "Transform.h"
#include "Object3d.h"
#include "EnemyAnimator.h"
#include "BehaviorState.h"
#include "GameObject.h"
#include "Gauge.h"
#include "Scene.h"

using namespace F9Engine;

/// <summary>
/// エネミーの設定パラメータ・アセットパスを保持するデータ構造体
/// </summary>
struct EnemyConfig {
    struct Paths {
        std::string modelDir = "resources/models/enemy";
        std::string modelFile = "taru.obj";
        std::string texture = "resources/models/enemy/taru.png";
    } paths;

    struct TransformConfig {
        Vector3 scale = { 0.5f, 0.5f, 0.5f };
        Vector3 rotate = { 90.0f, 0.0f, 0.0f };
    } transform;

    struct Movement {
        float moveSpeed = 6.0f;
        float gravity = -50.0f;
        float gravityScale = 1.0f;
        float turnCooldown = 0.5f;
        float heightOffset = 0.5f;
    } movement;

    struct Combat {
        int maxHP = 4;
        float hitInvincibilityDuration = 1.0f;
        float knockbackDuration = 0.6f;
        float knockbackSpeed = 7.0f;
        float knockbackJumpForce = 13.0f;
    } combat;

    struct HitFeedback {
        float meleeHitStop = 0.10f;
        float meleeShakeDuration = 0.09f;
        float meleeShakeIntensity = 3.0f;
        int meleeDamagePopup = 100;
        float rocketPunchHitStop = 0.10f;
        float rocketPunchShakeDuration = 0.10f;
        float rocketPunchShakeIntensity = 3.2f;
        int defaultBulletDamage = 1;
        int defaultBulletPopup = 25;
        float popupOffsetY = 1.2f;
        float bulletKnockbackDuration = 0.10f;
        float bulletKnockbackTilt = -20.0f;
        float deadlyKnockbackTilt = -35.0f;
        float deadlyFlashDuration = 0.48f;
        float hitFlashDuration = 0.24f;
        float flashInterval = 0.04f;
        float deathRollSpeed = 360.0f;
        float knockbackTiltReturnSpeed = 8.0f;
        float knockbackLandEndRatio = 0.70f;
        float stanDuration = 3.0f;
    } hitFeedback;

    struct ColliderConfig {
        float radius = 0.5f;
    } collider;
};

namespace F9Engine { class Camera; }
class RailMover;
class RailPath;
class IEnemyBehavior; // 前方宣言
class IEnemyState; // 前方宣言
class Player; // Enemy.h の場合
class Robot; // Enemy.h の場合
enum class PlayerDisposableWeaponType;
namespace F9Engine { class ParticleEmitter; } // Enemy.h の場合

class Enemy : public GameObject
{
public:

    enum class EnemyType
    {
        Normal,
        Bound,
        Chase,
        Hover,
        Shield,
        Cannon,
        Melee,
    };


    Enemy();
    virtual ~Enemy();
    //コリジョン

    float GetRadius() const {
        return radius_;
    }
    virtual void OnCollision(GameObject* other) override; // Enemy側
    virtual void OnCollideWithPlayer(Player* player);     // プレイヤーと通常接触（体当たり）した際のコールバック
    virtual bool GetWeaponDropInfo(PlayerDisposableWeaponType& outType, int& outAmmo) const {
        (void)outType;
        (void)outAmmo;
        return false;
    }
    Vector3 GetWorldPosition() const override {
        return object_->GetTranslate();
    }
    virtual Vector3 GetCameraFocusPosition() const {
        return GetWorldPosition();
    }
    void AddPosition(const Vector3& delta) override {
        if (object_) {
            object_->SetTranslate(object_->GetTranslate() + delta);
        }
    }
    CollisionCategory GetCategory() const override {
        return CollisionCategory::kEnemy;
    }


    virtual void Initialize();
    virtual void Update();
    virtual void UpdateTransform();
    virtual void Draw();

    void SetCamera(Camera* camera) {
        camera_ = camera;
        if (object_) {
            object_->SetCamera(camera);
        }
    }

    Object3d* GetObject3d() const { return object_.get(); }
    /// <summary>
    /// 移動や物理計算を行わず、最新のカメラ情報に合わせてWVP行列のみを再転送する
    /// </summary>
    virtual void UpdateMatrix() {
        if (object_) {
            object_->Update();
        }
    }

    void SetPosition(const Vector3& position) {
        if (object_) {
            object_->SetTranslate(position);
        }
    }

    void SetTransform(const EulerTransform& transform) {
        if (object_) {
            object_->SetScale(transform.scale);
            object_->SetRotate(transform.rotate);
            object_->SetTranslate(transform.translate);
        }
    }

    EulerTransform GetTransform() const {
        if (object_) {
            return { object_->GetScale(), object_->GetRotate(), object_->GetTranslate() };
        }
        return {};
    }
    void SetRailPosition(const Vector2& position);


    void SetRail(RailPath* rail);
    void Move(float ratio); // 進行させるメソッド

    // 行動（Behavior）を切り替えるメソッド
    void ChangeBehavior(std::unique_ptr<IEnemyBehavior> newBehavior);

    // 状態（State）を切り替えるメソッド
    void ChangeState(std::unique_ptr<IEnemyState> newState);

    // プレイヤーと同様に、IsGround() などの判定があると Behavior 側で便利です
    bool IsGround() const {
        return isGrounded_;
    }

    void SetMoveSpeed(float speed) {
        moveSpeed_ = speed;
    }
    float GetMoveSpeed() const {
        return moveSpeed_;
    }

    //レイキャスト判定処理
    void RayCastUpdate()override;
    void UpdateGravity(); // 重力の更新処理
    void ResolveStagePenetration(); // ステージ三角形へのめり込みを自動で押し出して修正
    // enemy状態取得
    IEnemyState* GetState() const {
        return stateHolder_.Get();
    }
    // enemy行動ビヘイビア取得
    IEnemyBehavior* GetBehavior() const {
        return behaviorHolder_.Get();
    };
    //状態名称取得
    const char* GetStateName() const;
    // 行動ビヘイビアの名称取得
    const char* GetBehaviorName() const;
    // 敵が死んでいるかどうかを判定
    bool IsDead() const;
    virtual bool IsLockable() const { return true; }
    virtual float GetLockOnScoreMultiplier() const { return 1.0f; }
    virtual bool CanDamagePlayer() const;
    virtual void ApplyProperties(const std::unordered_map<std::string, std::string>& properties);
    bool IsTutorialDummy() const { return isTutorialDummy_; }
    void SetTutorialDummy(bool dummy) { isTutorialDummy_ = dummy; }
    bool IsStationary() const { return isStationary_; }
    void SetStationary(bool stationary) { isStationary_ = stationary; }
    bool IsKnockback() const { return isKnockback_; }
    void TakeDamage(float knockbackDirection = -1.0f, bool isDeadly = true);
    void TakeBulletDamage(float knockbackDirection = -1.0f, int damage = 1, int popupValue = 25);
    void HandleKnockback();

    // ロボットを設定するメソッド（外部または派生クラスのInitializeで呼ぶ）
    void SetRobot(std::unique_ptr<Robot> robot);
    Robot* GetRobot() const {
        return robot_.get();
    }

    void SetScene(Scene* scene) {
        scene_ = scene;
    }
    Scene* GetScene() const {
        if (scene_)
        {
            return scene_;
        }
        return nullptr;
    }

    // 外部（GameSceneのUpdate等）から毎フレームのdeltaTimeを受け取るためのセッター
    void SetDeltaTime(float deltaTime) {
        deltaTime_ = deltaTime;
    }

    void SetVelocity(Vector3 velocity) {
        velocity_ = velocity;
        if (velocity_.y > 0.0f) {
            isGrounded_ = false;
        }
    }
    void AddVelocity(Vector3 velocity) {

        velocity_ += velocity;
    }
    Vector3 GetVelocity() const {
        return velocity_;
    }

    //重力の落下スケール
    void SetGravityScale(float Scale = 1.0f) {

        gravityScale_ = Scale;
    };
    float GetCurrentDistance() const;
    const RailMover* GetRailMover() const;
    float GetDeltaTime() const {
        return deltaTime_;
    }

    float GetGroundY() const {

        return rayHitParam_.groundY;
    }

    float GetMoveDirection() const { return moveDirection_; }
    void SetMoveDirection(float dir) { moveDirection_ = (dir >= 0.0f) ? 1.0f : -1.0f; }
    void Turn() { moveDirection_ *= -1.0f; turnCooldownTimer_ = config_.movement.turnCooldown; }
    bool IsWallHit() const { return isWallHit_; }

    // JSON設定の読み込み・保存・コライダー適用
    void LoadConfig(const std::string& filePath = "resources/config/enemy.json");
    void SaveConfig(const std::string& filePath = "resources/config/enemy.json");
    void ApplyColliderConfig();
    const EnemyConfig& GetConfig() const { return config_; }
    EnemyConfig& GetConfig() { return config_; }
    void ImGuiDrawDebugInfo();

    // --- 必要なアクセサのみに整理 ---
    void SetTexture(const std::string& texturePath) { if (object_) { object_->SetTexture(texturePath); } }
    RailMover* GetRailMover() { return railMover_.get(); }
    Camera* GetCamera() const { return camera_; }
    float GetGravityScale() const { return gravityScale_; }
    bool IsDamaged() const { return isDamaged_; }
    bool IsDeathFinished() const { return isDeathFinished_; }
    void DespawnByFall();
    void SetRadius(float radius) { 
        radius_ = radius; 
        config_.collider.radius = radius;
    }
    EnemyType GetEnemyType() const { return enemyType_; }
    void SetEnemyType(EnemyType type) { enemyType_ = type; }
    const Vector3& GetInitialRotationOffset() const { return initialRotationOffset_; }
    void SetInitialRotationOffset(const Vector3& offset) { initialRotationOffset_ = offset; }

protected:
    void UpdatePhysics(); // 重力やレール座標の合成処理
    void UpdateFootAnimation(); // 足サブパーツアニメーション更新（コンピュートシェーダー駆動）
    virtual bool IsHoverAnimation() const { return false; }
    void PlayHitEffect(); // パーティクルを発生させるヘルパー関数
    void PlayDamagedEffect(float knockbackDirection); // 被弾シリンダーエフェクト発生

private:
    float deltaTime_ = DXCommon::kDeltaTime; // フレームレートに合わせたデルタタイム

    EnemyConfig config_;

    float moveDirection_ = 1.0f;             // 進行方向 (1.0f: 順方向, -1.0f: 逆方向)
    float turnCooldownTimer_ = 0.0f;         // 連続反転防止タイマー
    bool isWallHit_ = false;                 // 前方壁衝突フラグ
    float wallRayDistance_ = FLT_MAX;        // 前方壁までの距離

    std::unique_ptr<Object3d> object_;
    std::unique_ptr<RailMover> railMover_; // unique_ptrに変更
    Camera* camera_ = nullptr;

    float moveSpeed_ = 6.0f;
    StateHolder<Enemy, IEnemyBehavior> behaviorHolder_; // 現在の行動状態
    StateHolder<Enemy, IEnemyState> stateHolder_;       // 現在の状態

    // 物理・移動関連の変数（Playerを参考に）
    bool isGrounded_ = true;
    float worldY_ = 0.0f;
    Vector3 velocity_ = { 0.0f, 0.0f, 0.0f };
    float gravityScale_ = 1.0f; // 重力のスケール

    bool isDamaged_ = false;              // クールダウン中かどうかのフラグ
    float hitInvincibilityTimer_ = 0.0f;     // クールダウンタイマー
    Gauge<int32_t> hitPoints_{4};            // 敵の耐久値（マシンガン4発分）
    float damageFlashTimer_ = 0.0f;          // 被弾時の赤点滅タイマー

    // ノックバック・放物線・のけぞり演出用変数
    bool isKnockback_ = false;
    float knockbackTimer_ = 0.0f;
    float knockbackDirection_ = -1.0f;       // レール上の移動向き（1.0f: 前進, -1.0f: 後退）
    float knockbackTilt_ = 0.0f;             // 後ろへののけぞり角度（度数法）
    float knockbackRoll_ = 0.0f;             // 撃破時の回転角度
    bool isDeathFinished_ = false;           // やられ演出完了フラグ
    bool hasDroppedWeapon_ = false;          // 使い捨て武器ドロップ済みフラグ
    bool isTutorialDummy_ = false;           // チュートリアル用無敵リアクションダミーフラグ
    bool isStationary_ = false;              // 自発移動停止フラグ（チュートリアル敵用）
    // 基底クラスで保持するように変更
    std::unique_ptr<Robot> robot_ = nullptr;

    // パーティクルエミッタの保持
    std::unique_ptr<ParticleEmitter> hitParticle_;

    //enemyの当たり判定
    float radius_ = 1.0f; // 当たり判定の半径

    Scene* scene_ = nullptr; // Enemyが所属するシーンへのポインタ

    // 地面レイキャスト判定パラメータ（GameObject.h の共通定義を使用）
    GroundRayParam rayHitParam_;
    EnemyType enemyType_ = EnemyType::Normal;
    Vector3 initialRotationOffset_ = { 0.0f, 0.0f, 0.0f };

    EnemyAnimator animator_;
    bool movedThisFrame_ = false;
};