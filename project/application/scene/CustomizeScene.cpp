#include "CustomizeScene.h"
#include "Phase.h"
#include "Audio.h"
#include "EditorManager.h"
#include "Fade.h"
#include "Input.h"
#include "JsonManager.h"
#include "LightManager.h"
#include "ModelManager.h"
#include "Object3dCommon.h"
#include "Player.h"
#include "SceneManager.h"
#include "TextureManager.h"
#include "WinApp.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>

using namespace F9Engine;

CustomizeScene::CustomizeScene() = default;
CustomizeScene::~CustomizeScene() = default;

void CustomizeScene::Initialize()
{
    LoadSceneConfig();

    // 1. カメラ初期化（プレイヤーが左半分に大きく映るアングル）
    camera_ = std::make_unique<Camera>();
    camera_->SetTranslate(cameraPos_);
    Vector3 diff = {
        cameraTarget_.x - cameraPos_.x,
        cameraTarget_.y - cameraPos_.y,
        cameraTarget_.z - cameraPos_.z
    };
    float horizDist = std::sqrt(diff.x * diff.x + diff.z * diff.z);
    camera_->SetRotate({ std::atan2(-diff.y, horizDist), std::atan2(diff.x, diff.z), 0.0f });
    cameraMap_["Main"] = std::move(camera_);
    ChangeActiveCamera(cameraMap_["Main"].get());

    // 2. ライト初期化
    LightManager::GetInstance()->AddDirectionalLight({ 1.0f, 0.98f, 0.92f, 1.0f }, { 0.35f, -0.85f, 0.40f }, 1.15f);

    // 3. スカイボックス・背景・地形初期化
    skyBox_ = std::make_unique<SkyBox>();
    skyBox_->Initialize();
    skyBox_->SetCamera(activeCamera_);
    skyBox_->SetTextureByFilePath("resources/output_skybox.dds");
    Object3dCommon::GetInstance()->SetDefaultSkyBox(skyBox_.get());

    terrain_ = Terrain::CreatePlain(activeCamera_, { 0.0f, playerPos_.y - 0.50f * playerScale_, playerPos_.z }, 160.0f, 160.0f, 1, 2.0f);

    stageBackground_ = std::make_unique<StageBackground>();
    stageBackground_->Initialize(nullptr, activeCamera_, StageBackground::CreateDefaultConfig());

    // 4. プレイヤー3Dプレビュー＆装備ビジュアル初期化
    ModelManager::GetInstance()->LoadModel("resources/player/", "player.obj");
    playerObject_ = std::make_unique<Object3d>();
    playerObject_->Initialize();
    playerObject_->SetModel("player.obj");
    playerObject_->SetTexture("resources/player/player.png");
    Player::BindDefaultSubParts(playerObject_.get());
    playerObject_->SetTranslate(playerPos_);
    playerObject_->SetScale({ playerScale_, playerScale_, playerScale_ });
    playerObject_->SetRotate({ 0.0f, previewYaw_, 0.0f });
    playerObject_->SetCamera(activeCamera_);

    auto* mgr = PlayerCustomizeManager::GetInstance();
    initialWeapon_ = mgr->GetMainWeaponType();
    initialLeg_ = mgr->GetLegPartType();
    selectedWeaponIndex_ = static_cast<int>(initialWeapon_);
    selectedLegIndex_ = static_cast<int>(initialLeg_);
    activeCategory_ = Category::MainWeapon;

    equipmentVisual_.Initialize(activeCamera_);
    equipmentVisual_.RefreshFromManager();

    // 5. SEロード
    selectSE_ = Audio::GetInstance()->LoadAudio("resources/Audio/SE/Hit.mp3");
    decideSE_ = Audio::GetInstance()->LoadAudio("resources/Audio/SE/Hit.mp3");
    cancelSE_ = Audio::GetInstance()->LoadAudio("resources/Audio/SE/Hit.mp3");

    // 6. 2DスプライトUI初期化
    InitializeUI();

    ComputeTargetStatBars(currentStatValues_);
    isTransitioning_ = false;
    uiAnimTimer_ = 0.0f;
    playerAnimTimer_ = 0.0f;

    Fade::GetInstance()->StartFadeIn(fadeInDuration_);
}

