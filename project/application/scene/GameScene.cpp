#include "GameScene.h"
#include "application/level/StageManager.h"
#include "application/level/TutorialManager.h"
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
    {
        auto* gpuParticle = GpuParticleManager::GetInstance();
        gpuParticle->ResetParticles();

        // 1. 星のカービィ64風 敵撃破エフェクト ("EnemyDefeat")
        {
            // 中心の強い白い閃光（パッと弾けるコア）
            GpuParticleManager::EmitterConfig flash{};
            flash.count = 1;
            flash.lifeTimeMin = 0.14f;
            flash.lifeTimeMax = 0.18f;
            flash.startScaleMin = { 1.70f, 1.70f, 1.70f };
            flash.startScaleMax = { 2.00f, 2.00f, 2.00f };
            flash.endScaleMin = { 0.08f, 0.08f, 0.08f };
            flash.endScaleMax = { 0.14f, 0.14f, 0.14f };
            flash.startColorMin = { 1.8f, 1.75f, 1.35f, 1.0f };
            flash.startColorMax = { 2.0f, 1.95f, 1.60f, 1.0f };
            flash.endColorMin = { 1.0f, 0.85f, 0.35f, 0.0f };
            flash.endColorMax = { 1.0f, 0.90f, 0.45f, 0.0f };
            gpuParticle->RegisterEffectGroup("EnemyDefeat", "EnemyDefeat_Flash", "resources/textures/effects/circle2.png", flash, true, false, BlendMode::Add, GpuParticleManager::EffectType::Plane);

            // 黄金〜オレンジの衝撃波リング（外側へ一気に広がる）
            GpuParticleManager::EmitterConfig ring{};
            ring.count = 1;
            ring.lifeTimeMin = 0.26f;
            ring.lifeTimeMax = 0.32f;
            ring.startScaleMin = { 0.30f, 0.30f, 0.30f };
            ring.startScaleMax = { 0.38f, 0.38f, 0.38f };
            ring.endScaleMin = { 2.35f, 2.35f, 2.35f };
            ring.endScaleMax = { 2.70f, 2.70f, 2.70f };
            ring.angularVelocityMin = { 0.0f, 0.0f, -3.5f };
            ring.angularVelocityMax = { 0.0f, 0.0f,  3.5f };
            ring.startColorMin = { 1.5f, 1.25f, 0.45f, 1.0f };
            ring.startColorMax = { 1.7f, 1.45f, 0.65f, 1.0f };
            ring.endColorMin = { 1.0f, 0.50f, 0.10f, 0.0f };
            ring.endColorMax = { 1.0f, 0.60f, 0.20f, 0.0f };
            gpuParticle->RegisterEffectGroup("EnemyDefeat", "EnemyDefeat_Ring", "resources/textures/effects/Efect.png", ring, true, false, BlendMode::Add, GpuParticleManager::EffectType::Ring);

            // 追従する内側の白黄リング
            GpuParticleManager::EmitterConfig subRing{};
            subRing.count = 1;
            subRing.lifeTimeMin = 0.18f;
            subRing.lifeTimeMax = 0.22f;
            subRing.startScaleMin = { 0.18f, 0.18f, 0.18f };
            subRing.startScaleMax = { 0.24f, 0.24f, 0.24f };
            subRing.endScaleMin = { 1.50f, 1.50f, 1.50f };
            subRing.endScaleMax = { 1.75f, 1.75f, 1.75f };
            subRing.startColorMin = { 1.6f, 1.55f, 1.15f, 1.0f };
            subRing.startColorMax = { 1.8f, 1.75f, 1.35f, 1.0f };
            subRing.endColorMin = { 1.0f, 0.80f, 0.30f, 0.0f };
            subRing.endColorMax = { 1.0f, 0.88f, 0.40f, 0.0f };
            gpuParticle->RegisterEffectGroup("EnemyDefeat", "EnemyDefeat_SubRing", "resources/textures/effects/Efect.png", subRing, true, false, BlendMode::Add, GpuParticleManager::EffectType::Ring);

            // カービィ64らしいポフッと膨らんで消える丸い煙玉（通常ブレンド）
            GpuParticleManager::EmitterConfig smoke{};
            smoke.count = 9;
            smoke.emitRangeMin = { -0.25f, -0.20f, -0.25f };
            smoke.emitRangeMax = {  0.25f,  0.25f,  0.25f };
            smoke.lifeTimeMin = 0.35f;
            smoke.lifeTimeMax = 0.52f;
            smoke.startScaleMin = { 0.45f, 0.45f, 0.45f };
            smoke.startScaleMax = { 0.65f, 0.65f, 0.65f };
            smoke.endScaleMin = { 1.05f, 1.05f, 1.05f };
            smoke.endScaleMax = { 1.40f, 1.40f, 1.40f };
            smoke.velocityMin = { -4.2f, -1.5f, -4.2f };
            smoke.velocityMax = {  4.2f,  3.5f,  4.2f };
            smoke.startColorMin = { 1.00f, 0.96f, 0.86f, 0.92f };
            smoke.startColorMax = { 1.00f, 0.88f, 0.68f, 0.96f };
            smoke.endColorMin = { 0.95f, 0.78f, 0.58f, 0.0f };
            smoke.endColorMax = { 1.00f, 0.85f, 0.68f, 0.0f };
            smoke.drag = 7.0f;
            smoke.gravity = -0.6f;
            gpuParticle->RegisterEffectGroup("EnemyDefeat", "EnemyDefeat_SmokePuff", "resources/textures/effects/circle2.png", smoke, true, false, BlendMode::Normal, GpuParticleManager::EffectType::Plane);

            // クルクル回転しながら四方八方に飛び散るキラキラ星片
            GpuParticleManager::EmitterConfig stars{};
            stars.count = 16;
            stars.emitRangeMin = { -0.15f, -0.15f, -0.15f };
            stars.emitRangeMax = {  0.15f,  0.15f,  0.15f };
            stars.lifeTimeMin = 0.36f;
            stars.lifeTimeMax = 0.56f;
            stars.startScaleMin = { 0.16f, 0.16f, 0.16f };
            stars.startScaleMax = { 0.26f, 0.26f, 0.26f };
            stars.endScaleMin = { 0.01f, 0.01f, 0.01f };
            stars.endScaleMax = { 0.03f, 0.03f, 0.03f };
            stars.rotateMin = { 0.0f, 0.0f, -std::numbers::pi_v<float> };
            stars.rotateMax = { 0.0f, 0.0f,  std::numbers::pi_v<float> };
            stars.angularVelocityMin = { 0.0f, 0.0f, -14.0f };
            stars.angularVelocityMax = { 0.0f, 0.0f,  14.0f };
            stars.velocityMin = { -7.5f,  1.0f, -7.5f };
            stars.velocityMax = {  7.5f,  8.5f,  7.5f };
            stars.startColorMin = { 1.6f, 1.35f, 0.40f, 1.0f };
            stars.startColorMax = { 1.9f, 1.75f, 0.85f, 1.0f };
            stars.endColorMin = { 1.0f, 0.45f, 0.10f, 0.0f };
            stars.endColorMax = { 1.0f, 0.65f, 0.20f, 0.0f };
            stars.drag = 4.5f;
            stars.gravity = 6.5f;
            gpuParticle->RegisterEffectGroup("EnemyDefeat", "EnemyDefeat_StarSpin", "resources/textures/common/white.png", stars, true, false, BlendMode::Add, GpuParticleManager::EffectType::Plane);

            // 放射線状に走る光の筋（速度ストレッチ）
            GpuParticleManager::EmitterConfig scatter{};
            scatter.count = 14;
            scatter.emitRangeMin = { -0.10f, -0.10f, -0.10f };
            scatter.emitRangeMax = {  0.10f,  0.10f,  0.10f };
            scatter.lifeTimeMin = 0.22f;
            scatter.lifeTimeMax = 0.34f;
            scatter.startScaleMin = { 0.14f, 0.20f, 0.14f };
            scatter.startScaleMax = { 0.22f, 0.30f, 0.22f };
            scatter.endScaleMin = { 0.02f, 0.04f, 0.02f };
            scatter.endScaleMax = { 0.04f, 0.06f, 0.04f };
            scatter.velocityMin = { -9.5f, -3.5f, -9.5f };
            scatter.velocityMax = {  9.5f,  9.5f,  9.5f };
            scatter.startColorMin = { 1.5f, 1.15f, 0.40f, 1.0f };
            scatter.startColorMax = { 1.8f, 1.55f, 0.85f, 1.0f };
            scatter.endColorMin = { 1.0f, 0.40f, 0.10f, 0.0f };
            scatter.endColorMax = { 1.0f, 0.60f, 0.20f, 0.0f };
            scatter.drag = 6.5f;
            scatter.gravity = 3.0f;
            gpuParticle->RegisterEffectGroup("EnemyDefeat", "EnemyDefeat_Scatter", "resources/textures/effects/circle2.png", scatter, false, true, BlendMode::Add, GpuParticleManager::EffectType::Plane);
        }

        // 2. プレイヤー近距離攻撃エフェクト ("PlayerMelee")
        {
            // 中心の白い閃光（拳の先に一瞬強く光る芯）
            GpuParticleManager::EmitterConfig meleeFlash{};
            meleeFlash.count = 1;
            meleeFlash.emitRangeMin = { 0.0f, 0.0f, 0.0f };
            meleeFlash.emitRangeMax = { 0.0f, 0.0f, 0.0f };
            meleeFlash.lifeTimeMin = 0.12f;
            meleeFlash.lifeTimeMax = 0.16f;
            meleeFlash.startScaleMin = { 0.85f, 0.85f, 0.85f };
            meleeFlash.startScaleMax = { 1.00f, 1.00f, 1.00f };
            meleeFlash.endScaleMin = { 0.05f, 0.05f, 0.05f };
            meleeFlash.endScaleMax = { 0.08f, 0.08f, 0.08f };
            meleeFlash.velocityMin = { 0.0f, 0.0f, 0.5f };
            meleeFlash.velocityMax = { 0.0f, 0.0f, 1.0f };
            meleeFlash.startColorMin = { 1.5f, 1.7f, 1.8f, 1.0f };
            meleeFlash.startColorMax = { 1.8f, 1.9f, 2.0f, 1.0f };
            meleeFlash.endColorMin = { 0.40f, 0.80f, 1.0f, 0.0f };
            meleeFlash.endColorMax = { 0.60f, 0.90f, 1.0f, 0.0f };
            gpuParticle->RegisterEffectGroup("PlayerMelee", "PlayerMelee_Flash", "resources/textures/effects/circle2.png", meleeFlash, true, false, BlendMode::Add, GpuParticleManager::EffectType::Plane);

            // プレイヤー進行方向に面を向けて前方に進む衝撃波リング（インナー）
            GpuParticleManager::EmitterConfig shockRingInner{};
            shockRingInner.count = 1;
            shockRingInner.emitRangeMin = { 0.0f, 0.0f, 0.10f };
            shockRingInner.emitRangeMax = { 0.0f, 0.0f, 0.18f };
            shockRingInner.lifeTimeMin = 0.20f;
            shockRingInner.lifeTimeMax = 0.25f;
            shockRingInner.startScaleMin = { 0.25f, 0.25f, 0.25f };
            shockRingInner.startScaleMax = { 0.30f, 0.30f, 0.30f };
            shockRingInner.endScaleMin = { 0.95f, 0.95f, 0.95f };
            shockRingInner.endScaleMax = { 1.10f, 1.10f, 1.10f };
            shockRingInner.angularVelocityMin = { 0.0f, 0.0f, 4.0f };
            shockRingInner.angularVelocityMax = { 0.0f, 0.0f, 6.0f };
            shockRingInner.velocityMin = { 0.0f, 0.0f, 4.2f };
            shockRingInner.velocityMax = { 0.0f, 0.0f, 5.2f };
            shockRingInner.startColorMin = { 1.00f, 1.50f, 1.85f, 1.0f };
            shockRingInner.startColorMax = { 1.30f, 1.70f, 2.00f, 1.0f };
            shockRingInner.endColorMin = { 0.25f, 0.65f, 1.0f, 0.0f };
            shockRingInner.endColorMax = { 0.45f, 0.85f, 1.0f, 0.0f };
            gpuParticle->RegisterEffectGroup("PlayerMelee", "PlayerMelee_ShockRing", "resources/textures/effects/Efect.png", shockRingInner, false, false, BlendMode::Add, GpuParticleManager::EffectType::Ring);

            // プレイヤー進行方向に面を向けて大きく広がる外周衝撃波リング（アウター）
            GpuParticleManager::EmitterConfig shockRingOuter{};
            shockRingOuter.count = 1;
            shockRingOuter.emitRangeMin = { 0.0f, 0.0f, 0.0f };
            shockRingOuter.emitRangeMax = { 0.0f, 0.0f, 0.05f };
            shockRingOuter.lifeTimeMin = 0.24f;
            shockRingOuter.lifeTimeMax = 0.30f;
            shockRingOuter.startScaleMin = { 0.35f, 0.35f, 0.35f };
            shockRingOuter.startScaleMax = { 0.42f, 0.42f, 0.42f };
            shockRingOuter.endScaleMin = { 1.35f, 1.35f, 1.35f };
            shockRingOuter.endScaleMax = { 1.55f, 1.55f, 1.55f };
            shockRingOuter.angularVelocityMin = { 0.0f, 0.0f, -5.0f };
            shockRingOuter.angularVelocityMax = { 0.0f, 0.0f, -3.0f };
            shockRingOuter.velocityMin = { 0.0f, 0.0f, 2.0f };
            shockRingOuter.velocityMax = { 0.0f, 0.0f, 2.8f };
            shockRingOuter.startColorMin = { 0.80f, 1.30f, 1.75f, 1.0f };
            shockRingOuter.startColorMax = { 1.10f, 1.50f, 1.95f, 1.0f };
            shockRingOuter.endColorMin = { 0.15f, 0.50f, 1.0f, 0.0f };
            shockRingOuter.endColorMax = { 0.30f, 0.65f, 1.0f, 0.0f };
            gpuParticle->RegisterEffectGroup("PlayerMelee", "PlayerMelee_ShockRingOuter", "resources/textures/effects/Efect.png", shockRingOuter, false, false, BlendMode::Add, GpuParticleManager::EffectType::Ring);

            // シリンダーで表現する、攻撃範囲内（emitPosから約1.2m以内）を飛ぶエネルギー球
            GpuParticleManager::EmitterConfig energySphere{};
            energySphere.count = 1;
            energySphere.emitRangeMin = { 0.0f, 0.0f, 0.0f };
            energySphere.emitRangeMax = { 0.0f, 0.0f, 0.05f };
            energySphere.lifeTimeMin = 0.20f;
            energySphere.lifeTimeMax = 0.22f;
            energySphere.rotateMin = { std::numbers::pi_v<float> * 0.5f, 0.0f, 0.0f };
            energySphere.rotateMax = { std::numbers::pi_v<float> * 0.5f, 0.0f, 0.0f };
            energySphere.startScaleMin = { 0.75f, 0.80f, 0.75f };
            energySphere.startScaleMax = { 0.85f, 0.90f, 0.85f };
            energySphere.endScaleMin = { 0.20f, 0.24f, 0.20f };
            energySphere.endScaleMax = { 0.26f, 0.30f, 0.26f };
            energySphere.velocityMin = { 0.0f, 0.0f, 5.5f };
            energySphere.velocityMax = { 0.0f, 0.0f, 6.5f };
            energySphere.startColorMin = { 1.35f, 1.70f, 2.00f, 1.0f };
            energySphere.startColorMax = { 1.60f, 1.85f, 2.00f, 1.0f };
            energySphere.endColorMin = { 0.30f, 0.75f, 1.00f, 0.0f };
            energySphere.endColorMax = { 0.45f, 0.85f, 1.00f, 0.0f };
            energySphere.uvScrollSpeed = { 0.0f, -2.5f };
            energySphere.drag = 4.0f;
            gpuParticle->RegisterEffectGroup("PlayerMelee", "PlayerMelee_EnergySphere", "resources/textures/effects/circle2.png", energySphere, false, false, BlendMode::Add, GpuParticleManager::EffectType::Cylinder);

            // 飛ぶ球の周囲を包んで攻撃範囲内を突き抜ける疾風シリンダー
            GpuParticleManager::EmitterConfig thrust{};
            thrust.count = 1;
            thrust.emitRangeMin = { 0.0f, 0.0f, 0.0f };
            thrust.emitRangeMax = { 0.0f, 0.0f, 0.05f };
            thrust.lifeTimeMin = 0.18f;
            thrust.lifeTimeMax = 0.22f;
            thrust.rotateMin = { std::numbers::pi_v<float> * 0.5f, 0.0f, 0.0f };
            thrust.rotateMax = { std::numbers::pi_v<float> * 0.5f, 0.0f, 0.0f };
            thrust.startScaleMin = { 0.55f, 0.70f, 0.55f };
            thrust.startScaleMax = { 0.65f, 0.85f, 0.65f };
            thrust.endScaleMin = { 0.25f, 0.35f, 0.25f };
            thrust.endScaleMax = { 0.32f, 0.45f, 0.32f };
            thrust.velocityMin = { 0.0f, 0.0f, 4.0f };
            thrust.velocityMax = { 0.0f, 0.0f, 5.0f };
            thrust.startColorMin = { 0.90f, 1.45f, 1.85f, 1.0f };
            thrust.startColorMax = { 1.20f, 1.65f, 2.00f, 1.0f };
            thrust.endColorMin = { 0.20f, 0.60f, 1.0f, 0.0f };
            thrust.endColorMax = { 0.35f, 0.75f, 1.0f, 0.0f };
            thrust.uvScrollSpeed = { 0.0f, -4.0f };
            thrust.flipUvY = true;
            thrust.drag = 4.5f;
            gpuParticle->RegisterEffectGroup("PlayerMelee", "PlayerMelee_ThrustCylinder", "resources/textures/effects/gradationLine.png", thrust, false, false, BlendMode::Add, GpuParticleManager::EffectType::Cylinder);

            // 攻撃範囲に沿って散る火花（速度ストレッチで細長く伸びる）
            GpuParticleManager::EmitterConfig sparks{};
            sparks.count = 20;
            sparks.emitRangeMin = { -0.15f, -0.15f, 0.0f };
            sparks.emitRangeMax = {  0.15f,  0.15f, 0.15f };
            sparks.lifeTimeMin = 0.20f;
            sparks.lifeTimeMax = 0.28f;
            sparks.startScaleMin = { 0.12f, 0.18f, 0.12f };
            sparks.startScaleMax = { 0.18f, 0.24f, 0.18f };
            sparks.endScaleMin = { 0.02f, 0.04f, 0.02f };
            sparks.endScaleMax = { 0.04f, 0.08f, 0.04f };
            sparks.velocityMin = { -2.4f, -2.0f, 4.5f };
            sparks.velocityMax = {  2.4f,  2.4f, 7.5f };
            sparks.startColorMin = { 1.40f, 1.10f, 0.45f, 1.0f };
            sparks.startColorMax = { 1.80f, 1.70f, 1.20f, 1.0f };
            sparks.endColorMin = { 1.00f, 0.55f, 0.15f, 0.0f };
            sparks.endColorMax = { 1.00f, 0.75f, 0.30f, 0.0f };
            sparks.drag = 7.5f;
            sparks.gravity = 2.0f;
            gpuParticle->RegisterEffectGroup("PlayerMelee", "PlayerMelee_SlashSparks", "resources/textures/effects/circle2.png", sparks, false, true, BlendMode::Add, GpuParticleManager::EffectType::Plane);
        }

        // 2.5. プレイヤーダッシュ＆スライディングエフェクト ("PlayerDash")
        {
            GpuParticleManager::EmitterConfig dashRing{};
            dashRing.count = 1;
            dashRing.emitRangeMin = { 0.0f, 0.0f, 0.0f };
            dashRing.emitRangeMax = { 0.0f, 0.0f, 0.05f };
            dashRing.lifeTimeMin = 0.16f;
            dashRing.lifeTimeMax = 0.22f;
            dashRing.startScaleMin = { 0.20f, 0.20f, 0.20f };
            dashRing.startScaleMax = { 0.26f, 0.26f, 0.26f };
            dashRing.endScaleMin = { 0.70f, 0.70f, 0.70f };
            dashRing.endScaleMax = { 0.85f, 0.85f, 0.85f };
            dashRing.velocityMin = { 0.0f, 0.0f, 1.5f };
            dashRing.velocityMax = { 0.0f, 0.0f, 2.5f };
            dashRing.startColorMin = { 0.80f, 1.35f, 1.85f, 0.90f };
            dashRing.startColorMax = { 1.00f, 1.55f, 2.00f, 0.95f };
            dashRing.endColorMin = { 0.20f, 0.60f, 1.00f, 0.0f };
            dashRing.endColorMax = { 0.35f, 0.75f, 1.00f, 0.0f };
            gpuParticle->RegisterEffectGroup("PlayerDash", "PlayerDash_Ring", "resources/textures/effects/Efect.png", dashRing, false, false, BlendMode::Add, GpuParticleManager::EffectType::Ring);

            GpuParticleManager::EmitterConfig dashSparks{};
            dashSparks.count = 8;
            dashSparks.emitRangeMin = { -0.15f, -0.10f, 0.0f };
            dashSparks.emitRangeMax = {  0.15f,  0.15f, 0.10f };
            dashSparks.lifeTimeMin = 0.16f;
            dashSparks.lifeTimeMax = 0.24f;
            dashSparks.startScaleMin = { 0.10f, 0.12f, 0.10f };
            dashSparks.startScaleMax = { 0.15f, 0.18f, 0.15f };
            dashSparks.endScaleMin = { 0.02f, 0.02f, 0.02f };
            dashSparks.endScaleMax = { 0.04f, 0.04f, 0.04f };
            dashSparks.velocityMin = { -0.8f, 0.2f, 2.5f };
            dashSparks.velocityMax = {  0.8f, 1.4f, 4.8f };
            dashSparks.startColorMin = { 1.00f, 1.50f, 1.90f, 1.0f };
            dashSparks.startColorMax = { 1.40f, 1.80f, 2.00f, 1.0f };
            dashSparks.endColorMin = { 0.25f, 0.70f, 1.00f, 0.0f };
            dashSparks.endColorMax = { 0.40f, 0.85f, 1.00f, 0.0f };
            dashSparks.drag = 5.0f;
            gpuParticle->RegisterEffectGroup("PlayerDash", "PlayerDash_Sparks", "resources/textures/effects/circle2.png", dashSparks, false, true, BlendMode::Add, GpuParticleManager::EffectType::Plane);
        }

        // 2.6. プレイヤーホバリングエフェクト ("PlayerHover")
        {
            GpuParticleManager::EmitterConfig hoverRing{};
            hoverRing.count = 1;
            hoverRing.emitRangeMin = { 0.0f, 0.0f, 0.0f };
            hoverRing.emitRangeMax = { 0.0f, 0.0f, 0.02f };
            hoverRing.lifeTimeMin = 0.12f;
            hoverRing.lifeTimeMax = 0.16f;
            hoverRing.startScaleMin = { 0.24f, 0.24f, 0.24f };
            hoverRing.startScaleMax = { 0.30f, 0.30f, 0.30f };
            hoverRing.endScaleMin = { 0.75f, 0.75f, 0.75f };
            hoverRing.endScaleMax = { 0.90f, 0.90f, 0.90f };
            hoverRing.velocityMin = { 0.0f, 0.0f, 3.2f };
            hoverRing.velocityMax = { 0.0f, 0.0f, 4.2f };
            hoverRing.startColorMin = { 0.65f, 1.40f, 1.85f, 0.90f };
            hoverRing.startColorMax = { 0.90f, 1.65f, 2.00f, 0.95f };
            hoverRing.endColorMin = { 0.15f, 0.65f, 1.00f, 0.0f };
            hoverRing.endColorMax = { 0.30f, 0.80f, 1.00f, 0.0f };
            gpuParticle->RegisterEffectGroup("PlayerHover", "PlayerHover_Ring", "resources/textures/effects/Efect.png", hoverRing, false, false, BlendMode::Add, GpuParticleManager::EffectType::Ring);

            GpuParticleManager::EmitterConfig hoverJet{};
            hoverJet.count = 6;
            hoverJet.emitRangeMin = { -0.18f, -0.18f, 0.0f };
            hoverJet.emitRangeMax = {  0.18f,  0.18f, 0.04f };
            hoverJet.lifeTimeMin = 0.10f;
            hoverJet.lifeTimeMax = 0.15f;
            hoverJet.startScaleMin = { 0.10f, 0.14f, 0.10f };
            hoverJet.startScaleMax = { 0.15f, 0.20f, 0.15f };
            hoverJet.endScaleMin = { 0.02f, 0.03f, 0.02f };
            hoverJet.endScaleMax = { 0.04f, 0.05f, 0.04f };
            hoverJet.velocityMin = { -0.6f, -0.6f, 4.5f };
            hoverJet.velocityMax = {  0.6f,  0.6f, 6.5f };
            hoverJet.startColorMin = { 0.90f, 1.55f, 1.95f, 1.0f };
            hoverJet.startColorMax = { 1.30f, 1.80f, 2.00f, 1.0f };
            hoverJet.endColorMin = { 0.20f, 0.70f, 1.00f, 0.0f };
            hoverJet.endColorMax = { 0.40f, 0.85f, 1.00f, 0.0f };
            hoverJet.drag = 3.0f;
            gpuParticle->RegisterEffectGroup("PlayerHover", "PlayerHover_Jet", "resources/textures/effects/circle2.png", hoverJet, false, true, BlendMode::Add, GpuParticleManager::EffectType::Plane);
        }

        // 2.7. プレイヤーダッシュ攻撃エフェクト ("PlayerDashAttack": オレンジ・ゴールド系)
        {
            GpuParticleManager::EmitterConfig dashAtkFlash{};
            dashAtkFlash.count = 1;
            dashAtkFlash.emitRangeMin = { 0.0f, 0.0f, 0.0f };
            dashAtkFlash.emitRangeMax = { 0.0f, 0.0f, 0.0f };
            dashAtkFlash.lifeTimeMin = 0.08f;
            dashAtkFlash.lifeTimeMax = 0.11f;
            dashAtkFlash.startScaleMin = { 0.85f, 0.85f, 0.85f };
            dashAtkFlash.startScaleMax = { 1.05f, 1.05f, 1.05f };
            dashAtkFlash.endScaleMin = { 0.10f, 0.10f, 0.10f };
            dashAtkFlash.endScaleMax = { 0.15f, 0.15f, 0.15f };
            dashAtkFlash.velocityMin = { 0.0f, 0.0f, 20.0f };
            dashAtkFlash.velocityMax = { 0.0f, 0.0f, 23.0f };
            dashAtkFlash.startColorMin = { 1.8f, 1.3f, 0.5f, 1.0f };
            dashAtkFlash.startColorMax = { 2.0f, 1.6f, 0.8f, 1.0f };
            dashAtkFlash.endColorMin = { 1.0f, 0.45f, 0.10f, 0.0f };
            dashAtkFlash.endColorMax = { 1.0f, 0.65f, 0.20f, 0.0f };
            gpuParticle->RegisterEffectGroup("PlayerDashAttack", "PlayerDashAttack_Flash", "resources/textures/effects/circle2.png", dashAtkFlash, true, false, BlendMode::Add, GpuParticleManager::EffectType::Plane);

            GpuParticleManager::EmitterConfig dashAtkRing{};
            dashAtkRing.count = 1;
            dashAtkRing.emitRangeMin = { 0.0f, 0.0f, 0.05f };
            dashAtkRing.emitRangeMax = { 0.0f, 0.0f, 0.12f };
            dashAtkRing.lifeTimeMin = 0.12f;
            dashAtkRing.lifeTimeMax = 0.16f;
            dashAtkRing.startScaleMin = { 0.35f, 0.35f, 0.35f };
            dashAtkRing.startScaleMax = { 0.42f, 0.42f, 0.42f };
            dashAtkRing.endScaleMin = { 1.10f, 1.10f, 1.10f };
            dashAtkRing.endScaleMax = { 1.35f, 1.35f, 1.35f };
            dashAtkRing.angularVelocityMin = { 0.0f, 0.0f, 5.0f };
            dashAtkRing.angularVelocityMax = { 0.0f, 0.0f, 8.0f };
            dashAtkRing.velocityMin = { 0.0f, 0.0f, 20.0f };
            dashAtkRing.velocityMax = { 0.0f, 0.0f, 24.0f };
            dashAtkRing.startColorMin = { 1.60f, 0.95f, 0.25f, 1.0f };
            dashAtkRing.startColorMax = { 2.00f, 1.35f, 0.45f, 1.0f };
            dashAtkRing.endColorMin = { 1.00f, 0.35f, 0.05f, 0.0f };
            dashAtkRing.endColorMax = { 1.00f, 0.55f, 0.15f, 0.0f };
            gpuParticle->RegisterEffectGroup("PlayerDashAttack", "PlayerDashAttack_ShockRing", "resources/textures/effects/Efect.png", dashAtkRing, false, false, BlendMode::Add, GpuParticleManager::EffectType::Ring);

            GpuParticleManager::EmitterConfig dashAtkThrust{};
            dashAtkThrust.count = 1;
            dashAtkThrust.emitRangeMin = { 0.0f, 0.0f, 0.0f };
            dashAtkThrust.emitRangeMax = { 0.0f, 0.0f, 0.05f };
            dashAtkThrust.lifeTimeMin = 0.10f;
            dashAtkThrust.lifeTimeMax = 0.14f;
            dashAtkThrust.rotateMin = { std::numbers::pi_v<float> * 0.5f, 0.0f, 0.0f };
            dashAtkThrust.rotateMax = { std::numbers::pi_v<float> * 0.5f, 0.0f, 0.0f };
            dashAtkThrust.startScaleMin = { 0.65f, 0.95f, 0.65f };
            dashAtkThrust.startScaleMax = { 0.78f, 1.15f, 0.78f };
            dashAtkThrust.endScaleMin = { 0.30f, 0.45f, 0.30f };
            dashAtkThrust.endScaleMax = { 0.40f, 0.55f, 0.40f };
            dashAtkThrust.velocityMin = { 0.0f, 0.0f, 21.0f };
            dashAtkThrust.velocityMax = { 0.0f, 0.0f, 25.0f };
            dashAtkThrust.startColorMin = { 1.60f, 1.05f, 0.30f, 1.0f };
            dashAtkThrust.startColorMax = { 2.00f, 1.40f, 0.55f, 1.0f };
            dashAtkThrust.endColorMin = { 1.00f, 0.40f, 0.10f, 0.0f };
            dashAtkThrust.endColorMax = { 1.00f, 0.60f, 0.20f, 0.0f };
            dashAtkThrust.uvScrollSpeed = { 0.0f, -6.0f };
            dashAtkThrust.flipUvY = true;
            dashAtkThrust.drag = 1.0f;
            gpuParticle->RegisterEffectGroup("PlayerDashAttack", "PlayerDashAttack_Thrust", "resources/textures/effects/gradationLine.png", dashAtkThrust, false, false, BlendMode::Add, GpuParticleManager::EffectType::Cylinder);

            GpuParticleManager::EmitterConfig dashAtkSparks{};
            dashAtkSparks.count = 10;
            dashAtkSparks.emitRangeMin = { -0.20f, -0.20f, 0.0f };
            dashAtkSparks.emitRangeMax = {  0.20f,  0.20f, 0.20f };
            dashAtkSparks.lifeTimeMin = 0.14f;
            dashAtkSparks.lifeTimeMax = 0.20f;
            dashAtkSparks.startScaleMin = { 0.12f, 0.20f, 0.12f };
            dashAtkSparks.startScaleMax = { 0.18f, 0.28f, 0.18f };
            dashAtkSparks.endScaleMin = { 0.02f, 0.04f, 0.02f };
            dashAtkSparks.endScaleMax = { 0.04f, 0.08f, 0.04f };
            dashAtkSparks.velocityMin = { -2.4f, -1.8f, 16.0f };
            dashAtkSparks.velocityMax = {  2.4f,  2.2f, 24.0f };
            dashAtkSparks.startColorMin = { 1.80f, 1.25f, 0.40f, 1.0f };
            dashAtkSparks.startColorMax = { 2.00f, 1.75f, 0.90f, 1.0f };
            dashAtkSparks.endColorMin = { 1.00f, 0.45f, 0.10f, 0.0f };
            dashAtkSparks.endColorMax = { 1.00f, 0.70f, 0.25f, 0.0f };
            dashAtkSparks.drag = 3.0f;
            dashAtkSparks.gravity = 1.0f;
            gpuParticle->RegisterEffectGroup("PlayerDashAttack", "PlayerDashAttack_Sparks", "resources/textures/effects/circle2.png", dashAtkSparks, false, true, BlendMode::Add, GpuParticleManager::EffectType::Plane);
        }

        // 3. 敵被弾エフェクト ("EnemyHit": シリンダー)
        {
            // 敵を縦に包んで広がる衝撃シリンダー
            GpuParticleManager::EmitterConfig hitAura{};
            hitAura.count = 1;
            hitAura.emitRangeMin = { 0.0f, -0.45f, 0.0f };
            hitAura.emitRangeMax = { 0.0f, -0.45f, 0.0f };
            hitAura.lifeTimeMin = 0.16f;
            hitAura.lifeTimeMax = 0.20f;
            hitAura.startScaleMin = { 0.70f, 0.90f, 0.70f };
            hitAura.startScaleMax = { 0.80f, 1.00f, 0.80f };
            hitAura.endScaleMin = { 1.45f, 1.50f, 1.45f };
            hitAura.endScaleMax = { 1.65f, 1.70f, 1.65f };
            hitAura.startColorMin = { 1.80f, 0.75f, 0.25f, 1.0f };
            hitAura.startColorMax = { 2.00f, 0.95f, 0.35f, 1.0f };
            hitAura.endColorMin = { 1.00f, 0.15f, 0.05f, 0.0f };
            hitAura.endColorMax = { 1.00f, 0.25f, 0.10f, 0.0f };
            hitAura.uvScrollSpeed = { 0.0f, -5.0f };
            hitAura.flipUvY = true;
            gpuParticle->RegisterEffectGroup("EnemyHit", "EnemyHit_AuraCylinder", "resources/textures/effects/gradationLine.png", hitAura, false, false, BlendMode::Add, GpuParticleManager::EffectType::Cylinder);

            // 被弾方向へ突き抜ける横シリンダー
            GpuParticleManager::EmitterConfig hitImpact{};
            hitImpact.count = 1;
            hitImpact.emitRangeMin = { 0.0f, 0.0f, -0.15f };
            hitImpact.emitRangeMax = { 0.0f, 0.0f,  0.00f };
            hitImpact.lifeTimeMin = 0.12f;
            hitImpact.lifeTimeMax = 0.16f;
            hitImpact.rotateMin = { std::numbers::pi_v<float> * 0.5f, 0.0f, 0.0f };
            hitImpact.rotateMax = { std::numbers::pi_v<float> * 0.5f, 0.0f, 0.0f };
            hitImpact.startScaleMin = { 0.45f, 0.85f, 0.45f };
            hitImpact.startScaleMax = { 0.55f, 0.95f, 0.55f };
            hitImpact.endScaleMin = { 0.95f, 1.35f, 0.95f };
            hitImpact.endScaleMax = { 1.10f, 1.50f, 1.10f };
            hitImpact.velocityMin = { 0.0f, 0.0f, 2.5f };
            hitImpact.velocityMax = { 0.0f, 0.0f, 3.5f };
            hitImpact.startColorMin = { 2.00f, 1.50f, 0.70f, 1.0f };
            hitImpact.startColorMax = { 2.00f, 1.70f, 0.95f, 1.0f };
            hitImpact.endColorMin = { 1.00f, 0.30f, 0.10f, 0.0f };
            hitImpact.endColorMax = { 1.00f, 0.45f, 0.15f, 0.0f };
            hitImpact.uvScrollSpeed = { 0.0f, -4.0f };
            hitImpact.drag = 4.0f;
            gpuParticle->RegisterEffectGroup("EnemyHit", "EnemyHit_ImpactCylinder", "resources/textures/effects/circle2.png", hitImpact, false, false, BlendMode::Add, GpuParticleManager::EffectType::Cylinder);
        }

        // 4. 弾のらせんシリンダーエフェクト ("BulletSpiral")
        {
            GpuParticleManager::EmitterConfig spiralCyl{};
            spiralCyl.count = 1;
            spiralCyl.emitRangeMin = { 0.0f, 0.0f, 0.0f };
            spiralCyl.emitRangeMax = { 0.0f, 0.0f, 0.0f };
            spiralCyl.lifeTimeMin = 0.09f;
            spiralCyl.lifeTimeMax = 0.12f;
            spiralCyl.rotateMin = { std::numbers::pi_v<float> * 0.5f, 0.0f, 0.0f };
            spiralCyl.rotateMax = { std::numbers::pi_v<float> * 0.5f, 0.0f, 0.0f };
            spiralCyl.startScaleMin = { 0.36f, 0.72f, 0.36f };
            spiralCyl.startScaleMax = { 0.42f, 0.80f, 0.42f };
            spiralCyl.endScaleMin = { 0.08f, 0.50f, 0.08f };
            spiralCyl.endScaleMax = { 0.12f, 0.60f, 0.12f };
            spiralCyl.velocityMin = { 0.0f, 0.0f, 2.2f };
            spiralCyl.velocityMax = { 0.0f, 0.0f, 2.8f };
            spiralCyl.startColorMin = { 0.75f, 1.65f, 2.00f, 1.0f };
            spiralCyl.startColorMax = { 1.10f, 1.85f, 2.00f, 1.0f };
            spiralCyl.endColorMin = { 0.15f, 0.55f, 1.00f, 0.0f };
            spiralCyl.endColorMax = { 0.25f, 0.70f, 1.00f, 0.0f };
            spiralCyl.uvScale = { 2.0f, 1.0f };
            spiralCyl.uvTwist = 2.0f;
            spiralCyl.uvScrollSpeed = { 6.0f, -2.0f };
            spiralCyl.useUvWrap = true;
            spiralCyl.drag = 3.0f;
            gpuParticle->RegisterEffectGroup("BulletSpiral", "BulletSpiral_Cylinder", "resources/textures/effects/gradationLine.png", spiralCyl, false, false, BlendMode::Add, GpuParticleManager::EffectType::Cylinder);
        }
    }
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

