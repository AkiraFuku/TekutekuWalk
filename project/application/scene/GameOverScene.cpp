#include "GameOverScene.h"
#include "Phase.h"
#include "Sprite.h"
#include "WinApp.h"
#include "SceneManager.h"
#include "Input.h"
#include "Fade.h"
#include "JsonConfigHelper.h"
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

namespace {

void ReadVec2(const JsonManager::json& obj, const char* key, Vector2& out) {
    if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 2) {
        out = { obj[key][0].get<float>(), obj[key][1].get<float>() };
    }
}

void ReadVec3(const JsonManager::json& obj, const char* key, Vector3& out) {
    if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 3) {
        out = { obj[key][0].get<float>(), obj[key][1].get<float>(), obj[key][2].get<float>() };
    }
}

void ReadVec4(const JsonManager::json& obj, const char* key, Vector4& out) {
    if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 4) {
        out = { obj[key][0].get<float>(), obj[key][1].get<float>(), obj[key][2].get<float>(), obj[key][3].get<float>() };
    }
}

} // namespace

void GameOverScene::LoadConfig(const std::string& filePath)
{
    JsonConfigHelper::LoadConfig("GameOverSceneConfig", filePath, "GameOverScene", [this](const JsonManager::json& root) {
        JsonConfigHelper::ReadSection(root, "camera", [this](const JsonManager::json& s) {
            ReadVec3(s, "position", config_.camPos);
            ReadVec3(s, "rotate", config_.camRot);
        });
        JsonConfigHelper::ReadSection(root, "lighting", [this](const JsonManager::json& s) {
            ReadVec4(s, "dirColor", config_.dirColor);
            ReadVec3(s, "dirDirection", config_.dirDirection);
            JsonConfigHelper::ReadValue(s, "dirIntensity", config_.dirIntensity);
            ReadVec4(s, "spotColor", config_.spotColor);
            ReadVec3(s, "spotPos", config_.spotPos);
            JsonConfigHelper::ReadValue(s, "spotIntensity", config_.spotIntensity);
            ReadVec3(s, "spotDir", config_.spotDir);
            JsonConfigHelper::ReadValue(s, "spotDistance", config_.spotDistance);
            JsonConfigHelper::ReadValue(s, "spotDecay", config_.spotDecay);
            JsonConfigHelper::ReadValue(s, "spotAngleRad", config_.spotAngleRad);
            JsonConfigHelper::ReadValue(s, "spotFalloffRad", config_.spotFalloffRad);
        });
        JsonConfigHelper::ReadSection(root, "environment", [this](const JsonManager::json& s) {
            JsonConfigHelper::ReadValue(s, "terrainPosY", config_.terrainPosY);
            JsonConfigHelper::ReadValue(s, "terrainSize", config_.terrainSize);
            ReadVec4(s, "terrainColor", config_.terrainColor);
            ReadVec3(s, "bgDarkenMul", config_.bgDarkenMul);
            ReadVec3(s, "playerRotate", config_.playerRotate);
        });
        JsonConfigHelper::ReadSection(root, "ui", [this](const JsonManager::json& s) {
            ReadVec2(s, "logoSize", gameOverLogoBaseSize_);
            ReadVec2(s, "logoPosRatio", config_.logoPosRatio);
            ReadVec2(s, "stageSelectBtnSize", stageSelectBaseSize_);
            ReadVec2(s, "stageSelectBtnPosRatio", config_.stageSelectBtnPosRatio);
            ReadVec2(s, "titleBtnSize", titleBaseSize_);
            ReadVec2(s, "titleBtnPosRatio", config_.titleBtnPosRatio);
            JsonConfigHelper::ReadValue(s, "pulseAmp", config_.pulseAmp);
            JsonConfigHelper::ReadValue(s, "pulseSpeed", config_.pulseSpeed);
            JsonConfigHelper::ReadValue(s, "selectedScale", config_.selectedScale);
            JsonConfigHelper::ReadValue(s, "unselectedScale", config_.unselectedScale);
            ReadVec4(s, "unselectedColor", config_.unselectedColor);
        });
        JsonConfigHelper::ReadSection(root, "transition", [this](const JsonManager::json& s) {
            JsonConfigHelper::ReadValue(s, "fadeInDuration", config_.fadeInDuration);
            JsonConfigHelper::ReadValue(s, "fadeOutDuration", config_.fadeOutDuration);
            JsonConfigHelper::ReadValue(s, "decisionSEVolume", config_.decisionSEVolume);
        });
    });
}

GameOverScene::GameOverScene() = default;
GameOverScene::~GameOverScene() = default;