void CustomizeScene::InitializeUI()
{
    TextureManager::GetInstance()->LoadTexture("resources/white.png");

    // 右パネル外枠・内側背景
    panelOuterBg_ = std::make_unique<Sprite>();
    panelOuterBg_->Initialize("resources/white.png");
    panelOuterBg_->SetAnchorPoint(Anchor::Center);
    panelOuterBg_->SetPosition(panelCenter_);
    panelOuterBg_->SetSize({ panelSize_.x + 8.0f, panelSize_.y + 8.0f });
    panelOuterBg_->SetColor({ 0.90f, 0.70f, 0.25f, 0.92f });

    panelInnerBg_ = std::make_unique<Sprite>();
    panelInnerBg_->Initialize("resources/white.png");
    panelInnerBg_->SetAnchorPoint(Anchor::Center);
    panelInnerBg_->SetPosition(panelCenter_);
    panelInnerBg_->SetSize(panelSize_);
    panelInnerBg_->SetColor({ 0.07f, 0.10f, 0.16f, 0.88f });

    // ヘッダータイトル
    headerSprite_ = std::make_unique<Sprite>();
    headerSprite_->Initialize("resources/Customize/HeaderTitle.png");
    headerSprite_->SetAnchorPoint(Anchor::Center);
    headerSprite_->SetPosition({ panelCenter_.x, panelCenter_.y - 242.0f });
    headerSprite_->SetSize({ 500.0f, 68.0f });

    // カテゴリタブ（右手武器 / 足パーツ）
    tabWeaponSprite_ = std::make_unique<Sprite>();
    tabWeaponSprite_->Initialize("resources/Customize/TabWeapon.png");
    tabWeaponSprite_->SetAnchorPoint(Anchor::Center);
    tabWeaponSprite_->SetPosition({ panelCenter_.x - 132.0f, panelCenter_.y - 174.0f });
    tabWeaponSprite_->SetSize({ 240.0f, 48.0f });

    tabLegSprite_ = std::make_unique<Sprite>();
    tabLegSprite_->Initialize("resources/Customize/TabLeg.png");
    tabLegSprite_->SetAnchorPoint(Anchor::Center);
    tabLegSprite_->SetPosition({ panelCenter_.x + 132.0f, panelCenter_.y - 174.0f });
    tabLegSprite_->SetSize({ 240.0f, 48.0f });

    // 選択中カードのハイライト枠
    selectionFrameSprite_ = std::make_unique<Sprite>();
    selectionFrameSprite_->Initialize("resources/white.png");
    selectionFrameSprite_->SetAnchorPoint(Anchor::Center);
    selectionFrameSprite_->SetSize({ 504.0f, 66.0f });
    selectionFrameSprite_->SetColor({ 1.0f, 0.82f, 0.28f, 0.95f });

    // 武器カード (4種)
    weaponCardSprites_.clear();
    const int weaponCount = static_cast<int>(MainWeaponType::Count);
    for (int i = 0; i < weaponCount; ++i) {
        auto card = std::make_unique<Sprite>();
        card->Initialize("resources/Customize/Weapon_" + std::to_string(i) + ".png");
        card->SetAnchorPoint(Anchor::Center);
        card->SetSize({ 490.0f, 58.0f });
        weaponCardSprites_.push_back(std::move(card));
    }

    // 足パーツカード (3種)
    legCardSprites_.clear();
    const int legCount = static_cast<int>(LegPartType::Count);
    for (int i = 0; i < legCount; ++i) {
        auto card = std::make_unique<Sprite>();
        card->Initialize("resources/Customize/Leg_" + std::to_string(i) + ".png");
        card->SetAnchorPoint(Anchor::Center);
        card->SetSize({ 490.0f, 58.0f });
        legCardSprites_.push_back(std::move(card));
    }

    // ステータス表示エリア背景
    statBgSprite_ = std::make_unique<Sprite>();
    statBgSprite_->Initialize("resources/white.png");
    statBgSprite_->SetAnchorPoint(Anchor::Center);
    statBgSprite_->SetPosition({ panelCenter_.x, panelCenter_.y + 186.0f });
    statBgSprite_->SetSize({ 536.0f, 166.0f });
    statBgSprite_->SetColor({ 0.04f, 0.06f, 0.10f, 0.90f });

    // ステータス項目ラベル
    statLabelWeaponSprite_ = std::make_unique<Sprite>();
    statLabelWeaponSprite_->Initialize("resources/Customize/StatLabels_Weapon.png");
    statLabelWeaponSprite_->SetAnchorPoint(Anchor::Center);
    statLabelWeaponSprite_->SetPosition({ panelCenter_.x - 180.0f, panelCenter_.y + 186.0f });
    statLabelWeaponSprite_->SetSize({ 150.0f, 154.0f });

    statLabelLegSprite_ = std::make_unique<Sprite>();
    statLabelLegSprite_->Initialize("resources/Customize/StatLabels_Leg.png");
    statLabelLegSprite_->SetAnchorPoint(Anchor::Center);
    statLabelLegSprite_->SetPosition({ panelCenter_.x - 180.0f, panelCenter_.y + 186.0f });
    statLabelLegSprite_->SetSize({ 150.0f, 154.0f });

    // ステータスバー5本（背景＋充填）
    for (int i = 0; i < kStatBarCount; ++i) {
        statBarBgSprites_[i] = std::make_unique<Sprite>();
        statBarBgSprites_[i]->Initialize("resources/white.png");
        statBarBgSprites_[i]->SetAnchorPoint(Anchor::CenterLeft);
        statBarBgSprites_[i]->SetColor({ 0.18f, 0.22f, 0.30f, 0.95f });

        statBarFillSprites_[i] = std::make_unique<Sprite>();
        statBarFillSprites_[i]->Initialize("resources/white.png");
        statBarFillSprites_[i]->SetAnchorPoint(Anchor::CenterLeft);
        statBarFillSprites_[i]->SetColor({ 0.28f, 0.80f, 1.0f, 1.0f });
    }

    // 画面下部操作ガイド
    guideFooterSprite_ = std::make_unique<Sprite>();
    guideFooterSprite_->Initialize("resources/Customize/GuideFooter.png");
    guideFooterSprite_->SetAnchorPoint(Anchor::Center);
    guideFooterSprite_->SetPosition({ static_cast<float>(WinApp::kClientWidth) * 0.5f, static_cast<float>(WinApp::kClientHeight) - 34.0f });
    guideFooterSprite_->SetSize({ 1160.0f, 44.0f });
}

