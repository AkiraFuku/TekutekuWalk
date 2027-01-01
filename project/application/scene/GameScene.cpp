#include "GameScene.h"
#include "application/level/StageManager.h"
#include "application/level/TutorialManager.h"
#include "CameraController.h"
#include "DisposableWeaponDrop.h"
#include "GaidUI.h"
#include "SkyBox.h"
#include "Sprite.h"
#include "ModelManager.h"
#include "Input.h"
#include "imgui.h"
#include "EditorManager.h"
#include "PrimitiveDrawer.h"
#include "SceneManager.h"
#include "ParticleManager.h"
#include "GpuParticleManager.h"//フレームワークに移植
#include "ParticleEmitter.h"
#include "PSOManager.h"
#include "LightManager.h"
#include "RailPath.h"
#include "Object3d.h"
#include "Animation.h"
#include"Audio.h"
#include "TextureManager.h"
#include "RailPath.h"
#include "Enemy.h"
#include "EnemyFactory.h"
#include "CollisionManager.h"
#include "Physics.h"
#include "Projectile.h"
#include "Command.h"
#include "PlayerState.h"
#include <numbers>
#include <Model.h>
#include "GoalObject.h"
#include "Boss.h"
#include "Phase.h"
#include "PlayPhase.h"
#include "ClearPhase.h"
#include "JsonManager.h"
#include <format>
#include "DefeatPhase.h"
#include "PlayerHPUI.h"
#include "ScoreUI.h"
#include "StartPhase.h"
#include "Fade.h"
#include "PauseMenu.h"
#include "DamagePopupManager.h"
#include "OffScreen.h"
#include "EffectManager.h"

using namespace F9Engine;


