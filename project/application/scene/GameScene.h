#pragma once
#include "Audio.h"
#include "Enemy.h"
#include "MathFunction.h"
#include "Player.h"
#include "Projectile.h"
#include "Scene.h"
#include "Vector2.h"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

using namespace F9Engine;

namespace F9Engine {
class Sprite;
class Object3d;
class SkyBox;
class Animation;
class ParticleEmitter;
} // namespace F9Engine

class StageManager;
class TutorialManager;
class CameraController;
class DisposableWeaponDrop;
class GaidUI;
class RailPath;
class GoalObject;
class Boss;
class Phase;
class PlayerHPUI;
class ScoreUI;
class PauseMenu;

class GameScene : public Scene {
public:
    GameScene();
    ~GameScene() override;

    void Initialize() override;
    void Finalize() override;
    void Update() override;
    void Draw() override;

    void CheckPhaseTransition();
    void CheckPlayerFall();
    void CheckEnemyFall();
    bool IsFallDeathEnabled() const { return isFallDeathEnabled_; }
    void SetFallDeathEnabled(bool enabled) { isFallDeathEnabled_ = enabled; }

    // ── Getter / Accessor ──
    Player* GetPlayer() override { return player_.get(); }
    CameraController* GetCamera() { return cameraController_.get(); }
    RailPath* GetStageRaill();
    const std::vector<std::unique_ptr<Enemy>>& GetEnemies() { return enemies_; }
    const std::vector<std::unique_ptr<Projectile>>& GetProjectile() { return projectiles_; }
    const std::vector<std::unique_ptr<DisposableWeaponDrop>>& GetWeaponDrops() const { return weaponDrops_; }
    const std::vector<Triangle>& GetTriangle() const override;
    GoalObject* GetGoal() { return goal_.get(); }
    Boss* GetBoss() { return boss_.get(); }
    bool IsBossStage() const { return isBossStage_; }
    ScoreUI* GetScore() { return scoreUI_.get(); }
    PauseMenu* GetPauseMenu() { return pauseMenu_.get(); }
    StageManager* GetStageManager() { return stageManager_.get(); }
    Audio::SoundHandle GetBGMSoundHandle() { return handle_; }

    // ── エディター・時間制御・演出 ──
    const char* GetSceneName() const override { return "GameScene"; }
    void DrawDebugView() override;
    void DrawCameraPathGizmo() override;
    bool SaveSceneConfig() override;
    bool LoadSceneConfig() override;
    bool IsUsingDebugCamera() const override { return isDebugCamera_; }
    void SetUsingDebugCamera(bool use) override;
    bool IsDebugFrozen() const { return IsEditorPaused(); }
    bool IsGameTimeStopped() const override;
    void RequestCameraShake(float duration = 0.1f, float power = 1.0f) override;

    void TriggerHitStop(float frames = 0.1f) override { stopTimer_ = frames; }
    bool IsHitStopActive() const { return stopTimer_ > 0; }
    void TriggerSlowMotion(float enemyDuration = 0.65f, float enemyScale = 0.32f,
                           float playerDuration = 0.30f, float playerScale = 0.55f);
    bool IsSlowMotionActive() const { return enemySlowTimer_ > 0.0f; }
    bool IsSlowMotionCooldownActive() const { return slowMotionCooldown_ > 0.0f; }
    float GetEnemySlowScale() const { return (enemySlowTimer_ > 0.0f) ? enemySlowScale_ : 1.0f; }
    float GetPlayerSlowScale() const { return (playerSlowTimer_ > 0.0f) ? playerSlowScale_ : 1.0f; }

    // ── オブジェクト生成・バナー演出 ──
    static void SetSelectedStagePath(const std::string& path) { selectedStagePath_ = path; }
    static const std::string& GetSelectedStagePath() { return selectedStagePath_; }

    Enemy* AddEnemy(Vector2 pos, Enemy::EnemyType enemyType = Enemy::EnemyType::Normal,
                    const std::unordered_map<std::string, std::string>& properties = {});
    Enemy* AddCustomEnemy(std::unique_ptr<Enemy> enemy);
    void AddProjectile(const Projectile::ProjectileSpawnParam& param, Projectile::ProjectileOwner owner);
    void SpawnWeaponDrop(const Vector3& worldPos, PlayerDisposableWeaponType type, int ammo = 30);
    void AddTriangles(std::vector<Triangle> triangles);

    void SetBannerSprite(std::unique_ptr<Sprite> sprite, float startX, float endX,
                         float startY, float totalDuration, float currentTimer = 0.0f);
    void UpdateBannerSprite();
    void DrawBannerSprite();

private:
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