void CustomizeScene::Finalize()
{
    weaponCardSprites_.clear();
    legCardSprites_.clear();
    playerObject_.reset();
    stageBackground_.reset();
    terrain_.reset();
    skyBox_.reset();
}

void CustomizeScene::UpdateStickInput()
{
    auto* input = Input::GetInstance();
    bool curUp = false;
    bool curDown = false;
    bool curLeft = false;
    bool curRight = false;

    XINPUT_STATE state{};
    if (input->GetJoyStick(0, state)) {
        float lx = static_cast<float>(state.Gamepad.sThumbLX) / 32767.0f;
        float ly = static_cast<float>(state.Gamepad.sThumbLY) / 32767.0f;
        constexpr float kThreshold = 0.55f;
        curUp = (ly > kThreshold);
        curDown = (ly < -kThreshold);
        curLeft = (lx < -kThreshold);
        curRight = (lx > kThreshold);
    }

    stickTrigUp_ = curUp && !prevStickUp_;
    stickTrigDown_ = curDown && !prevStickDown_;
    stickTrigLeft_ = curLeft && !prevStickLeft_;
    stickTrigRight_ = curRight && !prevStickRight_;

    prevStickUp_ = curUp;
    prevStickDown_ = curDown;
    prevStickLeft_ = curLeft;
    prevStickRight_ = curRight;
}

void CustomizeScene::ApplySelectionToManager()
{
    auto* mgr = PlayerCustomizeManager::GetInstance();
    mgr->SetMainWeapon(static_cast<MainWeaponType>(selectedWeaponIndex_));
    mgr->SetLegPart(static_cast<LegPartType>(selectedLegIndex_));
    equipmentVisual_.RefreshFromManager();
}