void GameScene::Initialize() {
    LoadSceneConfig();

    // 1. メインカメラの生成
    auto mainCamera = std::make_unique<Camera>();
    mainCamera->SetTranslate({ 0.0f, 0.0f, -5.0f });

    cameraMap_["Main"] = std::move(mainCamera);

#ifdef USE_IMGUI
    //// 2. デバッグ・エディタ用カメラの生成
    auto debugCamera = std::make_unique<Camera>();
    debugCamera->SetTranslate({ 0.0f, 10.0f, -20.0f });
    debugCamera->SetEditorMode(true);
    cameraMap_["Debug"] = std::move(debugCamera);
#endif

    // 3. 最初はメインカメラをセット
    ChangeActiveCamera(cameraMap_["Main"].get());


    handle_ = Audio::GetInstance()->LoadAudio("resources/audio/BGM/bgm_Loop.mp3");

    bgmHandle_=Audio::GetInstance()->PlayAudio(handle_,true,sceneConfig_.bgmVolume ,"BGM");
    TextureManager::GetInstance()->LoadTexture("resources/textures/common/grass.png");
    TextureManager::GetInstance()->LoadTexture("resources/textures/effects/gradationLine.png");
    TextureManager::GetInstance()->LoadTexture("resources/textures/effects/Efect.png");
    TextureManager::GetInstance()->LoadTexture("resources/textures/props/circle_shadow.png");

    // 丸影用水平板モデル登録 (XZ [-0.5, 0.5], Y=0.0)
    {
        std::vector<Model::VertexData> sVerts = {
            { {-0.5f, 0.0f,  0.5f, 1.0f}, {0.0f, 0.0f}, {0.0f, 1.0f, 0.0f} },
            { { 0.5f, 0.0f,  0.5f, 1.0f}, {1.0f, 0.0f}, {0.0f, 1.0f, 0.0f} },
            { {-0.5f, 0.0f, -0.5f, 1.0f}, {0.0f, 1.0f}, {0.0f, 1.0f, 0.0f} },
            { { 0.5f, 0.0f, -0.5f, 1.0f}, {1.0f, 1.0f}, {0.0f, 1.0f, 0.0f} },
        };
        std::vector<uint32_t> sInds = { 0, 1, 2,  2, 1, 3 };
        auto sModel = Model::CreateFromMeshData(sVerts, sInds, "resources/textures/props/circle_shadow.png");
        sModel->SetEnableLighting(false);
        ModelManager::GetInstance()->RegisterModel("shadow_plane", std::move(sModel));
    }

    ParticleManager::ParticleEmitterFunc initializeFunc = [](const Vector3& emitterPosition, std::mt19937& randomEngine)-> ParticleManager::Particle {

        std::uniform_real_distribution<float> distribution(-1.0f, 1.0f);
        std::uniform_real_distribution<float> distTime(1.0f, 10.0f);
        ParticleManager::Particle particle;
        particle.transform.scale = { 1.0f,1.0f,1.0f };
        particle.transform.rotate = { 0.0f,0.0f,0.0f };
        Vector3 randomTranslate = { distribution(randomEngine),distribution(randomEngine) ,distribution(randomEngine) };
        particle.transform.translate = emitterPosition + randomTranslate;
        particle.velocity = { distribution(randomEngine),distribution(randomEngine),distribution(randomEngine) };

        particle.color = { distribution(randomEngine),distribution(randomEngine),distribution(randomEngine),1.0f };

        particle.lifeTime = distTime(randomEngine);
        particle.currentTime = 0.0f;
        return particle;
        };
    ParticleManager::ParticleUpdateFunc updateFunc = [](ParticleManager::Particle& particle, float deltaTime) {
        // パーティクルの更新処理
        // 例: 速度に基づいて位置を更新し、寿命を減少させる
        particle.uvTransform.offset.x += deltaTime;
        particle.transform.translate += particle.velocity * deltaTime;
        };
    ParticleManager::ParticleEmitterFunc initialize = [](const Vector3& emitterPosition, std::mt19937& randomEngine)-> ParticleManager::Particle {

        std::uniform_real_distribution<float> rotation(-std::numbers::pi_v<float>, std::numbers::pi_v<float>);
        ParticleManager::Particle particle;
        particle.transform.scale = { 0.05f,1.0f,1.0f };
        particle.transform.rotate = { rotation(randomEngine),rotation(randomEngine),rotation(randomEngine) };
        particle.transform.translate = emitterPosition;
        particle.velocity = { 0.0f, 0.0f, 0.0f };

        particle.color = { 1.0f,1.0f,1.0f,1.5f };

        particle.lifeTime = 1.0f;
        particle.currentTime = 0.0f;
        return particle;
        };
    ParticleManager::ParticleUpdateFunc update = [](ParticleManager::Particle& particle, float deltaTime) {

        float progress = particle.currentTime / particle.lifeTime;
        if (progress > 1.0f) progress = 1.0f;

        // 5. イージング（Ease Out）を使って、最初はものすごい勢いで広がり、後半に少し減速させる
        // これにより「ドンッ」と弾けるような勢いが表現できます
        // (1 - (1 - t)^3) は Cubic Ease Out の式です
        float easeOut = 1.0f - std::pow(1.0f - progress, 3.0f);

        // 目標とする最大サイズ
        float maxScale = 2.5f;
        float currentScale = maxScale * easeOut;

        particle.transform.scale = { currentScale, currentScale, currentScale };

        particle.uvTransform.offset.y -= deltaTime * 0.08f; // UVを縦にスクロールさせる
        particle.uvTransform.offset.x -= deltaTime * 0.08f; // UVを縦にスクロールさせる


        // 6. 消え方もイージング（Ease In）をかけるか、後半に一気に消すとキレが出ます
        // 最初はくっきり、後半急激に消えるようにする例（(1 - progress)^2）
        particle.color.w = 1.0f - (progress * progress);


        };

    ParticleManager::GetInstance()->CreateParticleGroup("GameEffects", "Hit", "resources/textures/effects/Efect.png", ParticleManager::EffectType::Ring, initialize, update);
    ParticleManager::GetInstance()->SetCamera(activeCamera_);
    GpuParticleManager::GetInstance()->SetCamera(activeCamera_);
    GpuParticleManager::GetInstance()->ResetParticles();
    GpuParticleManager::GetInstance()->LoadEffectsFromJson("resources/config/gpu_particle_effects.json");
    LightManager::GetInstance()->AddDirectionalLight(
        sceneConfig_.dirLightColor, sceneConfig_.dirLightDirection, sceneConfig_.dirLightIntensity);










    skyBox_ = std::make_unique<SkyBox>();
    skyBox_->Initialize();
    skyBox_->SetCamera(activeCamera_);
    skyBox_->SetTextureByFilePath("resources/textures/skybox/output_skybox.dds");

    Object3dCommon::GetInstance()->SetDefaultSkyBox(skyBox_.get());

    ModelManager::GetInstance()->LoadModel("resources/models/player", "playerCursor.obj");
    ModelManager::GetInstance()->LoadModel("resources/models/player", "player.obj");




    // チュートリアルステージ判定（敵生成前にフラグ確定）
    isTutorialStage_ = (selectedStagePath_.find("tutorial") != std::string::npos ||
                        selectedStagePath_.find("Tutorial") != std::string::npos);

    // --- ステージマネージャーによるJSONステージデータの読み込み ---
    enemySpawnTriggers_.clear();
    stageManager_ = std::make_unique<StageManager>
        ();
    stageManager_->Load(selectedStagePath_, activeCamera_,
        [this](const LevelObjectData& data) {
            Enemy::EnemyType type = Enemy::EnemyType::Normal;
            if (data.enemyType == "Bound") {
                type = Enemy::EnemyType::Bound;
            } else if (data.enemyType == "Chase") {
                type = Enemy::EnemyType::Chase;
            } else if (data.enemyType == "Hover") {
                type = Enemy::EnemyType::Hover;
            } else if (data.enemyType == "Shield") {
                type = Enemy::EnemyType::Shield;
            } else if (data.enemyType == "Cannon") {
                type = Enemy::EnemyType::Cannon;
            } else if (data.enemyType == "Melee") {
                type = Enemy::EnemyType::Melee;
            }

            float triggerDist = sceneConfig_.defaultEnemySpawnTriggerDistance;
            auto itDist = data.properties.find("spawn_distance");
            if (itDist != data.properties.end()) {
                try { triggerDist = std::stof(itDist->second); } catch (...) {}
            }

            auto itMode = data.properties.find("spawn_mode");
            if (itMode != data.properties.end() && itMode->second == "IMMEDIATE") {
                // 最初から直接配置
                AddEnemy(data.railPos, type, data.properties);
            } else {
                // カメラ直前スポーン待機リストへ登録
                EnemySpawnTrigger trigger;
                trigger.railPos = data.railPos;
                trigger.enemyType = type;
                trigger.triggerDistance = triggerDist;
                trigger.hasSpawned = false;
                trigger.properties = data.properties;
                enemySpawnTriggers_.push_back(trigger);
            }
        }
    );

    player_ = std::make_unique<Player>();
    player_->Initialize();
    player_->SetCamera(activeCamera_);
    player_->SetScene(this);

    player_->SetPosition(stageManager_->GetPlayerSpawnPosition());

    playerHPUI_ = std::make_unique<PlayerHPUI>();
    playerHPUI_->Initialize(player_.get());

    scoreUI_ = std::make_unique<ScoreUI>();
    scoreUI_->Initialize(player_.get());

    pauseMenu_ = std::make_unique<PauseMenu>();
    pauseMenu_->Initialize(this);

    cameraController_ = std::make_unique<CameraController>();
    cameraController_->Initialize(cameraMap_["Main"].get());
    cameraController_->SetTarget(player_.get());
    cameraController_->SetEnemies(&enemies_);

    // ステージレールおよびカメラ設定の同期
    cameraController_->SetStageRail(stageManager_->GetStageRail());
    cameraController_->SetTerrain(stageManager_->GetTerrain());
    cameraController_->SetAutoOffsetParams(
        stageManager_->GetStageCameraDistance(),
        stageManager_->GetStageCameraHeight()
    );
    cameraController_->SetDrawDistance(stageManager_->GetStageCameraDrawDistance());

    // カメラレール追従と自動オフセットの切り替え
    if (stageManager_->GetStageCameraMode() == "CAMERA_RAIL" && stageManager_->GetCameraRail()) {
        cameraController_->SetCameraMode(CameraController::CameraMode::RailCamera);
        cameraController_->SetRailPath(stageManager_->GetCameraRail());
    } else {
        cameraController_->SetCameraMode(CameraController::CameraMode::AutoOffset);
        if (stageManager_->GetCameraRail()) {
            cameraController_->SetRailPath(stageManager_->GetCameraRail());
        }
    }


    debugCameraC_ = std::make_unique<CameraController>();
    debugCameraC_->Initialize(cameraMap_["Debug"].get());
    debugCameraC_->SetTarget(player_.get());

    RailPath* currentStageRail = GetStageRaill();
    if (currentStageRail) {
        player_->SetRail(currentStageRail);
        player_->SetRailPosition(stageManager_->GetPlayerSpawnRailPosition());
    }

    // カメラ初期化直後にプレイヤーを追尾・注視するように更新
    cameraController_->Update();

    // ステージロード完了後：計測レコーダへステージ名登録＆初回ベンチマーク実行
    RunInitialBenchmarks();

    isBossStage_ = (selectedStagePath_.find("ring_island.json") != std::string::npos ||
                    selectedStagePath_.find("stage2.json") != std::string::npos ||
                    selectedStagePath_.find("doc_boss_showcase.json") != std::string::npos);

    if (isBossStage_) {
        // ステージ2はボス撃破がクリア条件のため、通常のゴールオブジェクトを無効化
        goal_.reset();
        boss_ = std::make_unique<Boss>();
        boss_->Initialize(this, activeCamera_);
    } else {
        boss_.reset();
        goal_ = std::make_unique<GoalObject>();
        goal_->Initialize();
        goal_->SetCamera(activeCamera_);
        if (currentStageRail) {
            goal_->SetRail(currentStageRail);
            goal_->SetRailPosition(stageManager_->GetGoalRailPosition());
        }
    }


    // チュートリアルステージ時はプレイヤー無敵＋指示プレート＆操作達成判定を有効化
    if (isTutorialStage_) {
        player_->SetTutorialInvincible(true);
        tutorialManager_ = std::make_unique<TutorialManager>();
        tutorialManager_->Initialize(activeCamera_);
    } else {
        player_->SetTutorialInvincible(false);
        tutorialManager_.reset();
    }

    // 操作ガイドUIは下部非表示
    gaidUI_ = nullptr;

    DamagePopupManager::GetInstance()->Initialize();

    // ループ型ステージ（リング状浮島など）は直線駆け込みスタート演出をスキップして即プレイ開始
    if (currentStageRail && currentStageRail->IsLoop()) {
        Fade::GetInstance()->StartFadeIn(sceneConfig_.loopStageFadeInDuration);
        ChangePhase(std::make_unique<PlayPhase>());
    } else {
        ChangePhase(std::make_unique<StartPhase>());
    }

}
void GameScene::Finalize() {
    if (currentPhase_) {
        currentPhase_->Finalize(this);
        currentPhase_.reset();
    }

    if (bgmHandle_ != 0)
    {
        Audio::GetInstance()->StopAudio(bgmHandle_);
        bgmHandle_ = 0;
    }
    bannerSprite_.reset();
    pauseMenu_.reset();
    tutorialManager_.reset();
    weaponDrops_.clear();
}