#ifdef USE_IMGUI
    EditorManager::GetInstance()->RegisterInspectorItem("SceneSettings", "GameScene Settings", "", [this]() {
        bool paused = IsEditorPaused();
        ImGui::Text("Time Status: %s", paused ? "[TIME FROZEN]" : "[RUNNING]");
        if (ImGui::Button(paused ? "Resume Time (F1)" : "Freeze Time (F1)")) {
            SetEditorPaused(!isEditorPaused_);
        }
        ImGui::SameLine();
        if (ImGui::Button("Step 1 Frame (F2)")) {
            RequestEditorStep();
        }
        ImGui::Separator();

        ImGui::SliderFloat3("Start", &(position_.x), 0.1f, 1000.0f);
        ImGui::DragFloat4("Rotate", &(rotation_.x));

        RailPath* currentStageRail = GetStageRaill();
        if (currentStageRail) {
            Vector3 point1_ = currentStageRail->GetPointPos(1);
            Vector3 point2_ = currentStageRail->GetPointPos(2);
            bool changed = false;
            if (ImGui::SliderFloat3("Point1", &(point1_.x), -10.0f, 10.0f)) {
                currentStageRail->SetPointPos(1, point1_);
                changed = true;
            }
            if (ImGui::SliderFloat3("Point2", &(point2_.x), -10.0f, 1000.0f)) {
                currentStageRail->SetPointPos(2, point2_);
                changed = true;
            }
            if (changed) {
                currentStageRail->Update();
            }
        }

        auto reloadStage = [this](const char* path) {
            enemies_.clear();
            enemySpawnTriggers_.clear();
            weaponDrops_.clear();
            boss_.reset();
            stageManager_->Load(path, activeCamera_,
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
                    AddEnemy(data.railPos, type, data.properties);
                }
            );
            RailPath* sRail = GetStageRaill();
            if (sRail && player_) {
                player_->SetRail(sRail);
                player_->SetRailPosition(stageManager_->GetPlayerSpawnRailPosition());
            }
            std::string pathStr(path);
            selectedStagePath_ = pathStr;
            isBossStage_ = (pathStr.find("ring_island.json") != std::string::npos ||
                            pathStr.find("stage2.json") != std::string::npos ||
                            pathStr.find("doc_boss_showcase.json") != std::string::npos);
            if (isBossStage_) {
                goal_.reset();
                boss_ = std::make_unique<Boss>();
                boss_->Initialize(this, activeCamera_);
            } else if (sRail && goal_) {
                goal_->SetRail(sRail);
                goal_->SetRailPosition(stageManager_->GetGoalRailPosition());
            }
            if (stageManager_->GetCameraRail() && cameraController_) {
                cameraController_->SetRailPath(stageManager_->GetCameraRail());
            }
            if (cameraController_) {
                cameraController_->SetStageRail(stageManager_->GetStageRail());
                cameraController_->SetTerrain(stageManager_->GetTerrain());
                cameraController_->SetAutoOffsetParams(
                    stageManager_->GetStageCameraDistance(),
                    stageManager_->GetStageCameraHeight()
                );
            }
        };

        if (ImGui::Button("Reload Test Stage (test_stage.json)")) {
            reloadStage("resources/stages/maps/test_stage.json");
        }
        if (ImGui::Button("Reload Stage (stage1.json)")) {
            reloadStage("resources/stages/maps/stage1.json");
        }
        if (ImGui::Button("Switch Camera")) {
            SetUsingDebugCamera(!isDebugCamera_);
        }

        const bool isCaptureShowcaseStage =
            (selectedStagePath_.find("doc_action_showcase.json") != std::string::npos ||
             selectedStagePath_.find("doc_boss_showcase.json") != std::string::npos);

        if (isCaptureShowcaseStage &&
            ImGui::CollapsingHeader("Slide Capture Studio (資料撮影モード)", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (ImGui::Button("Load Doc: Action (アクション撮影)")) {
                reloadStage("resources/stages/maps/doc_action_showcase.json");
                isFallDeathEnabled_ = false;
            }
            ImGui::SameLine();
            if (ImGui::Button("Load Doc: Boss (ボス布撮影)")) {
                reloadStage("resources/stages/maps/doc_boss_showcase.json");
                isFallDeathEnabled_ = false;
            }

            if (cameraController_) {
                if (ImGui::Button("P5 Before (固定カメラ / フレーミングOFF)")) {
                    lockDebugCameraForCapture_ = false;
                    SetUsingDebugCamera(false);
                    cameraController_->SetCameraMode(CameraController::CameraMode::RailCamera);
                    auto& cfg = cameraController_->GetConfig();
                    cfg.enemyFraming.enabled = false;
                    cfg.landingFraming.enabled = false;
                }
                ImGui::SameLine();
                if (ImGui::Button("P5 After (AutoOffset / フレーミングON)")) {
                    lockDebugCameraForCapture_ = false;
                    SetUsingDebugCamera(false);
                    cameraController_->SetCameraMode(CameraController::CameraMode::AutoOffset);
                    auto& cfg = cameraController_->GetConfig();
                    cfg.enemyFraming.enabled = true;
                    cfg.landingFraming.enabled = true;
                }
            }

            if (ImGui::Button("P6 3種曲線デバッグ俯瞰 (黄/緑/赤)")) {
                if (stageManager_) {
                    stageManager_->SetDebugDrawEnabled(true);
                }
                PrimitiveDrawer::GetInstance()->SetEnable(true);
                SetUsingDebugCamera(false);
                lockDebugCameraForCapture_ = true;
                captureCamTranslate_ = { -22.0f, 30.0f, 32.0f };
                captureCamRotate_ = { 0.73f, 1.45f, 0.0f };
            }
            ImGui::SameLine();
            if (stageManager_) {
                bool dbgDraw = stageManager_->IsDebugDrawEnabled();
                if (ImGui::Checkbox("Rail DebugDraw", &dbgDraw)) {
                    stageManager_->SetDebugDrawEnabled(dbgDraw);
                }
            }

            if (player_) {
                if (ImGui::Button("Warp Zone A (敵接近)")) {
                    SetUsingDebugCamera(false);
                    player_->SetRailPosition({ 0.18f, 0.5f });
                }
                ImGui::SameLine();
                if (ImGui::Button("Warp Zone B (3種曲線)")) {
                    player_->SetRailPosition({ 1.25f, 0.5f });
                }
                ImGui::SameLine();
                if (ImGui::Button("Warp Zone C (高所ジャンプ台)")) {
                    SetUsingDebugCamera(false);
                    player_->SetRailPosition({ 4.08f, 4.6f });
                }
            }

            if (boss_) {
                ImGui::Separator();
                ImGui::Text("P17 ボス布物理 3コマ撮影:");
                if (ImGui::Button("コマ1: 通常(閉)")) {
                    boss_->SetClothCoverOverride(true, false);
                }
                ImGui::SameLine();
                if (ImGui::Button("コマ2/3: スタン(開・上昇風)")) {
                    boss_->SetClothCoverOverride(true, true);
                }
                ImGui::SameLine();
                if (ImGui::Button("オーバーライド解除")) {
                    boss_->SetClothCoverOverride(false, false);
                }
                if (ImGui::Button("ボス布 正面アップカメラ")) {
                    SetUsingDebugCamera(false);
                    lockDebugCameraForCapture_ = true;
                    captureCamTranslate_ = { 0.0f, 4.2f, 12.5f };
                    captureCamRotate_ = { 0.10f, 3.14159f, 0.0f };
                }
            }

            ImGui::Separator();
            ImGui::Text("--- Auto Action & Screenshot (自動撮影) ---");
            if (ImGui::Button("[全自動] アクション7枚一括撮影")) {
                StartActionAutoCaptureSequence();
            }
            ImGui::SameLine();
            if (ImGui::Button("[全自動] ボス布3コマ一括撮影")) {
                StartBossAutoCaptureSequence();
            }
            if (!autoCaptureQueue_.empty()) {
                ImGui::SameLine();
                if (ImGui::Button("停止")) {
                    autoCaptureQueue_.clear();
                }
                const auto& cur = autoCaptureQueue_.front();
                ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
                    "実行中: %s (%d/%dF) [残%zu件]",
                    cur.label.c_str(), cur.elapsedFrames, cur.waitFrames, autoCaptureQueue_.size());
            }

            static int sCustomActionIdx = 1; // 1: ジャンプ
            static int sCustomWaitFrames = 18;
            static bool sCustomGameViewOnly = true;
            static char sCustomPathBuf[128] = "screenshots/custom_shot.png";
            static const char* kCustomActions[] = {
                "待機のみ (そのまま撮影)",
                "ジャンプ",
                "ホバー (ジャンプ→ホバー維持)",
                "スライド",
                "バックステップ",
                "攻撃",
                "ダッシュ攻撃",
                "ロケットパンチ発射",
                "ボス布オープン (上昇風)",
                "ボス布クローズ (通常)"
            };
            ImGui::Combo("自動アクション", &sCustomActionIdx, kCustomActions, IM_ARRAYSIZE(kCustomActions));
            ImGui::DragInt("撮影まで待機 (Frame)", &sCustomWaitFrames, 1.0f, 1, 240);
            ImGui::Checkbox("ゲーム画面のみ撮影 (OFFでImGui込み)", &sCustomGameViewOnly);
            ImGui::InputText("保存先PNG", sCustomPathBuf, sizeof(sCustomPathBuf));
            if (ImGui::Button("指定アクション実行 -> 自動スクショ")) {
                EnqueueCustomActionCapture(sCustomActionIdx, sCustomWaitFrames, std::string(sCustomPathBuf), sCustomGameViewOnly);
            }
            const std::string& lastShot = DXCommon::GetInstance()->GetLastScreenshotPath();
            if (!lastShot.empty()) {
                ImGui::Text("最終保存: %s", lastShot.c_str());
            }
        }
        ImGui::Checkbox("Enable Fall Death", &isFallDeathEnabled_);
        ImGui::DragFloat("Fall Limit Y", &fallLimit_, 0.5f, -50.0f, 10.0f);
        if (player_ && ImGui::Button("Reset to Normal State")) {
            player_->ChangeState(PlayerStateFactory::CreateState(PlayerFormType::Normal));
        }

        ImGui::Separator();
        ImGui::Text("--- Add Enemy ---");
        static int sAddEnemyTypeIdx = 6; // デフォルト: Melee
        static float sAddEnemyDistOffset = 6.0f;
        static float sAddEnemyHeightOffset = 0.0f;
        static const char* kAddEnemyTypeNames[] = {
            "Normal", "Bound", "Chase", "Hover", "Shield", "Cannon", "Melee"
        };
        static const Enemy::EnemyType kAddEnemyTypes[] = {
            Enemy::EnemyType::Normal,
            Enemy::EnemyType::Bound,
            Enemy::EnemyType::Chase,
            Enemy::EnemyType::Hover,
            Enemy::EnemyType::Shield,
            Enemy::EnemyType::Cannon,
            Enemy::EnemyType::Melee
        };
        auto drawAddEnemyControls = [this]() {
            ImGui::Combo("Enemy Type", &sAddEnemyTypeIdx, kAddEnemyTypeNames, IM_ARRAYSIZE(kAddEnemyTypeNames));
            ImGui::DragFloat("Distance from Player (m)", &sAddEnemyDistOffset, 0.5f, -30.0f, 30.0f, "%.1f m");
            ImGui::DragFloat("Height Offset (m)", &sAddEnemyHeightOffset, 0.1f, -5.0f, 10.0f, "%.1f m");
            if (ImGui::Button("Add Enemy") && player_) {
                float spawnProgress = player_->GetRailProgress();
                if (RailPath* rail = GetStageRaill()) {
                    float targetDist = player_->GetCurrentDistance() + sAddEnemyDistOffset;
                    spawnProgress = rail->GetTFromDistance(targetDist);
                }
                float spawnY = player_->GetWorldPosition().y + sAddEnemyHeightOffset;
                AddEnemy({ spawnProgress, spawnY }, kAddEnemyTypes[sAddEnemyTypeIdx]);
            }
        };
        drawAddEnemyControls();

        if (player_) {
            ImGui::Separator();
            ImGui::Text("--- Action Debug ---");
            auto currentState = player_->GetState();
            if (currentState) {
                ImGui::Text("State Name: %s", currentState->GetName());
                auto moveAction = currentState->GetMoveAction();
                auto jumpAction = currentState->GetJumpAction();
                auto attackAction = currentState->GetAttackAction_();
                auto shootAction = currentState->GetShootAction();
                ImGui::Text("MoveAction: %s", moveAction ? "Available" : "Null");
                ImGui::Text("JumpAction: %s", jumpAction ? "Available" : "Null");
                ImGui::Text("AttackAction: %s", attackAction ? "Available" : "Null");
                ImGui::Text("ShootAction: %s", shootAction ? "Available" : "Null");
                if (ImGui::Button("Test: Execute Move Action") && moveAction) {
                    moveAction->Execute(player_.get());
                }
                if (ImGui::Button("Test: Execute Shoot Action") && shootAction) {
                    shootAction->Execute(player_.get());
                }
            }
        }
    });

    RailPath* currentStageRail = GetStageRaill();
    if (currentStageRail) {
        EditorManager::GetInstance()->RegisterInspectorItem("RailPath", "Stage Rail", "Stage", [currentStageRail]() {
            static float r = 20.0f;
            static float hScale = 0.5522f;
            ImGui::Text("Point Count: %zu", currentStageRail->GetPointCount());
            ImGui::Text("Interpolation Mode Switch:");
            if (ImGui::Button("All Linear (Straight)")) {
                currentStageRail->SetAllInterpolationType(RailPath::InterpolationType::Linear);
                currentStageRail->Update();
            }
            ImGui::SameLine();
            if (ImGui::Button("All Bezier (Smooth)")) {
                currentStageRail->SetAllInterpolationType(RailPath::InterpolationType::Bezier);
                currentStageRail->Update();
            }
            ImGui::SameLine();
            if (ImGui::Button("All CatmullRom")) {
                currentStageRail->SetAllInterpolationType(RailPath::InterpolationType::CatmullRom);
                currentStageRail->Update();
            }
            ImGui::Separator();
            ImGui::Text("Circle Preset Test:");
            if (ImGui::SliderFloat("Radius", &r, 5.0f, 50.0f) || ImGui::SliderFloat("Handle Scale", &hScale, 0.1f, 1.0f)) {
                currentStageRail->Initialize();
                float h = r * hScale;
                currentStageRail->AddBezierPoint({ 0, 0,  r }, { -h, 0, 0 }, { h, 0, 0 });
                currentStageRail->AddBezierPoint({ r, 0, 0 }, { 0, 0,  h }, { 0, 0, -h });
                currentStageRail->AddBezierPoint({ 0, 0, -r }, { h, 0, 0 }, { -h, 0, 0 });
                currentStageRail->AddBezierPoint({ -r, 0, 0 }, { 0, 0, -h }, { 0, 0,  h });
                currentStageRail->Update();
            }
        });
    }

    if (IsHitStopActive()) {
        EditorManager::GetInstance()->RegisterSection("HitStop", "Hit Stop Debug", [this]() {
            ImGui::Text("Hit Stop Remaining Time: %.2f seconds", stopTimer_);
            ImGui::ProgressBar(stopTimer_ / 0.1f, ImVec2(0, 0), "Hit Stop Progress");
        });
    }

    // 待機中のエネミー出現イベントをHierarchyのEnemiesグループに登録
    EditorManager::GetInstance()->RegisterInspectorItem("AddEnemyTool", "[+ Add Enemy]", "Enemies", [this]() {
        static int sToolEnemyTypeIdx = 6; // デフォルト: Melee
        static float sToolDistOffset = 6.0f;
        static float sToolHeightOffset = 0.0f;
        static const char* kToolEnemyTypeNames[] = {
            "Normal", "Bound", "Chase", "Hover", "Shield", "Cannon", "Melee"
        };
        static const Enemy::EnemyType kToolEnemyTypes[] = {
            Enemy::EnemyType::Normal,
            Enemy::EnemyType::Bound,
            Enemy::EnemyType::Chase,
            Enemy::EnemyType::Hover,
            Enemy::EnemyType::Shield,
            Enemy::EnemyType::Cannon,
            Enemy::EnemyType::Melee
        };

        ImGui::Text("Spawn a new enemy on the stage rail");
        ImGui::Separator();
        ImGui::Combo("Enemy Type", &sToolEnemyTypeIdx, kToolEnemyTypeNames, IM_ARRAYSIZE(kToolEnemyTypeNames));
        ImGui::DragFloat("Distance from Player (m)", &sToolDistOffset, 0.5f, -30.0f, 30.0f, "%.1f m");
        ImGui::DragFloat("Height Offset (m)", &sToolHeightOffset, 0.1f, -5.0f, 10.0f, "%.1f m");

        if (ImGui::Button("Add Enemy") && player_) {
            float spawnProgress = player_->GetRailProgress();
            if (RailPath* rail = GetStageRaill()) {
                float targetDist = player_->GetCurrentDistance() + sToolDistOffset;
                spawnProgress = rail->GetTFromDistance(targetDist);
            }
            float spawnY = player_->GetWorldPosition().y + sToolHeightOffset;
            AddEnemy({ spawnProgress, spawnY }, kToolEnemyTypes[sToolEnemyTypeIdx]);
        }
    });

    for (size_t i = 0; i < enemySpawnTriggers_.size(); ++i) {
        const auto& trigger = enemySpawnTriggers_[i];
        if (trigger.hasSpawned) {
            continue;
        }
        const char* typeName = "Normal";
        switch (trigger.enemyType) {
        case Enemy::EnemyType::Bound:  typeName = "Bound";  break;
        case Enemy::EnemyType::Chase:  typeName = "Chase";  break;
        case Enemy::EnemyType::Hover:  typeName = "Hover";  break;
        case Enemy::EnemyType::Shield: typeName = "Shield"; break;
        case Enemy::EnemyType::Cannon: typeName = "Cannon"; break;
        case Enemy::EnemyType::Melee:  typeName = "Melee";  break;
        default: break;
        }
        std::string spawnerId = std::format("EnemySpawner_{}", i);
        std::string spawnerLabel = std::format("[Wait #{}] {} (t={:.2f})", i, typeName, trigger.railPos.x);
        EditorManager::GetInstance()->RegisterInspectorItem(spawnerId, spawnerLabel, "Enemies", [this, i, typeName]() {
            if (i >= enemySpawnTriggers_.size()) return;
            auto& t = enemySpawnTriggers_[i];
            ImGui::Text("Enemy Type: %s", typeName);
            ImGui::Text("Status: %s", t.hasSpawned ? "Spawned" : "Waiting");
            ImGui::Separator();
            ImGui::DragFloat("Rail Progress (X)", &t.railPos.x, 0.005f, 0.0f, 1.0f);
            ImGui::DragFloat("Height (Y)", &t.railPos.y, 0.1f);
            ImGui::DragFloat("Trigger Distance", &t.triggerDistance, 0.5f, 1.0f, 100.0f);
            if (!t.hasSpawned && ImGui::Button("Spawn Now")) {
                AddEnemy(t.railPos, t.enemyType, t.properties);
                t.hasSpawned = true;
            }
        });
    }

    // シーン内3Dオブジェクトをテンプレート経由で登録
    EditorManager::GetInstance()->RegisterInstance("GameBoxObject", "Box Object", "Scene Objects", boxObject_.get());
    EditorManager::GetInstance()->RegisterInstance("GameTestGround", "Test Ground", "Scene Objects", testGround_.get());

    // プレイヤーの使い捨て武器デバッグUIをエディター(Debug Tools の Player タブ & Inspector)に統合
    if (player_) {
        EditorManager::GetInstance()->RegisterSection("Player", "Disposable Weapon", [this]() {
            if (player_) {
                player_->DrawDisposableWeaponDebugUI();
            }
        });
        EditorManager::GetInstance()->RegisterInspectorItem("GamePlayer", "Player", "Scene Objects", [this]() {
            if (player_) {
                ImGui::Text("--- Disposable Weapon ---");
                player_->DrawDisposableWeaponDebugUI();
            }
        });
    }

    EditorManager::GetInstance()->RegisterSection("PG4", "FixedSlot & StageSpawner", [this]() {
        DrawPG4FixedSlotSpawnerDebugUI();
    });