void CustomizeScene::ComputeTargetStatBars(std::array<float, kStatBarCount>& outValues) const
{
    auto* mgr = PlayerCustomizeManager::GetInstance();
    if (activeCategory_ == Category::MainWeapon) {
        const auto& w = mgr->GetMainWeaponSpec(static_cast<MainWeaponType>(selectedWeaponIndex_));
        // 0: 連射速度 (0.055s -> 1.0, 0.35s -> 0.15)
        float fireRate = std::clamp((1.0f / (std::max)(w.fireInterval, 0.01f)) / 18.5f, 0.08f, 1.0f);
        // 1: 弾速 (最大 1.15 基準)
        float bulletSpd = std::clamp(w.bulletSpeed / 1.15f, 0.08f, 1.0f);
        // 2: 同時発射数 (最大 5発)
        float pellets = std::clamp(static_cast<float>(w.pelletCount) / 5.0f, 0.18f, 1.0f);
        // 3: 精度 (拡散角が小さいほど高い)
        float accuracy = std::clamp(1.0f - (w.spreadAngleRad / 0.22f), 0.12f, 1.0f);
        // 4: 放熱効率 (冷却速度 / 発熱量)
        float heatEff = std::clamp((w.heatCoolRate / (std::max)(w.heatPerShot, 0.01f)) / 6.0f, 0.12f, 1.0f);
        outValues = { fireRate, bulletSpd, pellets, accuracy, heatEff };
    } else {
        const auto& leg = mgr->GetLegPartSpec(static_cast<LegPartType>(selectedLegIndex_));
        // 0: 移動速度
        float walkSpd = std::clamp(leg.walkSpeedMult / 1.35f, 0.10f, 1.0f);
        // 1: ダッシュ速度
        float dashSpd = std::clamp(leg.dashSpeedMult / 1.35f, 0.10f, 1.0f);
        // 2: ジャンプ性能 (基本倍率 + 追加空中ジャンプ)
        float jumpPow = std::clamp((leg.jumpMult + leg.extraAirJumps * 0.35f) / 1.50f, 0.10f, 1.0f);
        // 3: ホバー性能
        float hoverPow = std::clamp((leg.hoverDurationMult * leg.hoverAscendMult) / 2.40f, 0.10f, 1.0f);
        // 4: 壁蹴り性能
        float wallKick = std::clamp(leg.wallKickMult / 1.35f, 0.10f, 1.0f);
        outValues = { walkSpd, dashSpd, jumpPow, hoverPow, wallKick };
    }
}

void CustomizeScene::StartExitTransition(bool saveChanges)
{
    auto* mgr = PlayerCustomizeManager::GetInstance();
    if (saveChanges) {
        ApplySelectionToManager();
        mgr->Save();
        if (decideSE_ != 0) {
            Audio::GetInstance()->PlayAudio(decideSE_, false, 0.6f, "SE");
        }
    } else {
        mgr->SetMainWeapon(initialWeapon_);
        mgr->SetLegPart(initialLeg_);
        equipmentVisual_.RefreshFromManager();
        if (cancelSE_ != 0) {
            Audio::GetInstance()->PlayAudio(cancelSE_, false, 0.5f, "SE");
        }
    }

    isTransitioning_ = true;
    Fade::GetInstance()->StartFadeOut(fadeOutDuration_);
}