void GameScene::Update() {
    // 1. 通常ポーズメニューの更新
    if (pauseMenu_) {
        pauseMenu_->Update();
        if (pauseMenu_->IsPaused()) {
            isGameTimeUpdatedThisFrame_ = false;
            return; // ポーズ中はゲーム内の時間を完全停止
        }
    }

    // 2. デバッグ用：時間停止・コマ送り機能 (DebugMode / F1 / F2)
    bool allowGameWorldUpdate = BeginSimulationFrame();
    isGameTimeUpdatedThisFrame_ = allowGameWorldUpdate;

    RegisterDebugUI();

    // デバッグカメラ・メインカメラの更新（時止め中もデバッグカメラで周囲を観察可能）
    if (!IsCaptureCameraLocked()) {
        debugCameraC_->Update();
    }
    activeCamera_->Update();

    if (!allowGameWorldUpdate) {
        // 時間停止中もInspector登録と位置編集後の行列更新を維持する
        if (player_) {
            player_->ImGuiDrawDebugInfo();
            if (auto* obj = player_->GetObject3d()) {
                obj->UpdateMatrixForCamera(activeCamera_);
            }
        }
        for (auto& enemy : enemies_) {
            if (enemy) {
                enemy->ImGuiDrawDebugInfo();
                if (auto* obj = enemy->GetObject3d()) {
                    obj->UpdateMatrixForCamera(activeCamera_);
                }
            }
        }
        if (goal_) {
            GoalObject::ImGuiDrawDebugInfo();
        }
        return;
    }

    // 統合物理システム(Physics)にステージの三角ポリゴンリストを登録
    Physics::SetTriangles(&GetTriangle());

    // 自動アクション実行＆自動ウィンドウスクショ撮影シーケンサー更新
    UpdateAutoCapture();

    CheckPhaseTransition();

    UpdateHitStop();
    UpdateSlowMotion();
    if (currentPhase_)
    {
        currentPhase_->Update(this);
    }

    // 撮影用固定カメラが有効な場合は Main カメラを直接上書き
    ApplyCaptureCameraOverride();

    // カメラ直前エネミースポーンの判定更新
    UpdateEnemySpawners();
    // 死んだProjectileを削除
    projectiles_.erase(
        std::remove_if(projectiles_.begin(), projectiles_.end(),
            [](const std::unique_ptr<Projectile>& p) { return p->IsDead(); }),
        projectiles_.end()
    );



    // 奈落に落ちた敵をスコア加算なしで消滅させる
    CheckEnemyFall();

    // 死亡演出が完了した敵・落下消滅した敵を削除
    enemies_.erase(
        std::remove_if(enemies_.begin(), enemies_.end(),
            [](const std::unique_ptr<Enemy>& e) { return e->IsDeathFinished(); }),
        enemies_.end()
    );

    // 取得演出完了または消滅したドロップ武器を削除
    weaponDrops_.erase(
        std::remove_if(weaponDrops_.begin(), weaponDrops_.end(),
            [](const std::unique_ptr<DisposableWeaponDrop>& d) { return !d || d->IsDead(); }),
        weaponDrops_.end()
    );


    skyBox_->SetTranslate(activeCamera_->GetTranslate());
    skyBox_->Update();

   // object3d->Update();
    if (gaidUI_) {
        gaidUI_->Update();
    }
    UpdateBannerSprite();

    if (stageManager_) {
        stageManager_->Update(player_ ? player_->GetWorldPosition() : Vector3{ 0.0f, 0.0f, 0.0f });
    }
    if (tutorialManager_) {
        tutorialManager_->Update(player_.get(), activeCamera_, DXCommon::kDeltaTime);
    }

    triangles_.clear();
    if (stageManager_) {
        const auto& stageTris = stageManager_->GetAllTriangles();
        triangles_.insert(triangles_.end(), stageTris.begin(), stageTris.end());
    }

    // 四角いオブジェクトの更新
    if (boxObject_) {
        //プレハブクラスを作るとき更新はここを参考にする
        boxObject_->SetCamera(activeCamera_);
        boxObject_->Update();
        auto boxTris = boxObject_->GetWorldTriangles(); // ワールド変換済み三角形を取得する想定
        triangles_.insert(triangles_.end(), boxTris.begin(), boxTris.end());
    }
    if (testGround_)
    {
        testGround_->Update();
        auto testGroundTris = testGround_->GetWorldTriangles(); // ワールド変換済み三角形を取得する想定
        triangles_.insert(triangles_.end(), testGroundTris.begin(), testGroundTris.end());
    }
    playerHPUI_->Update();
    scoreUI_->Update();
    DamagePopupManager::GetInstance()->Update();
    DamagePopupManager::GetInstance()->DrawImGui();

    UpdateDropShadows();
}
void GameScene::Draw3D() {

    // 背景はStageBackgroundの青空・山並みを使用するため、SkyBoxの背景描画は無効化
    // skyBox_->Draw();

    if (stageManager_) {
        stageManager_->Draw();
#if defined(_DEBUG) || defined(USE_IMGUI)
        if (stageManager_->IsDebugDrawEnabled()) {
            if (RailPath* sRail = stageManager_->GetStageRail()) {
                sRail->DebugDraw();
            }
        }
#endif
    }
    if (tutorialManager_) {
        tutorialManager_->Draw();
    }
#ifdef _DEBUG
    if (stageRail_) stageRail_->DebugDraw();
#endif
    // キャラクター・敵の足元の丸影描画
    for (size_t i = 0; i < activeShadowCount_ && i < shadowObjects_.size(); ++i) {
        shadowObjects_[i]->Draw();
    }
    if (!isDefeated_) {
        player_->Draw();
    }

    if (goal_)
    {
        goal_->Draw();
    }
    if (boss_)
    {
        boss_->Draw();
    }

    // 全てのProjectileを描画
    for (auto& projectile : projectiles_) {
        if (projectile) {
            projectile->Draw();
        }
    }
    // 全ての敵を描画
    for (auto& enemy : enemies_) {
        enemy->Draw();
    }

    // 全ての使い捨て武器ドロップを描画
    for (auto& drop : weaponDrops_) {
        if (drop) {
            drop->Draw();
        }
    }

    // 箱オブジェクトの描画
    if (boxObject_) {
        boxObject_->Draw();
    }
    if (testGround_)
    {
        testGround_->Draw();
    }

#ifdef _DEBUG
    // --- レイキャストのデバッグ描画 ---
    // 衝突した三角形があれば赤色で強調描画する
    if (player_ && player_->IsRayHit()) {
        hitTriangle_ = player_->GetRayHitTriangle();
        PrimitiveDrawer::GetInstance()->DrawTriangle(
            hitTriangle_.vertices[0],
            hitTriangle_.vertices[1],
            hitTriangle_.vertices[2],
            { 1.0f, 0.0f, 0.0f, 0.5f }, // 赤色の半透明
            FillMode::kSolid
        );
        // 輪郭線も描画
        PrimitiveDrawer::GetInstance()->DrawLine(hitTriangle_.vertices[0], hitTriangle_.vertices[1], { 1.0f, 1.0f, 1.0f, 1.0f });
        PrimitiveDrawer::GetInstance()->DrawLine(hitTriangle_.vertices[1], hitTriangle_.vertices[2], { 1.0f, 1.0f, 1.0f, 1.0f });
        PrimitiveDrawer::GetInstance()->DrawLine(hitTriangle_.vertices[2], hitTriangle_.vertices[0], { 1.0f, 1.0f, 1.0f, 1.0f });
    }
#endif

    ParticleManager::GetInstance()->Draw();
    GpuParticleManager::GetInstance()->Draw();
}