#endif

    // デバッグカメラ・メインカメラの更新（時止め中もデバッグカメラで周囲を観察可能）
    if (!lockDebugCameraForCapture_) {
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

    // 撮影用固定カメラが有効な場合は Main カメラを直接上書き（Terrain/StageBlock/PrimitiveDrawer 全員を同一俯瞰視点に統一）
    if (lockDebugCameraForCapture_ && cameraMap_.count("Main") && cameraMap_["Main"]) {
        cameraMap_["Main"]->SetTranslate(captureCamTranslate_);
        cameraMap_["Main"]->SetRotate(captureCamRotate_);
        cameraMap_["Main"]->Update();
    }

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
GameScene::GameScene() = default;

GameScene::~GameScene() = default;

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

void GameScene::RecordSpawnEvent(const std::string& kind, float posX, float posY) {
    SpawnRecord record = stageSpawner_.CreateDefault<SpawnRecord>();
    record.kind = kind;
    record.posX = posX;
    record.posY = posY;

    if (recentSpawnSlot_.IsFull()) {
        recentSpawnSlot_.Remove(nextOverwriteSlot_);
        nextOverwriteSlot_ = (nextOverwriteSlot_ + 1) % recentSpawnSlot_.GetCapacity();
    }
    recentSpawnSlot_.Add(record);
}

void GameScene::DrawPG4FixedSlotSpawnerDebugUI() {
#ifdef USE_IMGUI
    ImGui::Text("=== 1. GameScene Integration (Live) ===");
    ImGui::Text("Total Spawned (Enemy + Bullet): %d", stageSpawner_.GetTotalSpawned());
    ImGui::Text("Recent Slot Used: %zu / %zu (IsFull: %s)",
                recentSpawnSlot_.GetUsedCount(),
                recentSpawnSlot_.GetCapacity(),
                recentSpawnSlot_.IsFull() ? "true" : "false");

    if (ImGui::Button("Reset Live Counter & Slots")) {
        stageSpawner_.ResetCount();
        for (std::size_t i = 0; i < recentSpawnSlot_.GetCapacity(); ++i) {
            recentSpawnSlot_.Remove(i);
        }
        nextOverwriteSlot_ = 0;
    }

    for (std::size_t i = 0; i < recentSpawnSlot_.GetCapacity(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (recentSpawnSlot_.IsUsed(i)) {
            const SpawnRecord& rec = recentSpawnSlot_.Get(i);
            ImGui::Text("[%zu] %s (x=%.2f, y=%.2f)", i, rec.kind.c_str(), rec.posX, rec.posY);
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove")) {
                recentSpawnSlot_.Remove(i);
            }
        } else {
            ImGui::TextDisabled("[%zu] <Empty>", i);
        }
        ImGui::PopID();
    }

    ImGui::Separator();
    ImGui::Text("=== 2. PG4 Assignment Sandbox ===");

    struct DebugItem {
        std::string name{"Potion"};
        std::int32_t heal = 50;
    };
    struct DebugBullet {
        float x = 0.0f;
        float y = 0.0f;
    };

    static StageSpawner testSpawner{};
    static FixedSlot<DebugItem, 4> testItemSlot{};
    static FixedSlot<DebugBullet, 8> testBulletSlot{};
    static std::int32_t lastItemIdx = -1;
    static std::int32_t lastBulletIdx = -1;

    ImGui::Text("Sandbox Total Spawned: %d", testSpawner.GetTotalSpawned());
    if (ImGui::Button("SpawnInto<DebugItem, 4>")) {
        lastItemIdx = testSpawner.SpawnInto(testItemSlot);
    }
    ImGui::SameLine();
    if (ImGui::Button("SpawnInto<DebugBullet, 8>")) {
        lastBulletIdx = testSpawner.SpawnInto(testBulletSlot);
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset Sandbox")) {
        testSpawner.ResetCount();
        for (std::size_t i = 0; i < testItemSlot.GetCapacity(); ++i) testItemSlot.Remove(i);
        for (std::size_t i = 0; i < testBulletSlot.GetCapacity(); ++i) testBulletSlot.Remove(i);
        lastItemIdx = -1;
        lastBulletIdx = -1;
    }

    ImGui::Text("Item Slot: %zu / %zu (IsFull: %s, LastIdx: %d)",
                testItemSlot.GetUsedCount(),
                testItemSlot.GetCapacity(),
                testItemSlot.IsFull() ? "true" : "false",
                lastItemIdx);
    for (std::size_t i = 0; i < testItemSlot.GetCapacity(); ++i) {
        ImGui::PushID(100 + static_cast<int>(i));
        if (testItemSlot.IsUsed(i)) {
            const DebugItem& item = testItemSlot.Get(i);
            ImGui::Text("  [%zu] %s (heal=%d)", i, item.name.c_str(), item.heal);
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove")) {
                testItemSlot.Remove(i);
            }
        } else {
            ImGui::TextDisabled("  [%zu] <Empty>", i);
        }
        ImGui::PopID();
    }

    ImGui::Text("Bullet Slot: %zu / %zu (IsFull: %s, LastIdx: %d)",
                testBulletSlot.GetUsedCount(),
                testBulletSlot.GetCapacity(),
                testBulletSlot.IsFull() ? "true" : "false",
                lastBulletIdx);
    for (std::size_t i = 0; i < testBulletSlot.GetCapacity(); ++i) {
        ImGui::PushID(200 + static_cast<int>(i));
        if (testBulletSlot.IsUsed(i)) {
            const DebugBullet& bullet = testBulletSlot.Get(i);
            ImGui::Text("  [%zu] Bullet(%.1f, %.1f)", i, bullet.x, bullet.y);
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove")) {
                testBulletSlot.Remove(i);
            }
        } else {
            ImGui::TextDisabled("  [%zu] <Empty>", i);
        }
        ImGui::PopID();
    }