void CustomizeScene::Update()
{
#ifdef USE_IMGUI
    EditorManager::GetInstance()->RegisterInspectorItem("SceneSettings", "CustomizeScene Settings", "", [this]() {
        auto* mgr = PlayerCustomizeManager::GetInstance();
        ImGui::Text("Current Weapon: %s", mgr->GetCurrentMainWeapon().name.c_str());
        ImGui::Text("Current Leg: %s", mgr->GetCurrentLegPart().name.c_str());
        ImGui::Separator();
        ImGui::DragFloat3("Camera Pos", &cameraPos_.x, 0.05f);
        ImGui::DragFloat3("Camera Target", &cameraTarget_.x, 0.05f);
        ImGui::DragFloat3("Player Pos", &playerPos_.x, 0.05f);
        ImGui::DragFloat("Player Scale", &playerScale_, 0.05f, 0.5f, 4.0f);
        ImGui::DragFloat("Preview Yaw", &previewYaw_, 0.05f);
        ImGui::DragFloat("Auto Rotate Speed", &autoRotateSpeed_, 0.05f, -3.0f, 3.0f);
        ImGui::Separator();
        ImGui::DragFloat2("Panel Center", &panelCenter_.x, 2.0f);
        ImGui::DragFloat2("Panel Size", &panelSize_.x, 2.0f);
        ImGui::Separator();
        if (ImGui::Button("Save & Back to StageSelect", ImVec2(220, 30))) {
            if (!isTransitioning_) {
                StartExitTransition(true);
            }
        }
    });

    EditorManager::GetInstance()->RegisterInstance("CustomizePlayer", "Player", "Scene Objects", playerObject_.get());
    EditorManager::GetInstance()->RegisterInstance("CustomizeSkyBox", "SkyBox", "Scene Objects", skyBox_.get());
#endif

    if (!BeginSimulationFrame()) {
        if (activeCamera_) {
            activeCamera_->Update();
        }
        if (playerObject_) {
            playerObject_->UpdateMatrixForCamera(activeCamera_);
        }
        if (terrain_) {
            terrain_->SetCamera(activeCamera_);
            terrain_->Update();
        }
        return;
    }

    constexpr float kDeltaTime = 1.0f / 60.0f;
    uiAnimTimer_ += kDeltaTime;

    // カメラ姿勢更新
    if (activeCamera_) {
        activeCamera_->SetTranslate(cameraPos_);
        Vector3 diff = {
            cameraTarget_.x - cameraPos_.x,
            cameraTarget_.y - cameraPos_.y,
            cameraTarget_.z - cameraPos_.z
        };
        float horizDist = std::sqrt(diff.x * diff.x + diff.z * diff.z);
        activeCamera_->SetRotate({ std::atan2(-diff.y, horizDist), std::atan2(diff.x, diff.z), 0.0f });
        activeCamera_->Update();
    }

    UpdateStickInput();
    auto* input = Input::GetInstance();

    // 遷移中・フェード中でなければ入力を受け付ける
    if (!isTransitioning_ && !Fade::GetInstance()->IsFading()) {
        // 1. カテゴリ切替 (左右 / A・D / Tab / LB・RB)
        bool switchCategory =
            input->TriggerKeyDown(DIK_LEFT) || input->TriggerKeyDown(DIK_RIGHT) ||
            input->TriggerKeyDown(DIK_A) || input->TriggerKeyDown(DIK_D) ||
            input->TriggerKeyDown(DIK_TAB) ||
            input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_LEFT) ||
            input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_RIGHT) ||
            input->TriggerPadDown(0, XINPUT_GAMEPAD_LEFT_SHOULDER) ||
            input->TriggerPadDown(0, XINPUT_GAMEPAD_RIGHT_SHOULDER) ||
            stickTrigLeft_ || stickTrigRight_;

        if (switchCategory) {
            activeCategory_ = (activeCategory_ == Category::MainWeapon) ? Category::LegPart : Category::MainWeapon;
            if (selectSE_ != 0) {
                Audio::GetInstance()->PlayAudio(selectSE_, false, 0.45f, "SE");
            }
        }

        // 2. パーツ選択 (上下 / W・S / 左スティック上下)
        bool moveUp = input->TriggerKeyDown(DIK_UP) || input->TriggerKeyDown(DIK_W) ||
                      input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_UP) || stickTrigUp_;
        bool moveDown = input->TriggerKeyDown(DIK_DOWN) || input->TriggerKeyDown(DIK_S) ||
                        input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_DOWN) || stickTrigDown_;

        if (moveUp || moveDown) {
            int dir = moveDown ? 1 : -1;
            if (activeCategory_ == Category::MainWeapon) {
                const int count = static_cast<int>(MainWeaponType::Count);
                selectedWeaponIndex_ = (selectedWeaponIndex_ + dir + count) % count;
            } else {
                const int count = static_cast<int>(LegPartType::Count);
                selectedLegIndex_ = (selectedLegIndex_ + dir + count) % count;
            }
            ApplySelectionToManager();
            if (selectSE_ != 0) {
                Audio::GetInstance()->PlayAudio(selectSE_, false, 0.45f, "SE");
            }
        }

        // 3. 3Dモデル回転 (Q/E または 右スティックX)
        float manualRot = 0.0f;
        if (input->PushedKeyDown(DIK_Q)) manualRot -= 1.0f;
        if (input->PushedKeyDown(DIK_E)) manualRot += 1.0f;
        XINPUT_STATE padState{};
        if (input->GetJoyStick(0, padState)) {
            float rx = static_cast<float>(padState.Gamepad.sThumbRX) / 32767.0f;
            if (std::fabs(rx) > 0.25f) {
                manualRot += rx;
            }
        }

        if (std::fabs(manualRot) > 0.01f) {
            previewYaw_ += manualRot * manualRotateSpeed_ * kDeltaTime;
        } else {
            previewYaw_ += autoRotateSpeed_ * kDeltaTime;
        }

        // 4. 決定して保存・ステージセレクトへ戻る (Enter / Space / A)
        if (input->TriggerKeyDown(DIK_RETURN) || input->TriggerKeyDown(DIK_SPACE) ||
            input->TriggerPadDown(0, XINPUT_GAMEPAD_A)) {
            StartExitTransition(true);
        }

        // 5. キャンセル（初期装備へ戻して戻る: ESC / B）
        if (input->TriggerKeyDown(DIK_ESCAPE) || input->TriggerPadDown(0, XINPUT_GAMEPAD_B)) {
            StartExitTransition(false);
        }
    }

    // フェードアウト完了後に StageSelectScene へ遷移
    if (isTransitioning_ && !Fade::GetInstance()->IsFading()) {
        SceneManager::GetInstance()->ChangeScene("StageSelectScene");
        return;
    }

    // 背景・地形の更新
    if (stageBackground_) {
        stageBackground_->SetCamera(activeCamera_);
        stageBackground_->Update();
    }
    if (terrain_) {
        terrain_->SetCamera(activeCamera_);
        terrain_->Update();
    }

    // プレイヤー＆換装装備ビジュアルの更新
    if (playerObject_) {
        playerObject_->SetCamera(activeCamera_);
        Player::ApplySubPartWalkAnimation(
            playerObject_.get(), playerPos_, { 0.0f, previewYaw_, 0.0f },
            playerAnimTimer_, kDeltaTime, false, true);
        const Vector3 animScale = playerObject_->GetScale();
        playerObject_->SetScale({
            animScale.x * playerScale_,
            animScale.y * playerScale_,
            animScale.z * playerScale_
        });
        playerObject_->Update();
        equipmentVisual_.Update(playerObject_.get(), activeCamera_);
    }

    // 2D UI更新
    UpdateUI();
}