void GameScene::DrawDebugView() {
    Draw3D();
}

void GameScene::DrawCameraPathGizmo() {
    if (stageManager_ && stageManager_->GetCameraRail()) {
        stageManager_->GetCameraRail()->DebugDraw();
    }
    if (cameraRail_) {
        cameraRail_->DebugDraw();
    }
}

void GameScene::Draw() {
    Draw3D();

    playerHPUI_->Draw();
    scoreUI_->Draw();
    if (player_) {
        player_->DrawUI();
    }
    if (tutorialManager_) {
        tutorialManager_->DrawUI();
    }
    DamagePopupManager::GetInstance()->Draw();

    if (gaidUI_) {
        gaidUI_->Draw();
    }

    if (currentPhase_)
    {
        currentPhase_->Draw(this);
    }
    DrawBannerSprite();

    if (pauseMenu_) {
        pauseMenu_->Draw();
    }
}
void GameScene::CheckPhaseTransition()
{
    if (goal_)
    {
        if (goal_->IsCleared() && !isCleared_) {
            isCleared_ = true;
            ChangePhase(std::make_unique<ClearPhase>()); // 次のフェーズに遷移
        }
    }
    if (boss_ && boss_->IsDefeatFinished() && !isCleared_) {
        isCleared_ = true;
        ChangePhase(std::make_unique<ClearPhase>()); // ボス撃破演出完了後にクリアフェーズへ遷移
    }
    CheckPlayerFall();
    //プレイヤーが死亡した場合のフェーズ遷移もここでチェックすることができます。
    if (player_)
    {
        if (player_->IsDead() && !isDefeated_)
        {
            isDefeated_ = true;
            ChangePhase(std::make_unique<DefeatPhase>()); // 次のフェーズに遷移
        }
    }
}