#endif
}

void GameScene::ReloadStageForCapture(const char* path) {
    if (!stageManager_ || !path) {
        return;
    }
    enemies_.clear();
    enemySpawnTriggers_.clear();
    weaponDrops_.clear();
    boss_.reset();
    stageManager_->Load(path, activeCamera_,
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
            AddEnemy(data.railPos, type, data.properties);
        }
    );
    RailPath* sRail = GetStageRaill();
    if (sRail && player_) {
        player_->SetRail(sRail);
        player_->SetRailPosition(stageManager_->GetPlayerSpawnRailPosition());
    }
    std::string pathStr(path);
    selectedStagePath_ = pathStr;
    isBossStage_ = (pathStr.find("ring_island.json") != std::string::npos ||
                    pathStr.find("stage2.json") != std::string::npos ||
                    pathStr.find("doc_boss_showcase.json") != std::string::npos);
    if (isBossStage_) {
        goal_.reset();
        boss_ = std::make_unique<Boss>();
        boss_->Initialize(this, activeCamera_);
    } else if (sRail && goal_) {
        goal_->SetRail(sRail);
        goal_->SetRailPosition(stageManager_->GetGoalRailPosition());
    }
    if (stageManager_->GetCameraRail() && cameraController_) {
        cameraController_->SetRailPath(stageManager_->GetCameraRail());
    }
    if (cameraController_) {
        cameraController_->SetStageRail(stageManager_->GetStageRail());
        cameraController_->SetTerrain(stageManager_->GetTerrain());
        cameraController_->SetAutoOffsetParams(
            stageManager_->GetStageCameraDistance(),
            stageManager_->GetStageCameraHeight()
        );
    }
}

