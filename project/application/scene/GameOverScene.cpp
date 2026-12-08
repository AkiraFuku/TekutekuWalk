#include "GameOverScene.h"
#include "Phase.h"
#include "Sprite.h"
#include "WinApp.h"
#include "SceneManager.h"
#include "Input.h"
#include "Fade.h"
#include "TextureManager.h"
#include "Object3dCommon.h"
#include "LightManager.h"
#include "ModelManager.h"
#include "OffScreen.h"
#include "Player.h"
#include <cmath>

#ifdef USE_IMGUI
#include "imgui.h"
#include "EditorManager.h"
#endif

using namespace F9Engine;


GameOverScene::GameOverScene() = default;
GameOverScene::~GameOverScene() = default;

void GameOverScene::Initialize()
{
    camera_ = std::make_unique<Camera>();
    camera_->SetTranslate({ 0.0f, 1.35f, -4.2f });
    camera_->SetRotate({ 0.18f, 0.0f, 0.0f });
    cameraMap_["Main"] = std::move(camera_);
    ChangeActiveCamera(cameraMap_["Main"].get());

    // シーン全体を暗くし、プレイヤー直上からのスポットライト＋ヴィネットで周囲を暗転させる
    dirLightId_ = LightManager::GetInstance()->AddDirectionalLight(
        { 0.22f, 0.25f, 0.40f, 1.0f }, { 0.35f, -0.85f, 0.40f }, 0.20f);
    spotLightId_ = LightManager::GetInstance()->AddSpotLight(
        { 0.90f, 0.94f, 1.0f, 1.0f },
        { 0.0f, 3.8f, -0.4f },
        3.0f,
        { 0.0f, -1.0f, 0.1f },
        9.0f,
        2.2f,
        std::cos(0.45f),
        std::cos(0.22f));

    OffScreen::GetInstance()->EnableEffect(PostEffectFlag::Vignette);

    skyBox_ = std::make_unique<SkyBox>();
    skyBox_->Initialize();
    skyBox_->SetCamera(activeCamera_);
    skyBox_->SetTextureByFilePath("resources/output_skybox.dds");
    Object3dCommon::GetInstance()->SetDefaultSkyBox(skyBox_.get());

    // 暗い草原テラインの生成
    terrain_ = Terrain::CreatePlain(activeCamera_, { 0.0f, -0.50f, 0.0f }, 160.0f, 160.0f, 0, 2.0f);
    if (terrain_) {
        terrain_->SetColor({ 0.14f, 0.16f, 0.24f, 1.0f });
    }

    // 暗色の背景シリンダ（夜の山並み・暗空）の生成
    auto bgConfig = StageBackground::CreateDefaultConfig();
    for (auto& layer : bgConfig.layers) {
        layer.color.x *= 0.16f;
        layer.color.y *= 0.18f;
        layer.color.z *= 0.28f;
    }
    stageBackground_ = std::make_unique<StageBackground>();
    stageBackground_->Initialize(nullptr, activeCamera_, bgConfig);

    // プレイヤーモデル（うなだれ・ダウンポーズ）の生成
    ModelManager::GetInstance()->LoadModel("resources/player/", "player.obj");
    playerObject_ = std::make_unique<Object3d>();
    playerObject_->Initialize();
    playerObject_->SetModel("player.obj");
    playerObject_->SetTexture("resources/player/player.png");
    Player::BindDefaultSubParts(playerObject_.get());
    playerObject_->SetTranslate({ 0.0f, 0.0f, 0.0f });
    playerObject_->SetRotate({ 0.22f, 0.35f, 0.0f });
    playerObject_->SetCamera(activeCamera_);
    Player::ApplySubPartDownPose(playerObject_.get());
    equipmentVisual_.Initialize(activeCamera_);

    Fade::GetInstance()->StartFadeIn(1.0f);

    isTransitioning_ = false;
    selectedMenu_ = MenuItem::StageSelect;
    blinkTimer_ = 0.0f;

    // ゲームオーバーロゴスプライト（画面上部中央へ配置）
    gameOverLogo_ = std::make_unique<Sprite>();
    gameOverLogo_->Initialize("resources/GAMOVER/tekutekuGameOver.png");
    gameOverLogo_->SetSize(gameOverLogoBaseSize_);
    gameOverLogo_->SetPosition({ static_cast<float>(WinApp::kClientWidth) * 0.5f, static_cast<float>(WinApp::kClientHeight) * 0.32f });
    gameOverLogo_->SetAnchorPoint({ 0.5f, 0.5f });
    gameOverLogo_->Update();

    // ステージセレクトボタンスプライト（下部左側）
    stageSelectButtonSprite_ = std::make_unique<Sprite>();
    stageSelectButtonSprite_->Initialize("resources/GAMOVER/StageSerect.png");
    stageSelectButtonSprite_->SetSize(stageSelectBaseSize_);
    stageSelectButtonSprite_->SetPosition({ static_cast<float>(WinApp::kClientWidth) * 0.36f, static_cast<float>(WinApp::kClientHeight) * 0.72f });
    stageSelectButtonSprite_->SetAnchorPoint({ 0.5f, 0.5f });
    stageSelectButtonSprite_->Update();

    // タイトルボタンスプライト（下部右側）
    titleButtonSprite_ = std::make_unique<Sprite>();
    titleButtonSprite_->Initialize("resources/GAMOVER/GoToTitle.png");
    titleButtonSprite_->SetSize(titleBaseSize_);
    titleButtonSprite_->SetPosition({ static_cast<float>(WinApp::kClientWidth) * 0.64f, static_cast<float>(WinApp::kClientHeight) * 0.72f });
    titleButtonSprite_->SetAnchorPoint({ 0.5f, 0.5f });
    titleButtonSprite_->Update();

    decisionSE_ = Audio::GetInstance()->LoadAudio("resources/Audio/SE/Hit.mp3");
}

