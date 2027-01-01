#include "TitleScene.h"
#include "Fade.h"
#include "Input.h"
#include "LightManager.h"
#include "ModelManager.h"
#include "PSOManager.h"
#include "ParticleManager.h" //フレームワークに移植
#include "PbdCloth2D.h"
#include "Phase.h"
#include "PrimitiveDrawer.h"
#include "SceneManager.h"
#include "TitlePhase.h"
#include "imgui.h"
#include "EditorManager.h"
#include "JsonManager.h"
#include "Player.h"
#include "WinApp.h"
#include <cmath>

using namespace F9Engine;


TitleScene::TitleScene() = default;
TitleScene::~TitleScene() = default;

void TitleScene::Initialize() {
  LoadSceneConfig();

  // 1. メインカメラの生成
  camera_ = std::make_unique<Camera>();
  camera_->SetTranslate({0.0f, 0.0f, -5.0f});
  cameraMap_["Main"] = std::move(camera_);

  // 2. デバッグ用カメラの生成
  auto debugCamera = std::make_unique<Camera>();
  debugCamera->SetTranslate({0.0f, 10.0f, -20.0f});
  cameraMap_["Debug"] = std::move(debugCamera);

  // 3. 最初はメインカメラをセット
  ChangeActiveCamera(cameraMap_["Main"].get());

  handle_ = Audio::GetInstance()->LoadAudio("resources/audio/SE/fanfare.mp3");

  // Audio::GetInstance()->PlayAudio(handle_, true);

  TextureManager::GetInstance()->LoadTexture("resources/stages/maps/863603.png");
  TextureManager::GetInstance()->LoadTexture(
      "resources/ui/title/tekutekuTitle.png");

  LightManager::GetInstance()->AddDirectionalLight({1.0f, 0.98f, 0.92f, 1.0f},
                                                   {0.35f, -0.85f, 0.40f}, 1.15f);

  skyBox = std::make_unique<SkyBox>();
  skyBox->Initialize();
  skyBox->SetCamera(activeCamera_);
  skyBox->SetTextureByFilePath("resources/textures/skybox/output_skybox.dds");
  Object3dCommon::GetInstance()->SetDefaultSkyBox(skyBox.get());

  Fade::GetInstance()->StartFadeIn(fadeInDuration_);

  // 平原テライン（Z軸方向に道を通した広大な草原）の生成
  terrain_ = Terrain::CreatePlain(
      activeCamera_, {characterPos_.x, characterPos_.y - 0.50f, characterPos_.z},
      160.0f, 160.0f, 2, 2.0f);

  // 背景シリンダ（青空＋遠景山並み）の生成
  stageBackground_ = std::make_unique<StageBackground>();
  stageBackground_->Initialize(nullptr, activeCamera_, StageBackground::CreateDefaultConfig());

  object3d_ = std::make_unique<Object3d>();
  ModelManager::GetInstance()->LoadModel("resources/models/player/", "player.obj");
  object3d_->Initialize();
  // object_->SetModel("player.obj");
  object3d_->SetModel("player.obj");
  object3d_->SetTexture("resources/models/player/player.png");
  Player::BindDefaultSubParts(object3d_.get());
  object3d_->SetTranslate(characterPos_);
  object3d_->SetCamera(activeCamera_);

  // タイトルロゴスプライト（添付画像準拠：画面上部中央にすっきり配置）
  titleLogoSprite_ = std::make_unique<Sprite>();
  titleLogoSprite_->Initialize("resources/ui/title/tekutekuTitle.png");
  titleLogoSprite_->SetAnchorPoint({0.5f, 0.5f});
  Vector2 texSize = titleLogoSprite_->GetSize();
  if (texSize.x > 0.0f && texSize.y > 0.0f) {
    float aspect = texSize.y / texSize.x;
    titleLogoBaseSize_ = { 820.0f, 820.0f * aspect };
  }
  titleLogoPos_ = { static_cast<float>(WinApp::kClientWidth) * 0.5f,
                    static_cast<float>(WinApp::kClientHeight) * 0.20f };
  titleLogoSprite_->SetPosition(titleLogoPos_);
  titleLogoSprite_->SetSize(titleLogoBaseSize_);
  titleLogoSprite_->Update();

  ChangePhase(std::make_unique<TitlePhase>());

  handle_ = Audio::GetInstance()->LoadAudio("resources/audio/BGM/bgm.mp3");

  bgmHandle_ = Audio::GetInstance()->PlayAudio(handle_, true, bgmVolume_, "BGM");
}
void TitleScene::Finalize() {
  if (bgmHandle_ != 0) {
    Audio::GetInstance()->StopAudio(bgmHandle_);
    bgmHandle_ = 0;
  }
}
void TitleScene::Update() {
#ifdef USE_IMGUI
  EditorManager::GetInstance()->RegisterInspectorItem("SceneSettings", "TitleScene Settings", "", [this]() {
    if (ImGui::Button("Go to Stage Select Scene", ImVec2(200, 30))) {
      SceneManager::GetInstance()->ChangeScene("StageSelectScene");
    }
    ImGui::Separator();
    ImGui::DragFloat("Base Yaw", &cameraBaseYaw_, 0.02f, -3.14f, 3.14f);
    ImGui::DragFloat("Swing Range", &cameraSwingRange_, 0.02f, 0.0f, 1.5f);
    ImGui::DragFloat("Swing Speed", &cameraSwingSpeed_, 0.01f, 0.0f, 2.0f);
    ImGui::DragFloat("Orbit Radius", &cameraOrbitRadius_, 0.1f, 1.0f, 30.0f);
    ImGui::DragFloat("Camera Height", &cameraHeight_, 0.1f, -5.0f, 15.0f);
    ImGui::DragFloat("Target Height", &cameraTargetHeight_, 0.1f, 0.0f, 5.0f);
    ImGui::Separator();
    ImGui::DragFloat3("Character Pos", &characterPos_.x, 0.1f);
    ImGui::DragFloat("Terrain Scroll Speed", &terrainScrollSpeed_, 0.05f, -5.0f, 5.0f);
  });

  EditorManager::GetInstance()->RegisterInstance("TitleCloth2D", "Title 2D Cloth", "Scene Objects", cloth2D_.get(), [this]() {
    ImGui::DragFloat("Rotation", &cloth2DRotation_, 0.02f, -3.14f, 3.14f);
    const char *pinModes[] = {"Top Corners Only (2 Points)", "Top Edge All",
                              "Four Corners (4 Points)"};
    if (ImGui::Combo("Pin Mode", &cloth2DPinMode_, pinModes,
                     IM_ARRAYSIZE(pinModes))) {
      if (cloth2D_) {
        cloth2D_->SetPinMode(cloth2DPinMode_);
      }
    }
    if (ImGui::SliderFloat("Stiffness (k)", &cloth2DK_, 0.05f, 1.0f)) {
      if (cloth2D_) {
        cloth2D_->SetK(cloth2DK_);
      }
    }
    ImGui::DragFloat2("Base Gravity", &cloth2DGravity_.x, 5.0f, -1000.0f, 1000.0f);
    ImGui::SliderFloat("Wind Strength", &cloth2DWindStrength_, 0.0f, 800.0f);
  });

  // 全インスタンスをテンプレート経由でHierarchyへ登録
  EditorManager::GetInstance()->RegisterInstance("TitlePlayer", "Player", "Scene Objects", object3d_.get(), [this]() {
    ImGui::DragFloat3("Character Base Pos", &characterPos_.x, 0.1f);
  });
  EditorManager::GetInstance()->RegisterInstance("TitleSkyBox", "SkyBox", "Scene Objects", skyBox.get());
#endif

  if (!BeginSimulationFrame()) {
    if (activeCamera_) {
      activeCamera_->Update();
    }
    if (stageBackground_) {
      stageBackground_->SetCamera(activeCamera_);
      stageBackground_->Update();
    }
    if (object3d_) {
      object3d_->UpdateMatrixForCamera(activeCamera_);
    }
    if (terrain_) {
      terrain_->SetCamera(activeCamera_);
      terrain_->Update();
    }
    return;
  }

  // シネマティック・カメラワーク（斜め前方から道・キャラ・遠景を捉えつつ左右にゆったりスイング）
  if (activeCamera_ && !isDebugCamera_) {
    cameraSwingTimer_ += 1.0f / 60.0f;
    float angle = cameraBaseYaw_ + std::sin(cameraSwingTimer_ * cameraSwingSpeed_) * cameraSwingRange_;
    float radius = cameraOrbitRadius_ + std::sin(cameraSwingTimer_ * 0.25f) * 0.35f;
    float height = cameraHeight_ + std::cos(cameraSwingTimer_ * 0.30f) * 0.12f;

    Vector3 camPos;
    camPos.x = characterPos_.x + std::sin(angle) * radius;
    camPos.z = characterPos_.z + std::cos(angle) * radius;
    camPos.y = characterPos_.y + height;
    activeCamera_->SetTranslate(camPos);

    // キャラクターの少し上を注視して、キャラを画面下寄りに映し上部のロゴと被らないようにする
    Vector3 lookTarget = {characterPos_.x,
                          characterPos_.y + cameraTargetHeight_,
                          characterPos_.z};
    Vector3 diff = {lookTarget.x - camPos.x, lookTarget.y - camPos.y,
                    lookTarget.z - camPos.z};
    float horizontalDist = std::sqrt(diff.x * diff.x + diff.z * diff.z);

    float yaw = std::atan2(diff.x, diff.z);
    float pitch = std::atan2(-diff.y, horizontalDist);
    activeCamera_->SetRotate({pitch, yaw, 0.0f});
  }

  if (activeCamera_) {
    activeCamera_->Update();
    activeCamera_->UpdateViewProjection();
  }
  skyBox->Update();

  // 背景シリンダの更新
  if (stageBackground_) {
    stageBackground_->SetCamera(activeCamera_);
    stageBackground_->Update();
  }

  // タイトルロゴの浮遊アニメーション
  if (titleLogoSprite_) {
    logoAnimTimer_ += 1.0f / 60.0f;
    float bobY = std::sin(logoAnimTimer_ * 2.0f) * 5.0f;
    float pulse = 1.0f + std::sin(logoAnimTimer_ * 1.5f) * 0.015f;
    titleLogoSprite_->SetPosition({titleLogoPos_.x, titleLogoPos_.y + bobY});
    titleLogoSprite_->SetSize({titleLogoBaseSize_.x * pulse, titleLogoBaseSize_.y * pulse});
    titleLogoSprite_->Update();
  }

  // 平原テラインの更新（UVスクロールで道が後ろへ流れる演出）
  terrainUvOffset_.y = std::fmod(terrainUvOffset_.y + terrainScrollSpeed_ * (1.0f / 60.0f), 1.0f);
  if (terrain_) {
    terrain_->SetCamera(activeCamera_);
    terrain_->SetTranslate({characterPos_.x, characterPos_.y - 0.50f, characterPos_.z});
    terrain_->SetUvOffset(terrainUvOffset_);
    terrain_->Update();
  }

  // キャラクターに躍動感のある歩行アニメーションを適用
  object3d_->SetCamera(activeCamera_);
  Player::ApplySubPartWalkAnimation(object3d_.get(), characterPos_, {0.0f, 0.0f, 0.0f}, walkAnimTimer_, 1.0f / 60.0f, false, false);
  object3d_->Update();
  currentPhase_->Update(this);
}
void TitleScene::Draw() {
  skyBox->Draw();
  if (stageBackground_) {
    stageBackground_->Draw();
  }
  if (terrain_) {
    terrain_->Draw();
  }
  object3d_->Draw();
  if (titleLogoSprite_) {
    titleLogoSprite_->Draw();
  }
  if (currentPhase_) {
    currentPhase_->Draw(this);
  }
}