void GameScene::UpdateAutoCapture() {
    if (autoCaptureQueue_.empty()) {
        return;
    }
    // 直前のスクショ保存が完了するまで待機
    if (DXCommon::GetInstance()->IsScreenshotPending()) {
        return;
    }

    AutoCaptureStep& step = autoCaptureQueue_.front();
    // すでに撮影を要求済みで、保存が完了していたらここで次ステップへ進む（1フレームズレ防止）
    if (step.captureRequested) {
        autoCaptureQueue_.pop_front();
        return;
    }

    if (!step.started) {
        if (step.onStart) {
            step.onStart();
        }
        step.started = true;
    }
    if (step.onTick) {
        step.onTick();
    }
    ++step.elapsedFrames;

    if (step.elapsedFrames >= step.waitFrames) {
        if (!step.outputPath.empty()) {
            DXCommon::GetInstance()->RequestScreenshot(step.outputPath, step.gameViewOnly);
            step.captureRequested = true;
        } else {
            autoCaptureQueue_.pop_front();
        }
    }
}

void GameScene::StartActionAutoCaptureSequence() {
    autoCaptureQueue_.clear();
    isFallDeathEnabled_ = false;

    // 1. P5 Before (固定カメラ / フレーミングOFF)
    {
        AutoCaptureStep s{};
        s.label = "01_p5_before";
        s.waitFrames = 35;
        s.outputPath = "screenshots/01_p5_before.png";
        s.onStart = [this]() {
            ReloadStageForCapture("resources/stages/maps/doc_action_showcase.json");
            if (stageManager_) stageManager_->SetDebugDrawEnabled(false);
            PrimitiveDrawer::GetInstance()->SetEnable(false);
            lockDebugCameraForCapture_ = false;
            SetUsingDebugCamera(false);
            if (player_) player_->SetRailPosition({ 0.18f, 0.5f });
            if (cameraController_) {
                cameraController_->SetCameraMode(CameraController::CameraMode::RailCamera);
                auto& cfg = cameraController_->GetConfig();
                cfg.enemyFraming.enabled = false;
                cfg.landingFraming.enabled = false;
            }
        };
        autoCaptureQueue_.push_back(std::move(s));
    }

    // 2. P5 After (AutoOffset / フレーミングON)
    {
        AutoCaptureStep s{};
        s.label = "02_p5_after";
        s.waitFrames = 55;
        s.outputPath = "screenshots/02_p5_after.png";
        s.onStart = [this]() {
            lockDebugCameraForCapture_ = false;
            SetUsingDebugCamera(false);
            if (player_) player_->SetRailPosition({ 0.18f, 0.5f });
            if (cameraController_) {
                cameraController_->SetCameraMode(CameraController::CameraMode::AutoOffset);
                auto& cfg = cameraController_->GetConfig();
                cfg.enemyFraming.enabled = true;
                cfg.landingFraming.enabled = true;
            }
        };
        autoCaptureQueue_.push_back(std::move(s));
    }

    // 3. P6 レール3種曲線デバッグ俯瞰（立体リボン強調表示）
    {
        AutoCaptureStep s{};
        s.label = "03_p6_rail_3curves";
        s.waitFrames = 15;
        s.outputPath = "screenshots/03_p6_rail_3curves.png";
        s.onStart = [this]() {
            if (stageManager_) stageManager_->SetDebugDrawEnabled(true);
            PrimitiveDrawer::GetInstance()->SetEnable(true);
            SetUsingDebugCamera(false);
            lockDebugCameraForCapture_ = true;
            captureCamTranslate_ = { -22.0f, 30.0f, 32.0f };
            captureCamRotate_ = { 0.73f, 1.45f, 0.0f };
        };
        autoCaptureQueue_.push_back(std::move(s));
    }

    // 4. P8/P9 敵接近フレーミング
    {
        AutoCaptureStep s{};
        s.label = "04_p8_enemy_framing";
        s.waitFrames = 45;
        s.outputPath = "screenshots/04_p8_enemy_framing.png";
        s.onStart = [this]() {
            lockDebugCameraForCapture_ = false;
            if (stageManager_) stageManager_->SetDebugDrawEnabled(false);
            PrimitiveDrawer::GetInstance()->SetEnable(false);
            SetUsingDebugCamera(false);
            if (player_) player_->SetRailPosition({ 0.28f, 0.5f });
        };
        autoCaptureQueue_.push_back(std::move(s));
    }

    // 7. P14 実機アクション（誘導ロケットパンチ発射：Zone Aの敵の前で階段ワープ前に撮影）
    {
        AutoCaptureStep s{};
        s.label = "07_p14_action_rocket";
        s.waitFrames = 26;
        s.outputPath = "screenshots/07_p14_action_rocket.png";
        auto fired = std::make_shared<bool>(false);
        auto tickCount = std::make_shared<int>(0);
        s.onStart = [this, fired, tickCount]() {
            *fired = false;
            *tickCount = 0;
            lockDebugCameraForCapture_ = false;
            PrimitiveDrawer::GetInstance()->SetEnable(false);
            SetUsingDebugCamera(false);
            if (player_) {
                player_->SetRailPosition({ 0.26f, 0.5f });
                player_->SetFacingDirection(1);
                player_->SetVelocity({ 0.0f, 0.0f, 0.0f });
                player_->TransitionBehavior(BehaviorType::Root);
            }
        };
        s.onTick = [this, fired, tickCount]() {
            if (!player_) return;
            ++(*tickCount);
            // カメラが安定してから前方の敵へ誘導ロケットパンチを発射し、飛行中(8F後)を撮影
            if (*tickCount == 18 && !(*fired)) {
                player_->SetFacingDirection(1);
                player_->AcquireDisposableWeapon(PlayerDisposableWeaponType::RocketPunchMissile, 1);
                player_->UseDisposableWeapon();
                *fired = true;
            }
        };
        autoCaptureQueue_.push_back(std::move(s));
    }

    // 5. P9 高所ジャンプ（高台上面でカメラ追従後に正規ジャンプで飛び出し、空中＆着地点フレーミング発動中を撮影）
    {
        AutoCaptureStep s{};
        s.label = "05_p9_high_jump";
        s.waitFrames = 44;
        s.outputPath = "screenshots/05_p9_high_jump.png";
        auto jumped = std::make_shared<bool>(false);
        auto tickCount = std::make_shared<int>(0);
        s.onStart = [this, jumped, tickCount]() {
            *jumped = false;
            *tickCount = 0;
            lockDebugCameraForCapture_ = false;
            SetUsingDebugCamera(false);
            if (player_) {
                player_->SetRailPosition({ 4.10f, 5.0f });
                player_->SetVelocity({ 0.0f, -1.0f, 0.0f });
                player_->TransitionBehavior(BehaviorType::Root);
            }
        };
        s.onTick = [this, jumped, tickCount]() {
            if (!player_) return;
            ++(*tickCount);
            // 最初の22フレームはカメラが高台側面へ回り込むのを待機
            if (*tickCount < 22) {
                return;
            }
            if (!(*jumped) && player_->IsGround()) {
                player_->Jump();
                *jumped = true;
            }
            player_->MoveAtSpeed(6.5f);
        };
        autoCaptureQueue_.push_back(std::move(s));
    }

    // 6. P14 実機アクション（ホバー：開けた直線で正規ジャンプ→JumpHold継続でホバー発動中を撮影）
    {
        AutoCaptureStep s{};
        s.label = "06_p14_action_hover";
        s.waitFrames = 38;
        s.outputPath = "screenshots/06_p14_action_hover.png";
        auto jumped = std::make_shared<bool>(false);
        s.onStart = [this, jumped]() {
            *jumped = false;
            lockDebugCameraForCapture_ = false;
            SetUsingDebugCamera(false);
            if (player_) {
                // 高台ブロック(Z=75..81)から十分離れた開けた直線(Z≈88)で撮影
                player_->SetRailPosition({ 4.55f, 0.5f });
                player_->SetVelocity({ 0.0f, -1.0f, 0.0f });
                player_->TransitionBehavior(BehaviorType::Root);
            }
        };
        s.onTick = [this, jumped]() {
            if (!player_) return;
            if (!(*jumped) && player_->IsGround()) {
                player_->Jump();
                *jumped = true;
            }
            player_->MoveAtSpeed(4.5f);
            if (*jumped) {
                if (IPlayerState* st = player_->GetState()) {
                    JumpHoldCommand holdCmd;
                    st->HandleInput(player_.get(), &holdCmd);
                }
            }
        };
        autoCaptureQueue_.push_back(std::move(s));
    }
}