void GameOverScene::Update()
{
#ifdef USE_IMGUI
    EditorManager::GetInstance()->RegisterInspectorItem("SceneSettings", "GameOver Settings", "", [this]() {
        ImGui::Text("=== GAME OVER SCENE ===");

        const char* menuNames[] = { "Stage Select Scene", "Title Scene" };
        int currentItem = static_cast<int>(selectedMenu_);
        if (ImGui::Combo("Next Destination", &currentItem, menuNames, IM_ARRAYSIZE(menuNames))) {
            selectedMenu_ = static_cast<MenuItem>(currentItem);
        }

        ImGui::Separator();
        if (ImGui::Button("Go to Stage Select", ImVec2(200, 40))) {
            selectedMenu_ = MenuItem::StageSelect;
            imguiTriggerStageSelect_ = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Go to Title", ImVec2(200, 40))) {
            selectedMenu_ = MenuItem::Title;
            imguiTriggerTitle_ = true;
        }
    });

    EditorManager::GetInstance()->RegisterInstance("GameOverSkyBox", "SkyBox", "Scene Objects", skyBox_.get());
#endif

    if (!BeginSimulationFrame()) {
        if (activeCamera_) {
            activeCamera_->Update();
        }
        if (stageBackground_) {
            stageBackground_->SetCamera(activeCamera_);
            stageBackground_->Update();
        }
        if (terrain_) {
            terrain_->SetCamera(activeCamera_);
            terrain_->Update();
        }
        if (playerObject_) {
            playerObject_->UpdateMatrixForCamera(activeCamera_);
        }
        return;
    }

    activeCamera_->Update();
    skyBox_->SetTranslate(activeCamera_->GetTranslate());
    skyBox_->Update();
    if (stageBackground_) {
        stageBackground_->SetCamera(activeCamera_);
        stageBackground_->Update();
    }
    if (terrain_) {
        terrain_->SetCamera(activeCamera_);
        terrain_->Update();
    }
    if (playerObject_) {
        playerObject_->SetCamera(activeCamera_);
        playerObject_->Update();
        equipmentVisual_.Update(playerObject_.get(), activeCamera_);
    }
    blinkTimer_ += 1.0f / 60.0f;

    if (gameOverLogo_) {
        gameOverLogo_->Update();
    }

    // 選択ボタンのアニメーション（拡大パルス演出＆明暗ハイライト）
    float pulse = 1.0f + 0.04f * std::sin(blinkTimer_ * 6.0f);
    if (stageSelectButtonSprite_) {
        bool isSelected = (selectedMenu_ == MenuItem::StageSelect);
        float scale = isSelected ? (1.12f * pulse) : 0.95f;
        stageSelectButtonSprite_->SetSize(stageSelectBaseSize_ * scale);
        stageSelectButtonSprite_->SetColor(isSelected ? Vector4{ 1.0f, 1.0f, 1.0f, 1.0f } : Vector4{ 0.55f, 0.55f, 0.55f, 0.75f });
        stageSelectButtonSprite_->Update();
    }
    if (titleButtonSprite_) {
        bool isSelected = (selectedMenu_ == MenuItem::Title);
        float scale = isSelected ? (1.12f * pulse) : 0.95f;
        titleButtonSprite_->SetSize(titleBaseSize_ * scale);
        titleButtonSprite_->SetColor(isSelected ? Vector4{ 1.0f, 1.0f, 1.0f, 1.0f } : Vector4{ 0.55f, 0.55f, 0.55f, 0.75f });
        titleButtonSprite_->Update();
    }

    Input* input = Input::GetInstance();

    // ── ImGui デバッグウィンドウ ──
#ifdef USE_IMGUI
    bool triggerStageSelect = imguiTriggerStageSelect_;
    bool triggerTitle = imguiTriggerTitle_;
    imguiTriggerStageSelect_ = false;
    imguiTriggerTitle_ = false;
#endif

    if (!isTransitioning_) {
        // キーボード（上下・左右、W/S/A/D）またはパッド十字キーで選択切り替え
        bool selectStage = input->TriggerKeyDown(DIK_UP) || input->TriggerKeyDown(DIK_LEFT) ||
                           input->TriggerKeyDown(DIK_W) || input->TriggerKeyDown(DIK_A) ||
                           input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_UP) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_LEFT);
        bool selectTitle = input->TriggerKeyDown(DIK_DOWN) || input->TriggerKeyDown(DIK_RIGHT) ||
                           input->TriggerKeyDown(DIK_S) || input->TriggerKeyDown(DIK_D) ||
                           input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_DOWN) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_RIGHT);

        if (selectStage) {
            selectedMenu_ = MenuItem::StageSelect;
        } else if (selectTitle) {
            selectedMenu_ = MenuItem::Title;
        }

        // 決定操作（SPACE, ENTER, パッドA, またはImGuiボタン）
        bool isPressed = input->TriggerKeyDown(DIK_SPACE) ||
                         input->TriggerKeyDown(DIK_RETURN) ||
                         input->TriggerPadDown(0, XINPUT_GAMEPAD_A) ||
                         input->TriggerPadDown(0, XINPUT_GAMEPAD_START)