void GameOverScene::Initialize()
{
    LoadConfig();

    camera_ = std::make_unique<Camera>();
    camera_->SetTranslate(config_.camPos);
    camera_->SetRotate(config_.camRot);
    cameraMap_["Main"] = std::move(camera_);
    ChangeActiveCamera(cameraMap_["Main"].get());

    // シーン全体を暗くし、プレイヤー直上からのスポットライト＋ヴィネットで周囲を暗転させる
    dirLightId_ = LightManager::GetInstance()->AddDirectionalLight(
        config_.dirColor, config_.dirDirection, config_.dirIntensity);
    spotLightId_ = LightManager::GetInstance()->AddSpotLight(
        config_.spotColor,
        config_.spotPos,
        config_.spotIntensity,
        config_.spotDir,
        config_.spotDistance,
        config_.spotDecay,
        std::cos(config_.spotAngleRad),
        std::cos(config_.spotFalloffRad));

    OffScreen::GetInstance()->EnableEffect(PostEffectFlag::Vignette);

    skyBox_ = std::make_unique<SkyBox>();
    skyBox_->Initialize();
    skyBox_->SetCamera(activeCamera_);
    skyBox_->SetTextureByFilePath("resources/textures/skybox/output_skybox.dds");
    Object3dCommon::GetInstance()->SetDefaultSkyBox(skyBox_.get());

    // 暗い草原テラインの生成
    terrain_ = Terrain::CreatePlain(activeCamera_, { 0.0f, config_.terrainPosY, 0.0f }, config_.terrainSize, config_.terrainSize, 0, 2.0f);
    if (terrain_) {
        terrain_->SetColor(config_.terrainColor);
    }

    // 暗色の背景シリンダ（夜の山並み・暗空）の生成
    auto bgConfig = StageBackground::CreateDefaultConfig();
    for (auto& layer : bgConfig.layers) {
        layer.color.x *= config_.bgDarkenMul.x;
        layer.color.y *= config_.bgDarkenMul.y;
        layer.color.z *= config_.bgDarkenMul.z;
    }
    stageBackground_ = std::make_unique<StageBackground>();
    stageBackground_->Initialize(nullptr, activeCamera_, bgConfig);

    // プレイヤーモデル（うなだれ・ダウンポーズ）の生成
    ModelManager::GetInstance()->LoadModel("resources/models/player/", "player.obj");
    playerObject_ = std::make_unique<Object3d>();
    playerObject_->Initialize();
    playerObject_->SetModel("player.obj");
    playerObject_->SetTexture("resources/models/player/player.png");
    Player::BindDefaultSubParts(playerObject_.get());
    playerObject_->SetTranslate({ 0.0f, 0.0f, 0.0f });
    playerObject_->SetRotate(config_.playerRotate);
    playerObject_->SetCamera(activeCamera_);
    Player::ApplySubPartDownPose(playerObject_.get());
    equipmentVisual_.Initialize(activeCamera_);

    Fade::GetInstance()->StartFadeIn(config_.fadeInDuration);

    isTransitioning_ = false;
    selectedMenu_ = MenuItem::StageSelect;
    blinkTimer_ = 0.0f;

    // ゲームオーバーロゴスプライト（画面上部中央へ配置）
    gameOverLogo_ = std::make_unique<Sprite>();
    gameOverLogo_->Initialize("resources/ui/result/tekutekuGameOver.png");
    gameOverLogo_->SetSize(gameOverLogoBaseSize_);
    gameOverLogo_->SetPosition({ static_cast<float>(WinApp::kClientWidth) * config_.logoPosRatio.x, static_cast<float>(WinApp::kClientHeight) * config_.logoPosRatio.y });
    gameOverLogo_->SetAnchorPoint({ 0.5f, 0.5f });
    gameOverLogo_->Update();

    // ステージセレクトボタンスプライト（下部左側）
    stageSelectButtonSprite_ = std::make_unique<Sprite>();
    stageSelectButtonSprite_->Initialize("resources/ui/result/StageSerect.png");
    stageSelectButtonSprite_->SetSize(stageSelectBaseSize_);
    stageSelectButtonSprite_->SetPosition({ static_cast<float>(WinApp::kClientWidth) * config_.stageSelectBtnPosRatio.x, static_cast<float>(WinApp::kClientHeight) * config_.stageSelectBtnPosRatio.y });
    stageSelectButtonSprite_->SetAnchorPoint({ 0.5f, 0.5f });
    stageSelectButtonSprite_->Update();

    // タイトルボタンスプライト（下部右側）
    titleButtonSprite_ = std::make_unique<Sprite>();
    titleButtonSprite_->Initialize("resources/ui/result/GoToTitle.png");
    titleButtonSprite_->SetSize(titleBaseSize_);
    titleButtonSprite_->SetPosition({ static_cast<float>(WinApp::kClientWidth) * config_.titleBtnPosRatio.x, static_cast<float>(WinApp::kClientHeight) * config_.titleBtnPosRatio.y });
    titleButtonSprite_->SetAnchorPoint({ 0.5f, 0.5f });
    titleButtonSprite_->Update();

    decisionSE_ = Audio::GetInstance()->LoadAudio("resources/audio/SE/Hit.mp3");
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
    float pulse = 1.0f + config_.pulseAmp * std::sin(blinkTimer_ * config_.pulseSpeed);
    if (stageSelectButtonSprite_) {
        bool isSelected = (selectedMenu_ == MenuItem::StageSelect);
        float scale = isSelected ? (config_.selectedScale * pulse) : config_.unselectedScale;
        stageSelectButtonSprite_->SetSize(stageSelectBaseSize_ * scale);
        stageSelectButtonSprite_->SetColor(isSelected ? Vector4{ 1.0f, 1.0f, 1.0f, 1.0f } : config_.unselectedColor);
        stageSelectButtonSprite_->Update();
    }
    if (titleButtonSprite_) {
        bool isSelected = (selectedMenu_ == MenuItem::Title);
        float scale = isSelected ? (config_.selectedScale * pulse) : config_.unselectedScale;
        titleButtonSprite_->SetSize(titleBaseSize_ * scale);
        titleButtonSprite_->SetColor(isSelected ? Vector4{ 1.0f, 1.0f, 1.0f, 1.0f } : config_.unselectedColor);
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
                         input->TriggerPadDown(0, XINPUT_GAMEPAD_START);
#ifdef USE_IMGUI
        isPressed = isPressed || triggerStageSelect || triggerTitle;
#endif

        if (isPressed) {
            isTransitioning_ = true;
            if (decisionSE_ != 0) {
                Audio::GetInstance()->PlayAudio(decisionSE_, false, config_.decisionSEVolume, "SE");
            }
            Fade::GetInstance()->StartFadeOut(config_.fadeOutDuration);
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