void GameScene::CheckPlayerFall()
{
    if (!isFallDeathEnabled_)
    {
        return;
    }

    if (player_)
    {
        Vector3 playerPos = player_->GetWorldPosition();
        if (playerPos.y < fallLimit_ && !isDefeated_)
        {
            isDefeated_ = true;
            // プレイヤーが落下限界を下回った場合の処理
            player_->Die(); // プレイヤーを死亡状態にする
            ChangePhase(std::make_unique<DefeatPhase>()); // 次のフェーズに遷移
        }
    }

}

void GameScene::CheckEnemyFall()
{
    for (auto& enemy : enemies_)
    {
        if (!enemy || enemy->IsDeathFinished())
        {
            continue;
        }
        if (enemy->GetWorldPosition().y < fallLimit_)
        {
            enemy->DespawnByFall();
        }
    }
}

Enemy* GameScene::AddEnemy(Vector2 pos, Enemy::EnemyType enemyType, const std::unordered_map<std::string, std::string>& properties)
{
    RailPath* rail = GetStageRaill();
    if (!rail) return nullptr;

    std::unique_ptr<Enemy> newEnemy = EnemyFactory::Create(enemyType);
    if (!newEnemy) return nullptr;

    // 各派生クラスにパラメータ設定をポリモーフィックに委任
    newEnemy->ApplyProperties(properties);
    if (isTutorialStage_) {
        newEnemy->SetStationary(true);
    }

    newEnemy->Initialize();

    // 共通の設定
    newEnemy->SetCamera(activeCamera_ ? activeCamera_ : cameraMap_["Main"].get());
    newEnemy->SetRail(rail);
    newEnemy->SetScene(this); // SetRailPosition 内で scene_ のレイキャストを使うため先に設定
    newEnemy->SetRailPosition(pos);
    newEnemy->UpdateMatrix(); // 生成フレームでの画面前チラつき防止（本体＋サブパーツの初期WVP確定）

    Enemy* enemyPtr = newEnemy.get();
    // PG4: StageSpawner と FixedSlot<SpawnRecord, 8> で生成記録を一元管理
    RecordSpawnEvent("Enemy", pos.x, pos.y);
    // ベクターに追加
    enemies_.push_back(std::move(newEnemy));
    return enemyPtr;
}

Enemy* GameScene::AddCustomEnemy(std::unique_ptr<Enemy> enemy)
{
    if (!enemy) {
        return nullptr;
    }
    Enemy* enemyPtr = enemy.get();
    enemies_.push_back(std::move(enemy));
    return enemyPtr;
}

void GameScene::UpdateEnemySpawners()
{
    if (!player_) return;
    const RailMover* pMover = player_->GetRailMover();
    if (!pMover) return;

    RailPath* rail = GetStageRaill();
    if (!rail) return;

    float playerProgress = pMover->GetProgress();
    Vector3 playerPos = player_->GetTransform().translate;

    for (auto& trigger : enemySpawnTriggers_) {
        if (trigger.hasSpawned) continue;

        // レール上のエネミー座標を取得
        Vector3 spawnWorldPos = rail->GetPosition(trigger.railPos.x);
        Vector3 diff = { spawnWorldPos.x - playerPos.x, spawnWorldPos.y - playerPos.y, spawnWorldPos.z - playerPos.z };
        float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
        float triggerDistSq = trigger.triggerDistance * trigger.triggerDistance;

        // プレイヤーがエネミーの感知距離（カメラ直前）に入った瞬間に実体化
        if (distSq <= triggerDistSq && trigger.railPos.x >= playerProgress - 0.5f) {
            AddEnemy(trigger.railPos, trigger.enemyType, trigger.properties);
            trigger.hasSpawned = true; // 一度出現したら機能停止！
        }
    }
}
// GameScene.cpp

void GameScene::AddProjectile(const Projectile::ProjectileSpawnParam& param, Projectile::ProjectileOwner owner) {
    RailPath* rail = GetStageRaill();
    if (rail) {
        std::unique_ptr<Projectile> newProjectile = std::make_unique<Projectile>();

        // --- 修正箇所 ---
        // 以前はここで direction.x しか見ていませんでしたが、
        // param 自体を Initialize に渡すことで y 方向（高度）の速度も反映させます。

        newProjectile->SetCamera(activeCamera_ ? activeCamera_ : cameraMap_["Main"].get());
        newProjectile->SetScene(this);

        // Projectile側のInitializeにparamを丸ごと渡す
        newProjectile->Initialize(rail, param, owner);

        // PG4: StageSpawner と FixedSlot<SpawnRecord, 8> で弾生成を記録
        const char* ownerKind = (owner == Projectile::ProjectileOwner::Player) ? "PlayerBullet" : "EnemyBullet";
        RecordSpawnEvent(ownerKind, param.position.x, param.position.y);

        projectiles_.push_back(std::move(newProjectile));
    }
}