void GameScene::StartBossAutoCaptureSequence() {
    autoCaptureQueue_.clear();
    isFallDeathEnabled_ = false;

    // 1. P17 コマ1: 通常時（閉）
    {
        AutoCaptureStep s{};
        s.label = "08_p17_boss_closed";
        s.waitFrames = 45;
        s.outputPath = "screenshots/08_p17_boss_closed.png";
        s.onStart = [this]() {
            ReloadStageForCapture("resources/stages/maps/doc_boss_showcase.json");
            SetUsingDebugCamera(true);
            if (cameraMap_.count("Debug") && cameraMap_["Debug"]) {
                cameraMap_["Debug"]->SetTranslate({ 0.0f, 4.2f, 12.5f });
                cameraMap_["Debug"]->SetRotate({ 0.10f, 3.14159f, 0.0f });
            }
            if (boss_) boss_->SetClothCoverOverride(true, false);
        };
        autoCaptureQueue_.push_back(std::move(s));
    }

    // 2. P17 コマ2: スタン直後（上昇風でめくれ始め）
    {
        AutoCaptureStep s{};
        s.label = "09_p17_boss_opening";
        s.waitFrames = 18;
        s.outputPath = "screenshots/09_p17_boss_opening.png";
        s.onStart = [this]() {
            if (boss_) boss_->SetClothCoverOverride(true, true);
        };
        autoCaptureQueue_.push_back(std::move(s));
    }

    // 3. P17 コマ3: 完全露出
    {
        AutoCaptureStep s{};
        s.label = "10_p17_boss_exposed";
        s.waitFrames = 45;
        s.outputPath = "screenshots/10_p17_boss_exposed.png";
        s.onStart = [this]() {
            if (boss_) boss_->SetClothCoverOverride(true, true);
        };
        autoCaptureQueue_.push_back(std::move(s));
    }
}

