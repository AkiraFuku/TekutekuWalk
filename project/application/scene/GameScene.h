#pragma once
#include"MathFunction.h"
#include "DrawFunction.h"
#include "Sprite.h"
#include"Object3D.h"
#include "Audio.h"
#include "Player.h"
#include "Scene.h"
#include <memory>
#include <deque>
#include <functional>
#include "SkyBox.h"
#include "CameraController.h"
#include "Vector2.h"
#include "Projectile.h"
#include "Animation.h"
#include "Enemy.h"
#include "DisposableWeaponDrop.h"
#include "GaidUI.h"
#include "FixedSlot.h"
#include "StageSpawner.h"

using namespace F9Engine;
class StageManager;
class TutorialManager;
namespace F9Engine { class ParticleEmitter; }
class RailPath;
class GoalObject;
class Boss;
class Phase;
class PlayerHPUI;
class ScoreUI;
class PauseMenu;
class GameScene :public Scene
{
public:
    void Initialize()override;
    void Finalize()override;
    void Update()override;
    void Draw()override;

    /// <summary>
    /// フェーズの切り替え条件を満たしているかチェックする
    /// </summary>
    void CheckPhaseTransition();
    /// <summary>
    /// フェーズを変更する
    /// </summary>
    /// <param name="nextPhase"></param>


    //プレイヤーが落下下かの判定
    void CheckPlayerFall();
    // 奈落に落ちた敵をスコア加算なしで消滅させる判定
    void CheckEnemyFall();
    bool IsFallDeathEnabled() const { return isFallDeathEnabled_; }
    void SetFallDeathEnabled(bool enabled) { isFallDeathEnabled_ = enabled; }


    Player* GetPlayer() override {
        return player_.get();
    }
    CameraController* GetCamera() {
        return cameraController_.get();
    }
    void RequestCameraShake(float duration = 0.1f, float power = 1.0f) override;
    RailPath* GetStageRaill();
    const std::vector<std::unique_ptr<Enemy>>& GetEnemies() {
        return enemies_;
    }
    const std::vector<std::unique_ptr<Projectile>>& GetProjectile() {
        return projectiles_;
    }
    const std::vector<std::unique_ptr<DisposableWeaponDrop>>& GetWeaponDrops() const {
        return weaponDrops_;
    }
    const std::vector<Triangle>& GetTriangle() const override;
    GoalObject* GetGoal() {
        return goal_.get();
    }
    Boss* GetBoss() {
        return boss_.get();
    }
    bool IsBossStage() const {
        return isBossStage_;
    }
    ScoreUI* GetScore() {
        return scoreUI_.get();
    }
    PauseMenu* GetPauseMenu() { return pauseMenu_.get(); }
    bool IsDebugFrozen() const { return IsEditorPaused(); }
    bool IsGameTimeStopped() const override;

    // エディター連携オーバーライド
    const char* GetSceneName() const override { return "GameScene"; }
    void DrawDebugView() override;
    void DrawCameraPathGizmo() override;
    bool SaveSceneConfig() override;
    bool LoadSceneConfig() override;
    bool IsUsingDebugCamera() const override { return isDebugCamera_; }
    void SetUsingDebugCamera(bool use) override;
    StageManager* GetStageManager() {
        return stageManager_.get();
    }

    static void SetSelectedStagePath(const std::string& path) { selectedStagePath_ = path; }
    static const std::string& GetSelectedStagePath() { return selectedStagePath_; }

    GameScene();
    ~GameScene() override;

    Enemy* AddEnemy(Vector2 pos, Enemy::EnemyType enemyType = Enemy::EnemyType::Normal, const std::unordered_map<std::string, std::string>& properties = {});
    Enemy* AddCustomEnemy(std::unique_ptr<Enemy> enemy);
    void AddProjectile(const Projectile::ProjectileSpawnParam& param, Projectile::ProjectileOwner owner);
    void SpawnWeaponDrop(const Vector3& worldPos, PlayerDisposableWeaponType type, int ammo = 30);
    void AddTriangles(std::vector<Triangle> triangles);

    Audio::SoundHandle GetBGMSoundHandle() {
        return handle_;

    }

private:


    /// <summary>
    /// クリアフラグが立ったら遷移
    /// </summary>
    void CheckClear();
    //std::unique_ptr<Object3d> object3d;
    std::unique_ptr<Animation> animation_;
    std::unique_ptr<Player> player_;
    std::unique_ptr<RailPath> stageRail_;
    std::unique_ptr<RailPath> cameraRail_;

    std::unique_ptr<GaidUI> gaidUI_;
    std::unique_ptr<CameraController> cameraController_;
    std::vector<std::unique_ptr<Enemy>> enemies_;
    std::unique_ptr<SkyBox> skyBox_;
    std::unique_ptr<CameraController> debugCameraC_;

    bool isDebugCamera_ = false;
    std::unique_ptr<ParticleEmitter>emitter_;

    std::unique_ptr<GoalObject> goal_;
    std::unique_ptr<Boss> boss_;
    bool isBossStage_ = false;

    Vector3 position_ = { 2.0f,0.0f,0.0f };
    Quaternion rotation_ = { 0.0f,0.0f,0.0f,1.0f };

    bool isCleared_ = false;
    bool isDefeated_ = false;
    Audio::SoundHandle handle_ = 0;
    // 投射物リスト
    std::vector<std::unique_ptr<Projectile>> projectiles_;
    // 使い捨て武器ドロップアイテムリスト
    std::vector<std::unique_ptr<DisposableWeaponDrop>> weaponDrops_;
    //シーン内三角形リスト
    std::vector<Triangle>triangles_;

    // テスト用レイキャスト衝突判定メンバ変数
    std::unique_ptr<Object3d> boxObject_;
    bool isBoxHit_ = false;
    Vector3 boxPoint_ = { 0.0f,0.0f,0.0f };
    Vector3 boxHitPoint_ = {};
    float boxHitDistance_ = 0.0f;
    Triangle hitTriangle_ = {};
    Ray debugRay_ = {};

    //テスト用地面
    std::unique_ptr<Object3d> testGround_;
    // 丸影（ドロップシャドウ）プール
    std::vector<std::unique_ptr<Object3d>> shadowObjects_;
    size_t activeShadowCount_ = 0;
    void UpdateDropShadows();

    struct SceneVisualConfig {
        float bgmVolume = 0.25f;
        float loopStageFadeInDuration = 0.5f;
        float defaultEnemySpawnTriggerDistance = 25.0f;

        Vector4 dirLightColor = { 1.0f, 0.98f, 0.92f, 1.0f };
        Vector3 dirLightDirection = { 0.35f, -0.85f, 0.40f };
        float dirLightIntensity = 1.05f;

        float slowMinScale = 0.1f;
        float slowCooldownExtraDuration = 1.0f;
        float slowRadialBlurStrength = 0.025f;

        float shadowFallbackGroundY = -0.5f;
        float shadowGroundSearchToleranceY = 0.35f;
        float shadowMaxHeightDiff = 12.0f;
        float shadowMinScaleFactor = 0.45f;
        float shadowScaleDecayPerMeter = 0.06f;
        float shadowMinAlpha = 0.18f;
        float shadowAlphaDecayPerMeter = 0.08f;
        float shadowGroundOffsetY = 0.03f;
        float shadowRadiusScaleMultiplier = 2.1f;
        float shadowPlayerRadius = 0.55f;
        float shadowEnemyRadius = 0.55f;
        float shadowDropItemRadius = 0.40f;
    };
    SceneVisualConfig sceneConfig_;
    //ステージマネージャー（LevelLoader経由でステージ・敵等を統括）
    std::unique_ptr<StageManager> stageManager_;
    std::unique_ptr<TutorialManager> tutorialManager_;
    bool isTutorialStage_ = false;
    //生存限界・落下死フラグ
    float fallLimit_ = -8.5f;
    bool isFallDeathEnabled_ = true;

    //UI
    std::unique_ptr<PlayerHPUI> playerHPUI_;
    std::unique_ptr<ScoreUI> scoreUI_;
    std::unique_ptr<PauseMenu> pauseMenu_;

    // デバッグ時間停止・コマ送り用
    void Draw3D();
    bool isDebugFrozen_ = false;
    bool isStepFrame_ = false;
    bool isGameTimeUpdatedThisFrame_ = true;

    // ヒットストップ用変数
    bool isHitStop_ = false;
    float stopTimer_ = 0; // 残りヒットストップフレーム数