void GameScene::SpawnWeaponDrop(const Vector3& worldPos, PlayerDisposableWeaponType type, int ammo) {
    if (type == PlayerDisposableWeaponType::None) {
        return;
    }
    auto drop = std::make_unique<DisposableWeaponDrop>();
    drop->Initialize(type, ammo, worldPos, this, activeCamera_);
    weaponDrops_.push_back(std::move(drop));
}

void GameScene::AddTriangles(std::vector<Triangle> triangles)
{
    triangles_.insert(triangles_.end(), triangles.begin(), triangles.end());
}

void GameScene::RequestCameraShake(float duration, float power)
{
    if (cameraController_) {
        cameraController_->RequestShake(duration, power);
    }
}

const std::vector<Triangle>& GameScene::GetTriangle() const
{
    if (stageManager_) {
        return stageManager_->GetAllTriangles();
    }
    return triangles_;
}

void GameScene::CheckClear()
{
    // 2. シーン遷移の実行
    if (isCleared_) {


        // 次のシーン（例: TitleScene や ResultScene）へ遷移（仮）
        GetSceneManager()->ChangeScene("TitleScene");
        return; // 遷移が決まったら以降の更新は不要
    }
}

void GameScene::UpdateHitStop()
{
    if (stopTimer_ > 0) {
        stopTimer_ -= DXCommon::kDeltaTime;
    }
}

void GameScene::TriggerSlowMotion(float enemyDuration, float enemyScale,
                                  float playerDuration, float playerScale)
{
    // 延長なし：発生中および終了後の間（約1秒クールダウン）は再発生しない
    if (enemySlowTimer_ > 0.0f || slowMotionCooldown_ > 0.0f) {
        return;
    }
    enemySlowTimer_     = enemyDuration;
    enemySlowScale_     = std::clamp(enemyScale, sceneConfig_.slowMinScale, 1.0f);
    playerSlowTimer_    = playerDuration;
    playerSlowScale_    = std::clamp(playerScale, sceneConfig_.slowMinScale, 1.0f);
    slowMotionCooldown_ = enemyDuration + sceneConfig_.slowCooldownExtraDuration;

    EffectManager::GetInstance()->TriggerEffect(
        PostEffectFlag::RadialBlur, enemyDuration,
        EffectManager::CreateRadialBlurFunctional(sceneConfig_.slowRadialBlurStrength, 0.0f));
}

void GameScene::UpdateSlowMotion()
{
    if (slowMotionCooldown_ > 0.0f) {
        slowMotionCooldown_ = (std::max)(0.0f, slowMotionCooldown_ - DXCommon::kDeltaTime);
    }
    if (enemySlowTimer_ > 0.0f) {
        enemySlowTimer_ -= DXCommon::kDeltaTime;
        if (enemySlowTimer_ <= 0.0f) {
            enemySlowTimer_ = 0.0f;
            enemySlowScale_ = 1.0f;
        }
    }
    if (playerSlowTimer_ > 0.0f) {
        playerSlowTimer_ -= DXCommon::kDeltaTime;
        if (playerSlowTimer_ <= 0.0f) {
            playerSlowTimer_ = 0.0f;
            playerSlowScale_ = 1.0f;
        }
    }
}

RailPath* GameScene::GetStageRaill()
{
    if (stageManager_ && stageManager_->GetStageRail()) {
        return stageManager_->GetStageRail();
    }
    return stageRail_.get();
}

void GameScene::SetBannerSprite(std::unique_ptr<Sprite> sprite, float startX, float endX, float startY, float totalDuration, float currentTimer)
{
    bannerSprite_ = std::move(sprite);
    bannerStartX_ = startX;
    bannerEndX_ = endX;
    bannerStartY_ = startY;
    bannerDuration_ = totalDuration;
    bannerTimer_ = currentTimer;
}

void GameScene::UpdateBannerSprite()
{
    if (bannerSprite_) {
        bannerTimer_ += 1.0f / 60.0f;
        if (bannerTimer_ >= bannerDuration_) {
            bannerSprite_.reset();
            return;
        }
        float t = std::clamp(bannerTimer_ / bannerDuration_, 0.0f, 1.0f);
        float currentX = bannerStartX_ + (bannerEndX_ - bannerStartX_) * t;
        bannerSprite_->SetPosition({ currentX, bannerStartY_ });
        bannerSprite_->Update();
    }
}

void GameScene::DrawBannerSprite()
{
    if (bannerSprite_) {
        bannerSprite_->Draw();
    }
}