void GameScene::EnqueueCustomActionCapture(int actionIdx, int waitFrames, const std::string& outputPath, bool gameViewOnly) {
    AutoCaptureStep s{};
    s.label = "CustomAction_" + std::to_string(actionIdx);
    s.waitFrames = (std::max)(1, waitFrames);
    s.gameViewOnly = gameViewOnly;
    s.outputPath = outputPath.empty() ? "screenshots/custom_shot.png" : outputPath;
    s.onStart = [this, actionIdx]() {
        switch (actionIdx) {
        case 0: // 待機のみ
            break;
        case 1: // ジャンプ
            if (player_) {
                player_->Jump();
            }
            break;
        case 2: // ホバー（正規ジャンプで離陸し、onTickのJumpHoldCommand継続でホバー遷移）
            if (player_) {
                player_->Jump();
            }
            break;
        case 3: // スライド
            if (player_) player_->TransitionBehavior(BehaviorType::Slide);
            break;
        case 4: // バックステップ
            if (player_) player_->TransitionBehavior(BehaviorType::BackStep);
            break;
        case 5: // 攻撃
            if (player_) player_->TransitionBehavior(BehaviorType::Attack);
            break;
        case 6: // ダッシュ攻撃
            if (player_) player_->TransitionBehavior(BehaviorType::DashAttack);
            break;
        case 7: // ロケットパンチ発射
            if (player_) {
                player_->AcquireDisposableWeapon(PlayerDisposableWeaponType::RocketPunchMissile, 1);
                player_->UseDisposableWeapon();
            }
            break;
        case 8: // ボス布オープン
            if (boss_) boss_->SetClothCoverOverride(true, true);
            break;
        case 9: // ボス布クローズ
            if (boss_) boss_->SetClothCoverOverride(true, false);
            break;
        default:
            break;
        }
    };
    if (actionIdx == 2) {
        s.onTick = [this]() {
            if (player_) {
                if (IPlayerState* st = player_->GetState()) {
                    JumpHoldCommand holdCmd;
                    st->HandleInput(player_.get(), &holdCmd);
                }
            }
        };
    }
    autoCaptureQueue_.push_back(std::move(s));
}