void CustomizeScene::UpdateUI()
{
    if (panelOuterBg_) {
        panelOuterBg_->SetPosition(panelCenter_);
        panelOuterBg_->SetSize({ panelSize_.x + 8.0f, panelSize_.y + 8.0f });
        panelOuterBg_->Update();
    }
    if (panelInnerBg_) {
        panelInnerBg_->SetPosition(panelCenter_);
        panelInnerBg_->SetSize(panelSize_);
        panelInnerBg_->Update();
    }
    if (headerSprite_) {
        headerSprite_->SetPosition({ panelCenter_.x, panelCenter_.y - 242.0f });
        headerSprite_->Update();
    }

    // カテゴリタブの強調表示
    const bool isWeaponTab = (activeCategory_ == Category::MainWeapon);
    if (tabWeaponSprite_) {
        tabWeaponSprite_->SetPosition({ panelCenter_.x - 132.0f, panelCenter_.y - 174.0f });
        tabWeaponSprite_->SetColor(isWeaponTab ? Vector4{ 1.0f, 0.96f, 0.65f, 1.0f } : Vector4{ 0.55f, 0.60f, 0.68f, 0.78f });
        tabWeaponSprite_->SetSize(isWeaponTab ? Vector2{ 248.0f, 50.0f } : Vector2{ 232.0f, 44.0f });
        tabWeaponSprite_->Update();
    }
    if (tabLegSprite_) {
        tabLegSprite_->SetPosition({ panelCenter_.x + 132.0f, panelCenter_.y - 174.0f });
        tabLegSprite_->SetColor(!isWeaponTab ? Vector4{ 1.0f, 0.96f, 0.65f, 1.0f } : Vector4{ 0.55f, 0.60f, 0.68f, 0.78f });
        tabLegSprite_->SetSize(!isWeaponTab ? Vector2{ 248.0f, 50.0f } : Vector2{ 232.0f, 44.0f });
        tabLegSprite_->Update();
    }

    // パーツカード一覧の配置＆ハイライト
    const float listStartY = panelCenter_.y - 110.0f;
    const float itemStepY = 66.0f;
    const float pulse = 1.0f + 0.02f * std::sin(uiAnimTimer_ * 7.0f);

    auto& activeCards = isWeaponTab ? weaponCardSprites_ : legCardSprites_;
    const int activeIdx = isWeaponTab ? selectedWeaponIndex_ : selectedLegIndex_;

    for (int i = 0; i < static_cast<int>(activeCards.size()); ++i) {
        if (!activeCards[i]) continue;
        const bool isSel = (i == activeIdx);
        const Vector2 pos = { panelCenter_.x, listStartY + itemStepY * static_cast<float>(i) };
        activeCards[i]->SetPosition(pos);
        activeCards[i]->SetSize(isSel ? Vector2{ 496.0f * pulse, 58.0f * pulse } : Vector2{ 480.0f, 54.0f });
        activeCards[i]->SetColor(isSel ? Vector4{ 1.0f, 1.0f, 1.0f, 1.0f } : Vector4{ 0.68f, 0.72f, 0.78f, 0.85f });
        activeCards[i]->Update();
    }

    if (selectionFrameSprite_) {
        const Vector2 selPos = { panelCenter_.x, listStartY + itemStepY * static_cast<float>(activeIdx) };
        selectionFrameSprite_->SetPosition(selPos);
        selectionFrameSprite_->SetSize({ 506.0f * pulse, 64.0f * pulse });
        selectionFrameSprite_->Update();
    }

    // ステータスバーのスムーズ補間更新
    std::array<float, kStatBarCount> targetStats{};
    ComputeTargetStatBars(targetStats);

    if (statBgSprite_) {
        statBgSprite_->SetPosition({ panelCenter_.x, panelCenter_.y + 186.0f });
        statBgSprite_->Update();
    }
    if (statLabelWeaponSprite_) {
        statLabelWeaponSprite_->SetPosition({ panelCenter_.x - 180.0f, panelCenter_.y + 186.0f });
        statLabelWeaponSprite_->Update();
    }
    if (statLabelLegSprite_) {
        statLabelLegSprite_->SetPosition({ panelCenter_.x - 180.0f, panelCenter_.y + 186.0f });
        statLabelLegSprite_->Update();
    }

    const float barStartX = panelCenter_.x - 95.0f;
    const float barStartY = panelCenter_.y + 124.0f;
    const float barPitchY = 31.0f;
    const float barMaxWidth = 340.0f;
    const float barHeight = 16.0f;
    const Vector4 fillColor = isWeaponTab
        ? Vector4{ 0.28f, 0.80f, 1.0f, 1.0f }
        : Vector4{ 0.98f, 0.72f, 0.24f, 1.0f };

    for (int i = 0; i < kStatBarCount; ++i) {
        currentStatValues_[i] += (targetStats[i] - currentStatValues_[i]) * 0.20f;
        const float y = barStartY + barPitchY * static_cast<float>(i);

        if (statBarBgSprites_[i]) {
            statBarBgSprites_[i]->SetPosition({ barStartX, y });
            statBarBgSprites_[i]->SetSize({ barMaxWidth, barHeight });
            statBarBgSprites_[i]->Update();
        }
        if (statBarFillSprites_[i]) {
            statBarFillSprites_[i]->SetPosition({ barStartX, y });
            statBarFillSprites_[i]->SetSize({ (std::max)(4.0f, barMaxWidth * currentStatValues_[i]), barHeight });
            statBarFillSprites_[i]->SetColor(fillColor);
            statBarFillSprites_[i]->Update();
        }
    }

    if (guideFooterSprite_) {
        guideFooterSprite_->Update();
    }
}