void GameScene::UpdateDropShadows()
{
    activeShadowCount_ = 0;

    auto findGroundY = [&](float x, float y, float z, float& outGroundY) -> bool {
        float bestY = 0.0f;
        bool found = false;
        for (const auto& tri : triangles_) {
            const Vector3& a = tri.vertices[0];
            const Vector3& b = tri.vertices[1];
            const Vector3& c = tri.vertices[2];

            float minX = (std::min)({ a.x, b.x, c.x });
            float maxX = (std::max)({ a.x, b.x, c.x });
            float minZ = (std::min)({ a.z, b.z, c.z });
            float maxZ = (std::max)({ a.z, b.z, c.z });
            if (x < minX || x > maxX || z < minZ || z > maxZ) continue;

            // 面法線チェック（奈落の崖壁面など垂直に近い面は床判定から除外）
            Vector3 v01 = Subtract(b, a);
            Vector3 v02 = Subtract(c, a);
            Vector3 normal = Cross(v01, v02);
            float nLen = Length(normal);
            if (nLen <= 1e-5f) continue;
            if (std::abs(normal.y / nLen) < 0.2f) continue;

            // 重心座標によるXZ平面内包判定
            float v0x = c.x - a.x, v0z = c.z - a.z;
            float v1x = b.x - a.x, v1z = b.z - a.z;
            float v2x = x   - a.x, v2z = z   - a.z;

            float dot00 = v0x * v0x + v0z * v0z;
            float dot01 = v0x * v1x + v0z * v1z;
            float dot02 = v0x * v2x + v0z * v2z;
            float dot11 = v1x * v1x + v1z * v1z;
            float dot12 = v1x * v2x + v1z * v2z;

            float denom = dot00 * dot11 - dot01 * dot01;
            if (std::abs(denom) < 1e-6f) continue;
            float invDenom = 1.0f / denom;
            float u = (dot11 * dot02 - dot01 * dot12) * invDenom;
            float v = (dot00 * dot12 - dot01 * dot02) * invDenom;
            if (u >= -0.01f && v >= -0.01f && (u + v) <= 1.01f) {
                float hitY = a.y + u * (c.y - a.y) + v * (b.y - a.y);
                if (hitY <= y + sceneConfig_.shadowGroundSearchToleranceY && (!found || hitY > bestY)) {
                    bestY = hitY;
                    found = true;
                }
            }
        }
        if (found) {
            outGroundY = bestY;
        }
        return found;
    };

    auto pushShadow = [&](const Vector3& pos, float baseRadius) {
        float groundY = 0.0f;
        // 真下に床が存在しない（奈落の上・奈落内など）場合は影を描画しない
        if (!findGroundY(pos.x, pos.y, pos.z, groundY)) {
            return;
        }
        float heightDiff = (std::max)(0.0f, pos.y - groundY);
        if (heightDiff > sceneConfig_.shadowMaxHeightDiff) return;

        float scaleFactor = (std::max)(sceneConfig_.shadowMinScaleFactor, 1.0f - heightDiff * sceneConfig_.shadowScaleDecayPerMeter);
        float alpha = (std::max)(sceneConfig_.shadowMinAlpha, 1.0f - heightDiff * sceneConfig_.shadowAlphaDecayPerMeter);

        if (activeShadowCount_ >= shadowObjects_.size()) {
            auto obj = std::make_unique<Object3d>();
            obj->Initialize();
            obj->SetModel("shadow_plane");
            obj->SetTexture("resources/textures/props/circle_shadow.png");
            obj->SetCamera(activeCamera_);
            shadowObjects_.push_back(std::move(obj));
        }

        Object3d* shadow = shadowObjects_[activeShadowCount_++].get();
        shadow->SetCamera(activeCamera_);
        shadow->SetTranslate({ pos.x, groundY + sceneConfig_.shadowGroundOffsetY, pos.z });
        float s = baseRadius * sceneConfig_.shadowRadiusScaleMultiplier * scaleFactor;
        shadow->SetScale({ s, 1.0f, s });
        shadow->SetModelColor({ 1.0f, 1.0f, 1.0f, alpha });
        shadow->Update();
    };

    if (player_ && !isDefeated_) {
        pushShadow(player_->GetWorldPosition(), sceneConfig_.shadowPlayerRadius);
    }
    for (const auto& enemy : enemies_) {
        if (enemy && !enemy->IsDead()) {
            pushShadow(enemy->GetWorldPosition(), sceneConfig_.shadowEnemyRadius);
        }
    }
    for (const auto& drop : weaponDrops_) {
        if (drop && !drop->IsDead() && !drop->IsCollected()) {
            pushShadow(drop->GetWorldPosition(), sceneConfig_.shadowDropItemRadius);
        }
    }
}

bool GameScene::IsGameTimeStopped() const {
    if (Scene::IsGameTimeStopped()) {
        return true;
    }
    if (pauseMenu_ && pauseMenu_->IsPaused()) {
        return true;
    }
    if (!isGameTimeUpdatedThisFrame_) {
        return true;
    }
    return false;
}

void GameScene::SetUsingDebugCamera(bool use) {
    isDebugCamera_ = use;
    if (isDebugCamera_) {
        if (cameraMap_.count("Debug") && cameraMap_["Debug"]) {
            ChangeActiveCamera(cameraMap_["Debug"].get());
            PrimitiveDrawer::GetInstance()->SetCamera(cameraMap_["Debug"].get());
            for (auto& drop : weaponDrops_) {
                if (drop) {
                    drop->SetCamera(cameraMap_["Debug"].get());
                }
            }
            if (boss_) {
                boss_->SetCamera(cameraMap_["Debug"].get());
            }
        }
    } else {
        if (cameraMap_.count("Main") && cameraMap_["Main"]) {
            ChangeActiveCamera(cameraMap_["Main"].get());
            PrimitiveDrawer::GetInstance()->SetCamera(cameraMap_["Main"].get());
            for (auto& drop : weaponDrops_) {
                if (drop) {
                    drop->SetCamera(cameraMap_["Main"].get());
                }
            }
            if (boss_) {
                boss_->SetCamera(cameraMap_["Main"].get());
            }
        }
    }
}