    // スローモーション（敵よりプレイヤーが早く終了＆発生→終了→間(1秒)→発生サイクル）
    float enemySlowTimer_ = 0.0f;
    float enemySlowScale_ = 1.0f;
    float playerSlowTimer_ = 0.0f;
    float playerSlowScale_ = 1.0f;
    float slowMotionCooldown_ = 0.0f;

    void UpdateHitStop();
    void UpdateSlowMotion();

    // ── エネミースポーン待機（カメラ直前出現・一度で機能停止）──
    struct EnemySpawnTrigger {
        Vector2 railPos = { 0.0f, 0.0f };
        Enemy::EnemyType enemyType = Enemy::EnemyType::Normal;
        float triggerDistance = 25.0f; // 感知距離
        bool hasSpawned = false;       // 一度出現したら機能停止
        std::unordered_map<std::string, std::string> properties;
    };
    // 選択されたステージファイルパス
    static inline std::string selectedStagePath_ = "resources/stages/maps/stage1.json";

    std::vector<EnemySpawnTrigger> enemySpawnTriggers_;
    void UpdateEnemySpawners();

public:
    // ヒットストップを開始する関数
    void TriggerHitStop(float frames = 0.1f) override {
        stopTimer_ = frames;
    }
    bool IsHitStopActive() const {
        return stopTimer_ > 0;
    }

    // スローモーション制御
    void TriggerSlowMotion(float enemyDuration = 0.65f, float enemyScale = 0.32f,
                           float playerDuration = 0.30f, float playerScale = 0.55f);
    bool IsSlowMotionActive() const { return enemySlowTimer_ > 0.0f; }
    bool IsSlowMotionCooldownActive() const { return slowMotionCooldown_ > 0.0f; }
    float GetEnemySlowScale() const { return (enemySlowTimer_ > 0.0f) ? enemySlowScale_ : 1.0f; }
    float GetPlayerSlowScale() const { return (playerSlowTimer_ > 0.0f) ? playerSlowScale_ : 1.0f; }

    // スタート演出スプライトの管理・描画引き継ぎ
    void SetBannerSprite(std::unique_ptr<Sprite> sprite, float startX, float endX, float startY, float totalDuration, float currentTimer = 0.0f);
    void UpdateBannerSprite();
    void DrawBannerSprite();

private:
    // スタート演出スプライト管理（フェーズ移行後も画面外へ抜けるまで描画継続）
    std::unique_ptr<Sprite> bannerSprite_;
    float bannerTimer_ = 0.0f;
    float bannerDuration_ = 4.0f;
    float bannerStartX_ = -200.0f;
    float bannerEndX_ = 1480.0f;
    float bannerStartY_ = 100.0f;

    // ── PG4課題：FixedSlot<T, N> & StageSpawner 組み込み ──
    struct SpawnRecord {
        std::string kind = "Unknown";
        float posX = 0.0f;
        float posY = 0.0f;
    };
    StageSpawner stageSpawner_{};
    FixedSlot<SpawnRecord, 8> recentSpawnSlot_{};
    std::size_t nextOverwriteSlot_ = 0;

    void RecordSpawnEvent(const std::string& kind, float posX, float posY);
    void DrawPG4FixedSlotSpawnerDebugUI();

    // ── 自動アクション実行 ＆ 自動ウィンドウスクショ撮影シーケンサー ──
    struct AutoCaptureStep {
        std::string label;
        std::function<void()> onStart;
        std::function<void()> onTick;
        int waitFrames = 30;
        int elapsedFrames = 0;
        bool started = false;
        bool captureRequested = false;
        bool gameViewOnly = true;
        std::string outputPath;
    };
    std::deque<AutoCaptureStep> autoCaptureQueue_;
    bool lockDebugCameraForCapture_ = false;
    Vector3 captureCamTranslate_ = { 0.0f, 0.0f, 0.0f };
    Vector3 captureCamRotate_ = { 0.0f, 0.0f, 0.0f };
    void ReloadStageForCapture(const char* path);
    void UpdateAutoCapture();
    void StartActionAutoCaptureSequence();
    void StartBossAutoCaptureSequence();
    void EnqueueCustomActionCapture(int actionIdx, int waitFrames, const std::string& outputPath, bool gameViewOnly);
};