void CustomizeScene::Draw()
{
    // --- 3D描画 ---
    if (skyBox_) {
        skyBox_->Draw();
    }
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

    // --- 2D UI描画 ---
    if (panelOuterBg_) panelOuterBg_->Draw();
    if (panelInnerBg_) panelInnerBg_->Draw();
    if (headerSprite_) headerSprite_->Draw();
    if (tabWeaponSprite_) tabWeaponSprite_->Draw();
    if (tabLegSprite_) tabLegSprite_->Draw();

    if (selectionFrameSprite_) selectionFrameSprite_->Draw();

    const bool isWeaponTab = (activeCategory_ == Category::MainWeapon);
    const auto& activeCards = isWeaponTab ? weaponCardSprites_ : legCardSprites_;
    for (const auto& card : activeCards) {
        if (card) {
            card->Draw();
        }
    }

    if (statBgSprite_) statBgSprite_->Draw();
    if (isWeaponTab) {
        if (statLabelWeaponSprite_) statLabelWeaponSprite_->Draw();
    } else {
        if (statLabelLegSprite_) statLabelLegSprite_->Draw();
    }
    for (int i = 0; i < kStatBarCount; ++i) {
        if (statBarBgSprites_[i]) statBarBgSprites_[i]->Draw();
        if (statBarFillSprites_[i]) statBarFillSprites_[i]->Draw();
    }

    if (guideFooterSprite_) guideFooterSprite_->Draw();
}