bool TitleScene::SaveSceneConfig() {
  JsonManager::json root;
  root["cameraSwingSpeed"]   = cameraSwingSpeed_;
  root["cameraOrbitRadius"]  = cameraOrbitRadius_;
  root["cameraHeight"]       = cameraHeight_;
  root["cameraTargetHeight"] = cameraTargetHeight_;
  root["characterPos"]       = { characterPos_.x, characterPos_.y, characterPos_.z };
  root["cloth2DPos"]         = { cloth2DPos_.x, cloth2DPos_.y };
  root["cloth2DSize"]        = { cloth2DSize_.x, cloth2DSize_.y };
  root["terrainScrollSpeed"] = terrainScrollSpeed_;
  root["fadeInDuration"]     = fadeInDuration_;
  root["bgmVolume"]          = bgmVolume_;
  return JsonManager::GetInstance()->Save("resources/config/scenes/TitleScene.json", root);
}

bool TitleScene::LoadSceneConfig() {
  bool ok = false;
  auto root = JsonManager::GetInstance()->LoadDirect("resources/config/scenes/TitleScene.json", &ok);
  if (!ok) return false;
  if (root.contains("cameraSwingSpeed"))   cameraSwingSpeed_   = root["cameraSwingSpeed"].get<float>();
  if (root.contains("cameraOrbitRadius"))  cameraOrbitRadius_  = root["cameraOrbitRadius"].get<float>();
  if (root.contains("cameraHeight"))       cameraHeight_       = root["cameraHeight"].get<float>();
  if (root.contains("cameraTargetHeight")) cameraTargetHeight_ = root["cameraTargetHeight"].get<float>();
  if (root.contains("terrainScrollSpeed")) terrainScrollSpeed_ = root["terrainScrollSpeed"].get<float>();
  if (root.contains("fadeInDuration"))     fadeInDuration_     = root["fadeInDuration"].get<float>();
  if (root.contains("bgmVolume"))          bgmVolume_          = root["bgmVolume"].get<float>();
  if (root.contains("characterPos") && root["characterPos"].is_array() && root["characterPos"].size() == 3) {
    characterPos_ = { root["characterPos"][0], root["characterPos"][1], root["characterPos"][2] };
  }
  if (root.contains("cloth2DPos") && root["cloth2DPos"].is_array() && root["cloth2DPos"].size() == 2) {
    cloth2DPos_ = { root["cloth2DPos"][0], root["cloth2DPos"][1] };
  }
  if (root.contains("cloth2DSize") && root["cloth2DSize"].is_array() && root["cloth2DSize"].size() == 2) {
    cloth2DSize_ = { root["cloth2DSize"][0], root["cloth2DSize"][1] };
  }
  return true;
}