    struct EnemySpawnTrigger {
        Vector2 railPos = { 0.0f, 0.0f };
        Enemy::EnemyType enemyType = Enemy::EnemyType::Normal;
        float triggerDistance = 25.0f;
        bool hasSpawned = false;
        std::unordered_map<std::string, std::string> properties;
    };

    // 内部更新ヘルパー
    void CheckClear();
    void Draw3D();
    void UpdateDropShadows();
    void UpdateHitStop();
    void UpdateSlowMotion();
    void UpdateEnemySpawners();

    // デバッグ・自動撮影・ベンチマーク（実装は GameSceneDebugUI.cpp へ分離）
    struct DebugContext;
    std::unique_ptr<DebugContext> debugCtx_;
    void RegisterDebugUI();
    void RunInitialBenchmarks();
    bool IsCaptureCameraLocked() const;
    void ApplyCaptureCameraOverride();
    void RecordSpawnEvent(const std::string& kind, float posX, float posY);
    void DrawPG4FixedSlotSpawnerDebugUI();
    void ReloadStageForCapture(const char* path);
    void UpdateAutoCapture();
    void StartActionAutoCaptureSequence();
    void StartBossAutoCaptureSequence();
    void EnqueueCustomActionCapture(int actionIdx, int waitFrames, const std::string& outputPath, bool gameViewOnly);

    // ── コアオブジェクト ──
    std::unique_ptr<Animation> animation_;
    std::unique_ptr<Player> player_;
    std::unique_ptr<RailPath> stageRail_;
    std::unique_ptr<RailPath> cameraRail_;
    std::unique_ptr<GaidUI> gaidUI_;
    std::unique_ptr<CameraController> cameraController_;
    std::unique_ptr<CameraController> debugCameraC_;
    std::unique_ptr<SkyBox> skyBox_;
    std::unique_ptr<ParticleEmitter> emitter_;
    std::unique_ptr<GoalObject> goal_;
    std::unique_ptr<Boss> boss_;
    std::unique_ptr<StageManager> stageManager_;
    std::unique_ptr<TutorialManager> tutorialManager_;
    std::unique_ptr<PlayerHPUI> playerHPUI_;
    std::unique_ptr<ScoreUI> scoreUI_;
    std::unique_ptr<PauseMenu> pauseMenu_;
    std::unique_ptr<Object3d> boxObject_;
    std::unique_ptr<Object3d> testGround_;
    std::unique_ptr<Sprite> bannerSprite_;

    std::vector<std::unique_ptr<Enemy>> enemies_;
    std::vector<std::unique_ptr<Projectile>> projectiles_;
    std::vector<std::unique_ptr<DisposableWeaponDrop>> weaponDrops_;
    std::vector<std::unique_ptr<Object3d>> shadowObjects_;
    std::vector<Triangle> triangles_;
    std::vector<EnemySpawnTrigger> enemySpawnTriggers_;

    // ── 状態・設定値 ──
    SceneVisualConfig sceneConfig_;
    static inline std::string selectedStagePath_ = "resources/stages/maps/stage1.json";
    Vector3 position_ = { 2.0f, 0.0f, 0.0f };
    Quaternion rotation_ = { 0.0f, 0.0f, 0.0f, 1.0f };
    Triangle hitTriangle_ = {};
    Ray debugRay_ = {};
    Vector3 boxPoint_ = { 0.0f, 0.0f, 0.0f };
    Vector3 boxHitPoint_ = {};
    float boxHitDistance_ = 0.0f;
    bool isBoxHit_ = false;
    bool isDebugCamera_ = false;
    bool isBossStage_ = false;
    bool isTutorialStage_ = false;
    bool isCleared_ = false;
    bool isDefeated_ = false;
    bool isFallDeathEnabled_ = true;
    bool isDebugFrozen_ = false;
    bool isStepFrame_ = false;
    bool isGameTimeUpdatedThisFrame_ = true;
    bool isHitStop_ = false;
    float fallLimit_ = -8.5f;
    float stopTimer_ = 0.0f;
    float enemySlowTimer_ = 0.0f;
    float enemySlowScale_ = 1.0f;
    float playerSlowTimer_ = 0.0f;
    float playerSlowScale_ = 1.0f;
    float slowMotionCooldown_ = 0.0f;
    float bannerTimer_ = 0.0f;
    float bannerDuration_ = 4.0f;
    float bannerStartX_ = -200.0f;
    float bannerEndX_ = 1480.0f;
    float bannerStartY_ = 100.0f;
    size_t activeShadowCount_ = 0;
    Audio::SoundHandle handle_ = 0;
};