bool CustomizeScene::SaveSceneConfig()
{
    JsonManager::json root;
    root["cameraPos"] = { cameraPos_.x, cameraPos_.y, cameraPos_.z };
    root["cameraTarget"] = { cameraTarget_.x, cameraTarget_.y, cameraTarget_.z };
    root["playerPos"] = { playerPos_.x, playerPos_.y, playerPos_.z };
    root["playerScale"] = playerScale_;
    root["previewYaw"] = previewYaw_;
    root["autoRotateSpeed"] = autoRotateSpeed_;
    root["panelCenter"] = { panelCenter_.x, panelCenter_.y };
    root["panelSize"] = { panelSize_.x, panelSize_.y };
    root["fadeInDuration"] = fadeInDuration_;
    root["fadeOutDuration"] = fadeOutDuration_;
    return JsonManager::GetInstance()->Save("resources/config/scenes/CustomizeScene.json", root);
}

bool CustomizeScene::LoadSceneConfig()
{
    bool ok = false;
    auto root = JsonManager::GetInstance()->LoadDirect("resources/config/scenes/CustomizeScene.json", &ok);
    if (!ok) return false;

    auto loadVec3 = [&](const char* key, Vector3& dst) {
        if (root.contains(key) && root[key].is_array() && root[key].size() == 3) {
            dst = { root[key][0].get<float>(), root[key][1].get<float>(), root[key][2].get<float>() };
        }
    };
    auto loadVec2 = [&](const char* key, Vector2& dst) {
        if (root.contains(key) && root[key].is_array() && root[key].size() == 2) {
            dst = { root[key][0].get<float>(), root[key][1].get<float>() };
        }
    };

    loadVec3("cameraPos", cameraPos_);
    loadVec3("cameraTarget", cameraTarget_);
    loadVec3("playerPos", playerPos_);
    if (root.contains("playerScale")) playerScale_ = root["playerScale"].get<float>();
    loadVec2("panelCenter", panelCenter_);
    loadVec2("panelSize", panelSize_);
    if (root.contains("previewYaw")) previewYaw_ = root["previewYaw"].get<float>();
    if (root.contains("autoRotateSpeed")) autoRotateSpeed_ = root["autoRotateSpeed"].get<float>();
    if (root.contains("fadeInDuration")) fadeInDuration_ = root["fadeInDuration"].get<float>();
    if (root.contains("fadeOutDuration")) fadeOutDuration_ = root["fadeOutDuration"].get<float>();
    return true;
}