bool GameScene::SaveSceneConfig() {
    JsonManager::json root;
    root["fallLimit"] = fallLimit_;
    root["enableFallDeath"] = isFallDeathEnabled_;
    root["bgmVolume"] = sceneConfig_.bgmVolume;
    root["loopStageFadeInDuration"] = sceneConfig_.loopStageFadeInDuration;
    root["defaultEnemySpawnTriggerDistance"] = sceneConfig_.defaultEnemySpawnTriggerDistance;
    root["directionalLight"] = {
        { "color", { sceneConfig_.dirLightColor.x, sceneConfig_.dirLightColor.y, sceneConfig_.dirLightColor.z, sceneConfig_.dirLightColor.w } },
        { "direction", { sceneConfig_.dirLightDirection.x, sceneConfig_.dirLightDirection.y, sceneConfig_.dirLightDirection.z } },
        { "intensity", sceneConfig_.dirLightIntensity }
    };
    root["slowMotion"] = {
        { "minScale", sceneConfig_.slowMinScale },
        { "cooldownExtraDuration", sceneConfig_.slowCooldownExtraDuration },
        { "radialBlurStrength", sceneConfig_.slowRadialBlurStrength }
    };
    root["dropShadow"] = {
        { "fallbackGroundY", sceneConfig_.shadowFallbackGroundY },
        { "groundSearchToleranceY", sceneConfig_.shadowGroundSearchToleranceY },
        { "maxHeightDiff", sceneConfig_.shadowMaxHeightDiff },
        { "minScaleFactor", sceneConfig_.shadowMinScaleFactor },
        { "scaleDecayPerMeter", sceneConfig_.shadowScaleDecayPerMeter },
        { "minAlpha", sceneConfig_.shadowMinAlpha },
        { "alphaDecayPerMeter", sceneConfig_.shadowAlphaDecayPerMeter },
        { "groundOffsetY", sceneConfig_.shadowGroundOffsetY },
        { "radiusScaleMultiplier", sceneConfig_.shadowRadiusScaleMultiplier },
        { "playerRadius", sceneConfig_.shadowPlayerRadius },
        { "enemyRadius", sceneConfig_.shadowEnemyRadius },
        { "dropItemRadius", sceneConfig_.shadowDropItemRadius }
    };
    root["position"] = { position_.x, position_.y, position_.z };
    if (player_ && player_->GetObject3d()) {
        Vector3 pPos = player_->GetObject3d()->GetTranslate();
        root["playerPos"] = { pPos.x, pPos.y, pPos.z };
    }
    return JsonManager::GetInstance()->Save("resources/config/scenes/GameScene.json", root);
}

bool GameScene::LoadSceneConfig() {
    bool ok = false;
    auto root = JsonManager::GetInstance()->LoadDirect("resources/config/scenes/GameScene.json", &ok);
    if (!ok) return false;
    if (root.contains("fallLimit")) fallLimit_ = root["fallLimit"].get<float>();
    if (root.contains("enableFallDeath")) isFallDeathEnabled_ = root["enableFallDeath"].get<bool>();
    if (root.contains("bgmVolume")) sceneConfig_.bgmVolume = root["bgmVolume"].get<float>();
    if (root.contains("loopStageFadeInDuration")) sceneConfig_.loopStageFadeInDuration = root["loopStageFadeInDuration"].get<float>();
    if (root.contains("defaultEnemySpawnTriggerDistance")) sceneConfig_.defaultEnemySpawnTriggerDistance = root["defaultEnemySpawnTriggerDistance"].get<float>();

    if (root.contains("directionalLight") && root["directionalLight"].is_object()) {
        const auto& dl = root["directionalLight"];
        if (dl.contains("color") && dl["color"].is_array() && dl["color"].size() >= 4) {
            sceneConfig_.dirLightColor = { dl["color"][0].get<float>(), dl["color"][1].get<float>(), dl["color"][2].get<float>(), dl["color"][3].get<float>() };
        }
        if (dl.contains("direction") && dl["direction"].is_array() && dl["direction"].size() >= 3) {
            sceneConfig_.dirLightDirection = { dl["direction"][0].get<float>(), dl["direction"][1].get<float>(), dl["direction"][2].get<float>() };
        }
        sceneConfig_.dirLightIntensity = dl.value("intensity", sceneConfig_.dirLightIntensity);
    }

    if (root.contains("slowMotion") && root["slowMotion"].is_object()) {
        const auto& sm = root["slowMotion"];
        sceneConfig_.slowMinScale = sm.value("minScale", sceneConfig_.slowMinScale);
        sceneConfig_.slowCooldownExtraDuration = sm.value("cooldownExtraDuration", sceneConfig_.slowCooldownExtraDuration);
        sceneConfig_.slowRadialBlurStrength = sm.value("radialBlurStrength", sceneConfig_.slowRadialBlurStrength);
    }

    if (root.contains("dropShadow") && root["dropShadow"].is_object()) {
        const auto& ds = root["dropShadow"];
        sceneConfig_.shadowFallbackGroundY = ds.value("fallbackGroundY", sceneConfig_.shadowFallbackGroundY);
        sceneConfig_.shadowGroundSearchToleranceY = ds.value("groundSearchToleranceY", sceneConfig_.shadowGroundSearchToleranceY);
        sceneConfig_.shadowMaxHeightDiff = ds.value("maxHeightDiff", sceneConfig_.shadowMaxHeightDiff);
        sceneConfig_.shadowMinScaleFactor = ds.value("minScaleFactor", sceneConfig_.shadowMinScaleFactor);
        sceneConfig_.shadowScaleDecayPerMeter = ds.value("scaleDecayPerMeter", sceneConfig_.shadowScaleDecayPerMeter);
        sceneConfig_.shadowMinAlpha = ds.value("minAlpha", sceneConfig_.shadowMinAlpha);
        sceneConfig_.shadowAlphaDecayPerMeter = ds.value("alphaDecayPerMeter", sceneConfig_.shadowAlphaDecayPerMeter);
        sceneConfig_.shadowGroundOffsetY = ds.value("groundOffsetY", sceneConfig_.shadowGroundOffsetY);
        sceneConfig_.shadowRadiusScaleMultiplier = ds.value("radiusScaleMultiplier", sceneConfig_.shadowRadiusScaleMultiplier);
        sceneConfig_.shadowPlayerRadius = ds.value("playerRadius", sceneConfig_.shadowPlayerRadius);
        sceneConfig_.shadowEnemyRadius = ds.value("enemyRadius", sceneConfig_.shadowEnemyRadius);
        sceneConfig_.shadowDropItemRadius = ds.value("dropItemRadius", sceneConfig_.shadowDropItemRadius);
    }

    if (root.contains("position") && root["position"].is_array() && root["position"].size() == 3) {
        position_ = { root["position"][0], root["position"][1], root["position"][2] };
    }
    if (root.contains("playerPos") && root["playerPos"].is_array() && root["playerPos"].size() == 3 && player_ && player_->GetObject3d()) {
        player_->GetObject3d()->SetTranslate({ root["playerPos"][0], root["playerPos"][1], root["playerPos"][2] });
        player_->GetObject3d()->Update();
    }
    return true;
}