#ifdef USE_IMGUI
                         || triggerStageSelect || triggerTitle
#endif
                         ;

        if (isPressed) {
            isTransitioning_ = true;
            if (decisionSE_ != 0) {
                Audio::GetInstance()->PlayAudio(decisionSE_, false, 0.8f, "SE");
            }
            Fade::GetInstance()->StartFadeOut(1.0f);
        }
    } else {
        if (!Fade::GetInstance()->IsFading()) {
            if (selectedMenu_ == MenuItem::StageSelect) {
                SceneManager::GetInstance()->ChangeScene("StageSelectScene");
            } else {
                SceneManager::GetInstance()->ChangeScene("TitleScene");
            }
        }
    }
}

void GameOverScene::Draw()
{
    if (stageBackground_) {
        stageBackground_->Draw();
    }
    if (terrain_) {
        terrain_->Draw();
    }
    if (playerObject_) {
        playerObject_->Draw();
        equipmentVisual_.Draw();
    }
    if (gameOverLogo_) {
        gameOverLogo_->Draw();
    }
    if (stageSelectButtonSprite_) {
        stageSelectButtonSprite_->Draw();
    }
    if (titleButtonSprite_) {
        titleButtonSprite_->Draw();
    }
}

void GameOverScene::Finalize()
{
    OffScreen::GetInstance()->DisableEffect(PostEffectFlag::Vignette);
    if (spotLightId_ != -1) {
        LightManager::GetInstance()->RemoveSpotLight(spotLightId_);
        spotLightId_ = -1;
    }
    if (dirLightId_ != -1) {
        LightManager::GetInstance()->RemoveDirectionalLight(dirLightId_);
        dirLightId_ = -1;
    }
    playerObject_.reset();
    stageBackground_.reset();
    terrain_.reset();
    gameOverLogo_.reset();
    skyBox_.reset();
    stageSelectButtonSprite_.reset();
    titleButtonSprite_.reset();
}
