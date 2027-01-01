#include "StageSelectScene.h"
#include "Phase.h"
#include "SceneManager.h"
#include "GameScene.h"
#include "TextureManager.h"
#include "LightManager.h"
#include "Object3dCommon.h"
#include "ModelManager.h"
#include "Input.h"
#include "Fade.h"
#include "imgui.h"
#include "EditorManager.h"
#include "JsonManager.h"
#include "Player.h"
#include "WinApp.h"
#include <algorithm>
#include <numbers>
#include <cmath>
#include <filesystem>
#include <Windows.h>

using namespace F9Engine;


StageSelectScene::StageSelectScene() = default;
StageSelectScene::~StageSelectScene() = default;

void StageSelectScene::Initialize()
{
    // カメラ初期化 (画面上部のキューブ群と下部のプレイヤー・中央ガレージが見渡せるアングル)
    camera_ = std::make_unique<Camera>();
    camera_->SetTranslate(cameraPos_);
    cameraMap_["Main"] = std::move(camera_);
    ChangeActiveCamera(cameraMap_["Main"].get());

    // ライト初期化 (GameScene と同じ暖色系ライト)
    LightManager::GetInstance()->AddDirectionalLight({ 1.0f, 0.98f, 0.92f, 1.0f }, { 0.35f, -0.85f, 0.40f }, 1.15f);

    // テクスチャ事前読み込み
    TextureManager::GetInstance()->LoadTexture("resources/stages/maps/863603.png");
    TextureManager::GetInstance()->LoadTexture("resources/textures/common/Yellow.png");

    // スカイボックス初期化
    skyBox_ = std::make_unique<SkyBox>();
    skyBox_->Initialize();
    skyBox_->SetCamera(activeCamera_);
    skyBox_->SetTextureByFilePath("resources/textures/skybox/output_skybox.dds");
    Object3dCommon::GetInstance()->SetDefaultSkyBox(skyBox_.get());

    // ステージリストJSONから有効なステージ＆システム項目を構築
    const std::string kTextureDir = "resources/ui/stage_select/";
    LoadStageList("resources/config/stage_list.json");

    // ModelManager を使ってキューブモデルを生成
    ModelManager::GetInstance()->CreateBoxModel("StageSelectCube");

    auto resolveTexturePath = [&](const std::string& path) -> std::string {
        if (path.empty()) {
            return "";
        }
        if (path.find('/') != std::string::npos || path.find('\\') != std::string::npos) {
            return path;
        }
        return kTextureDir + path;
    };

    // 各項目に対応するキューブオブジェクトを生成
    cubeObjects_.clear();
    customizeItemIndex_ = -1;
    for (size_t i = 0; i < itemList_.size(); ++i) {
        if (itemList_[i].type == ItemType::Customize) {
            customizeItemIndex_ = static_cast<int>(i);
        }
        auto cube = std::make_unique<Object3d>();
        cube->Initialize();
        cube->SetModel("StageSelectCube");
        const std::string resolvedIconPath = resolveTexturePath(itemList_[i].iconPath);
        if (!resolvedIconPath.empty()) {
            TextureManager::GetInstance()->LoadTexture(resolvedIconPath);
            cube->SetTexture(resolvedIconPath);
        }
        cube->SetCamera(activeCamera_);
        cubeObjects_.push_back(std::move(cube));

        // ステージテロップ用スプライトの生成（キューブの下に表示）
        const std::string resolvedTelopPath = resolveTexturePath(itemList_[i].telopPath);
        if (!resolvedTelopPath.empty() &&
            telopSprites_.find(resolvedTelopPath) == telopSprites_.end()) {
            TextureManager::GetInstance()->LoadTexture(resolvedTelopPath);
            auto telop = std::make_unique<Sprite>();
            telop->Initialize(resolvedTelopPath);
            telop->SetAnchorPoint({ 0.5f, 0.5f });
            telop->SetSize({ 340.0f, 68.0f });
            telop->SetPosition({ static_cast<float>(WinApp::kClientWidth) * 0.5f, 365.0f });
            telop->Update();
            telopSprites_[resolvedTelopPath] = std::move(telop);
        }
        itemList_[i].telopPath = resolvedTelopPath;
    }

    // 換装項目キューブに併設する小屋ガレージモデルの読み込み＆生成
    ModelManager::GetInstance()->LoadModel("resources/models/garage/", "garage.obj");
    garageObject_ = std::make_unique<Object3d>();
    garageObject_->Initialize();
    garageObject_->SetModel("garage.obj");
    garageObject_->SetTexture("resources/models/garage/garage.png");
    garageObject_->SetCamera(activeCamera_);

    // 画面右下の換装ショートカット案内スプライト
    const std::string shortcutHintPath = kTextureDir + "CustomizeShortcutHint.png";
    TextureManager::GetInstance()->LoadTexture(shortcutHintPath);
    customizeShortcutSprite_ = std::make_unique<Sprite>();
    customizeShortcutSprite_->Initialize(shortcutHintPath);
    customizeShortcutSprite_->SetAnchorPoint(Anchor::Center);
    customizeShortcutSprite_->SetSize({ 300.0f, 46.0f });
    customizeShortcutSprite_->SetPosition({
        static_cast<float>(WinApp::kClientWidth) - 175.0f,
        static_cast<float>(WinApp::kClientHeight) - 42.0f
    });
    customizeShortcutSprite_->Update();

    // --- 平原テラインの生成 (X軸方向に道を通す) ---
    terrain_ = Terrain::CreatePlain(activeCamera_, { 0.0f, playerPos_.y - 0.50f, playerPos_.z }, 160.0f, 160.0f, 1, 2.0f);

    // --- 背景シリンダ（青空＋遠景山並み）の生成 ---
    stageBackground_ = std::make_unique<StageBackground>();
    stageBackground_->Initialize(nullptr, activeCamera_, StageBackground::CreateDefaultConfig());

    // --- プレイヤーモデルとアニメーションの生成 ---
    ModelManager::GetInstance()->LoadModel("resources/models/player/", "player.obj");
    playerObject_ = std::make_unique<Object3d>();
    playerObject_->Initialize();
    playerObject_->SetModel("player.obj");
    playerObject_->SetTexture("resources/models/player/player.png");
    Player::BindDefaultSubParts(playerObject_.get());
    playerObject_->SetTranslate(playerPos_);
    playerObject_->SetRotate(playerRotate_);
    playerObject_->SetCamera(activeCamera_);

    equipmentVisual_.Initialize(activeCamera_);






    selectedIndex_ = 0;
    currentAngle_ = 0.0f;
    targetAngle_ = 0.0f;
    isDecided_ = false;
    decisionBlinkTimer_ = 0.0f;
    exitDirection_ = ExitDirection::None;
    exitTimer_ = 0.0f;
    isFadeStarted_ = false;
    isPlayerEnteredGarage_ = false;
    garageZoomOffsetZ_ = 0.0f;
    garagePopProgress_ = 0.0f;

    // ヌルポインタ・ステージJSON・モデル欠損の自動チェック（問題があれば選択不可にする）
    ValidateSelectableItems();

    LoadSceneConfig();
    if (activeCamera_) {
        activeCamera_->SetTranslate(cameraPos_);
    }

    // フェードイン開始
    Fade::GetInstance()->StartFadeIn(fadeInDuration_);
    isTransitioning_ = false;
}

void StageSelectScene::Finalize()
{
    cubeObjects_.clear();
    garageObject_.reset();
    telopSprites_.clear();
    customizeShortcutSprite_.reset();
    playerObject_.reset();
    playerAnimation_.reset();
    stageBackground_.reset();
    terrain_.reset();
}

void StageSelectScene::LoadStageList(const std::string& listPath)
{
    itemList_.clear();

    bool ok = false;
    auto listRoot = JsonManager::GetInstance()->LoadDirect(listPath, &ok);
    if (ok && listRoot.is_object() && listRoot.contains("stages") && listRoot["stages"].is_array()) {
        std::string stageFolder = listRoot.value("stageFolder", "resources/stages/maps");
        while (!stageFolder.empty() && (stageFolder.back() == '/' || stageFolder.back() == '\\')) {
            stageFolder.pop_back();
        }

        for (const auto& entry : listRoot["stages"]) {
            if (!entry.is_object()) {
                continue;
            }
            // 無効化されているステージは表示しない
            if (!entry.value("enabled", true)) {
                continue;
            }

            std::string rawPath = entry.value("path", entry.value("file", ""));
            if (rawPath.empty()) {
                continue;
            }

            std::string stagePath = rawPath;
            if (rawPath.find('/') == std::string::npos && rawPath.find('\\') == std::string::npos && !stageFolder.empty()) {
                stagePath = stageFolder + "/" + rawPath;
            }

            SelectItem item;
            item.type = ItemType::Stage;
            item.name = rawPath;
            item.filePath = stagePath;
            item.isSelectable = entry.value("selectable", true);

            // 各ステージJSONから表示名・説明・アイコン・テロップを読み込む
            if (std::filesystem::exists(stagePath)) {
                bool stageOk = false;
                auto stageJson = JsonManager::GetInstance()->LoadDirect(stagePath, &stageOk);
                if (stageOk && stageJson.is_object()) {
                    item.name        = stageJson.value("display_name", stageJson.value("name", rawPath));
                    item.description = stageJson.value("description", "");
                    item.iconPath    = stageJson.value("select_icon", "");
                    item.telopPath   = stageJson.value("select_telop", "");
                }
            }

            // リスト側で個別指定がある場合は上書きする
            if (entry.contains("name") && entry["name"].is_string()) {
                item.name = entry["name"].get<std::string>();
            }
            if (entry.contains("description") && entry["description"].is_string()) {
                item.description = entry["description"].get<std::string>();
            }
            if (entry.contains("select_icon") && entry["select_icon"].is_string()) {
                item.iconPath = entry["select_icon"].get<std::string>();
            }
            if (entry.contains("select_telop") && entry["select_telop"].is_string()) {
                item.telopPath = entry["select_telop"].get<std::string>();
            }

            itemList_.push_back(std::move(item));
        }
    } else {
        OutputDebugStringA(("[StageSelectScene] Failed to load stage list: " + listPath + "\n").c_str());
    }

    // システム項目（Customize / Title に戻る）を末尾に追加
    itemList_.push_back({ ItemType::Customize, "Customize", "", "武器・足パーツを換装するガレージ", "resources/ui/stage_select/Customize.png", true, "resources/ui/stage_select/telop_customize.png" });
    itemList_.push_back({ ItemType::BackToTitle, "Title に戻る", "", "タイトル画面に戻ります", "resources/ui/stage_select/Back.png", true, "" });
}

void StageSelectScene::MoveSelection(int direction)
{
    const int itemCount = static_cast<int>(itemList_.size());
    if (itemCount <= 0) {
        return;
    }
    // 選択可能な項目が見つかるまで指定方向に進める (一周したら現状維持)
    int index = selectedIndex_;
    for (int step = 0; step < itemCount; ++step) {
        index = (index + direction + itemCount) % itemCount;
        if (CanSelectItem(index)) {
            selectedIndex_ = index;
            return;
        }
    }
}

bool StageSelectScene::CanSelectItem(int index) const
{
    if (index < 0 || index >= static_cast<int>(itemList_.size())) {
        return false;
    }
    if (index >= static_cast<int>(cubeObjects_.size()) || !cubeObjects_[index]) {
        return false;
    }
    return itemList_[index].isSelectable;
}

bool StageSelectScene::ValidateStageItem(const SelectItem& item, std::string& outReason) const
{
    if (item.type != ItemType::Stage) {
        return true;
    }
    if (item.filePath.empty() || !std::filesystem::exists(item.filePath)) {
        outReason = "Stage JSON not found";
        return false;
    }

    bool ok = false;
    auto root = JsonManager::GetInstance()->LoadDirect(item.filePath, &ok);
    if (!ok || !root.is_object() || !root.contains("objects") || !root["objects"].is_array()) {
        outReason = "Invalid stage JSON";
        return false;
    }

    auto isProceduralModel = [](const std::string& fileName) {
        return fileName.empty() ||
               fileName == "box" ||
               fileName == "terrain_grid" ||
               fileName == "ring_island" ||
               fileName == "prop_plane";
    };

    for (const auto& obj : root["objects"]) {
        if (!obj.is_object() || obj.value("disabled", false)) {
            continue;
        }
        const std::string objType = obj.value("object_type", "");
        if (objType == "BLOCK" || objType == "PROP" || objType == "TERRAIN") {
            const std::string fileName = obj.value("file_name", "");
            if (!isProceduralModel(fileName)) {
                const std::string modelDir = obj.value("model_dir", "resources/stages/maps");
                const std::string fullPath = modelDir.empty() ? fileName : (modelDir + "/" + fileName);
                if (!std::filesystem::exists(fullPath)) {
                    outReason = "Missing model: " + fullPath;
                    return false;
                }
            }
        }
    }

    return true;
}

void StageSelectScene::ValidateSelectableItems()
{
    for (size_t i = 0; i < itemList_.size(); ++i) {
        if (i >= cubeObjects_.size() || !cubeObjects_[i]) {
            itemList_[i].isSelectable = false;
            itemList_[i].description += " [Invalid: nullptr object]";
            OutputDebugStringA(("[StageSelectScene] Disabled item (nullptr cube): " + itemList_[i].name + "\n").c_str());
            continue;
        }

        if (itemList_[i].isSelectable) {
            std::string reason;
            if (!ValidateStageItem(itemList_[i], reason)) {
                itemList_[i].isSelectable = false;
                itemList_[i].description += " [Invalid: " + reason + "]";
                OutputDebugStringA(("[StageSelectScene] Auto-disabled stage '" + itemList_[i].name + "': " + reason + "\n").c_str());
            }
        }
    }

    // 初期選択が選択不可の場合は、最初の選択可能な項目へ自動移動
    if (!CanSelectItem(selectedIndex_)) {
        MoveSelection(1);
    }
}

void StageSelectScene::Update()
{
#ifdef USE_IMGUI
    EditorManager::GetInstance()->RegisterInspectorItem("SceneSettings", "StageSelect Settings", "", [this]() {
        const int count = static_cast<int>(itemList_.size());
        if (count > 0 && selectedIndex_ >= 0 && selectedIndex_ < count) {
            ImGui::Text("Current Selection: %s", itemList_[selectedIndex_].name.c_str());
            ImGui::TextDisabled("Description: %s", itemList_[selectedIndex_].description.c_str());
            if (itemList_[selectedIndex_].type == ItemType::Stage) {
                ImGui::Text("File: %s", itemList_[selectedIndex_].filePath.c_str());
            }
        }
        ImGui::Separator();

        for (int i = 0; i < count; ++i) {
            ImGui::PushID(i);
            if (ImGui::Checkbox("##Selectable", &itemList_[i].isSelectable)) {
                if (!CanSelectItem(selectedIndex_)) {
                    MoveSelection(1);
                }
            }
            ImGui::SameLine();
            if (itemList_[i].isSelectable) {
                ImGui::RadioButton(itemList_[i].name.c_str(), &selectedIndex_, i);
            } else {
                ImGui::TextDisabled("%s (Locked)", itemList_[i].name.c_str());
            }
            ImGui::PopID();
        }

        ImGui::Separator();
        ImGui::Text("--- Layout Adjustments ---");
        ImGui::DragFloat3("Camera Pos", &cameraPos_.x, 0.05f);
        ImGui::DragFloat3("Ring Center", &ringCenter_.x, 0.1f);
        ImGui::DragFloat("Ring Radius", &ringRadius_, 0.1f, 0.5f, 10.0f);
        ImGui::DragFloat("Cube Selected Scale", &cubeSelectedScale_, 0.02f, 0.05f, 2.0f);
        ImGui::DragFloat("Cube Normal Scale", &cubeNormalScale_, 0.02f, 0.05f, 2.0f);
        ImGui::DragFloat3("Garage Base Pos", &garageBasePos_.x, 0.05f);
        ImGui::DragFloat("Garage Scale", &garageScale_, 0.05f, 0.2f, 5.0f);
        ImGui::DragFloat("Garage Rotate Y", &garageRotateY_, 0.05f, -3.14f, 3.14f);
        ImGui::DragFloat("Garage Buried Depth", &garageBuriedDepth_, 0.05f, 0.2f, 5.0f);
        ImGui::DragFloat("Garage Pop Speed", &garagePopSpeed_, 0.1f, 0.5f, 10.0f);
        ImGui::Separator();
        ImGui::DragFloat3("Player Pos", &playerPos_.x, 0.1f);
        ImGui::DragFloat3("Player Rotate", &playerRotate_.x, 0.05f);

        ImGui::Separator();
        if (ImGui::Button("Decide / Start", ImVec2(120, 30))) {
            if (!isDecided_ && CanSelectItem(selectedIndex_)) {
                isDecided_ = true;
                decisionBlinkTimer_ = 0.0f;
                exitTimer_ = 0.0f;
                isFadeStarted_ = false;
                if (itemList_[selectedIndex_].type == ItemType::Stage) {
                    nextSceneName_ = "GameScene";
                    GameScene::SetSelectedStagePath(itemList_[selectedIndex_].filePath);
                    exitDirection_ = ExitDirection::Right;
                } else if (itemList_[selectedIndex_].type == ItemType::Customize) {
                    nextSceneName_ = "CustomizeScene";
                    exitDirection_ = ExitDirection::IntoGarage;
                } else {
                    nextSceneName_ = "TitleScene";
                    exitDirection_ = ExitDirection::Left;
                }
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Open Customize", ImVec2(130, 30))) {
            if (!isDecided_) {
                isDecided_ = true;
                decisionBlinkTimer_ = 0.0f;
                exitTimer_ = 0.0f;
                isFadeStarted_ = false;
                if (customizeItemIndex_ >= 0) {
                    selectedIndex_ = customizeItemIndex_;
                }
                nextSceneName_ = "CustomizeScene";
                exitDirection_ = ExitDirection::IntoGarage;
            }
        }
    });

    // 全インスタンスをテンプレート経由でHierarchyへ登録
    EditorManager::GetInstance()->RegisterInstance("SelectPlayer", "Player", "Scene Objects", playerObject_.get(), [this]() {
        ImGui::DragFloat3("Player Pos", &playerPos_.x, 0.1f);
        ImGui::DragFloat3("Player Rotate", &playerRotate_.x, 0.05f);
    });
    EditorManager::GetInstance()->RegisterInstance("SelectGarage", "CustomizeGarage", "Scene Objects", garageObject_.get(), [this]() {
        ImGui::DragFloat3("Garage Base Pos", &garageBasePos_.x, 0.05f);
        ImGui::DragFloat("Garage Scale", &garageScale_, 0.05f, 0.2f, 5.0f);
        ImGui::DragFloat("Garage Rotate Y", &garageRotateY_, 0.05f, -3.14f, 3.14f);
        ImGui::DragFloat("Garage Buried Depth", &garageBuriedDepth_, 0.05f, 0.2f, 5.0f);
        ImGui::DragFloat("Garage Pop Speed", &garagePopSpeed_, 0.1f, 0.5f, 10.0f);
    });
    EditorManager::GetInstance()->RegisterInstance("SelectSkyBox", "SkyBox", "Scene Objects", skyBox_.get());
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

    if (activeCamera_) {
        activeCamera_->SetTranslate({ cameraPos_.x, cameraPos_.y, cameraPos_.z + garageZoomOffsetZ_ });
        activeCamera_->Update();
    }

    auto* input = Input::GetInstance();
    const int itemCount = static_cast<int>(itemList_.size());

    // 決定前かつフェード中でなければ入力を受け付ける
    if (!isDecided_ && !Fade::GetInstance()->IsFading() && itemCount > 0) {
        // 左右キー / 上下キー / WASD / ゲームパッドで選択切り替え
        if (input->TriggerKeyDown(DIK_LEFT) || input->TriggerKeyDown(DIK_UP) ||
            input->TriggerKeyDown(DIK_A) || input->TriggerKeyDown(DIK_W) ||
            input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_LEFT) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_UP)) {
            MoveSelection(-1);
        }
        if (input->TriggerKeyDown(DIK_RIGHT) || input->TriggerKeyDown(DIK_DOWN) ||
            input->TriggerKeyDown(DIK_D) || input->TriggerKeyDown(DIK_S) ||
            input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_RIGHT) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_DOWN)) {
            MoveSelection(1);
        }

        // 決定 (Enter / Space / Aボタン) ※選択可能な項目のみ
        if ((input->TriggerKeyDown(DIK_RETURN) || input->TriggerKeyDown(DIK_SPACE) || input->TriggerPadDown(0, XINPUT_GAMEPAD_A)) &&
            CanSelectItem(selectedIndex_)) {
            isDecided_ = true;
            decisionBlinkTimer_ = 0.0f;
            exitTimer_ = 0.0f;
            isFadeStarted_ = false;
            if (itemList_[selectedIndex_].type == ItemType::Stage) {
                nextSceneName_ = "GameScene";
                GameScene::SetSelectedStagePath(itemList_[selectedIndex_].filePath);
                exitDirection_ = ExitDirection::Right; // 右へ退場
            } else if (itemList_[selectedIndex_].type == ItemType::Customize) {
                nextSceneName_ = "CustomizeScene";
                exitDirection_ = ExitDirection::IntoGarage; // 奥のガレージ小屋へ駆け込んで入る
            } else {
                nextSceneName_ = "TitleScene";
                exitDirection_ = ExitDirection::Left;  // 方向転換して左へ退場
            }
        }

        // 専用ショートカット (Cキー / パッドYボタン) で即座に換装シーンへ遷移
        if (!isDecided_ && (input->TriggerKeyDown(DIK_C) || input->TriggerPadDown(0, XINPUT_GAMEPAD_Y))) {
            isDecided_ = true;
            decisionBlinkTimer_ = 0.0f;
            exitTimer_ = 0.0f;
            isFadeStarted_ = false;
            if (customizeItemIndex_ >= 0) {
                selectedIndex_ = customizeItemIndex_;
            }
            nextSceneName_ = "CustomizeScene";
            exitDirection_ = ExitDirection::IntoGarage;
        }

        // 戻る (Escape / Bボタン) は直接タイトル戻り
        if (input->TriggerKeyDown(DIK_ESCAPE) || input->TriggerPadDown(0, XINPUT_GAMEPAD_B)) {
            isDecided_ = true;
            decisionBlinkTimer_ = 0.0f;
            exitTimer_ = 0.0f;
            isFadeStarted_ = false;
            nextSceneName_ = "TitleScene";
            exitDirection_ = ExitDirection::Left; // 方向転換して左へ退場
        }
    }

    // --- プレイヤー退場演出の更新 ---
    if (exitDirection_ != ExitDirection::None) {
        constexpr float kDeltaTime = 1.0f / 60.0f;
        const float exitSpeed = 7.5f; // 画面外へ走る速度

        if (exitDirection_ == ExitDirection::Right) {
            exitTimer_ += kDeltaTime;
            // 右へ前進
            playerRotate_.y = playerBaseRotateY_;
            playerPos_.x += exitSpeed * kDeltaTime;
            if (!isFadeStarted_ && exitTimer_ >= 0.8f) {
                isFadeStarted_ = true;
                Fade::GetInstance()->StartFadeOut(fadeOutDuration_);
            }
        } else if (exitDirection_ == ExitDirection::Left) {
            exitTimer_ += kDeltaTime;
            // 逆方向（左）へ方向転換して前進
            playerRotate_.y = -playerBaseRotateY_;
            playerPos_.x -= exitSpeed * kDeltaTime;
            if (!isFadeStarted_ && exitTimer_ >= 0.8f) {
                isFadeStarted_ = true;
                Fade::GetInstance()->StartFadeOut(fadeOutDuration_);
            }
        } else if (exitDirection_ == ExitDirection::IntoGarage) {
            // 別項目からショートカットした場合は、ガレージが75%以上生えてから駆け込む
            if (garagePopProgress_ >= 0.75f) {
                exitTimer_ += kDeltaTime;

                const float dx = garageBasePos_.x - playerPos_.x;
                const float dz = garageBasePos_.z - playerPos_.z;
                const float dist = std::sqrt(dx * dx + dz * dz);

                // 奥のガレージ方向へスムーズに振り返る
                const float twoPi = 2.0f * std::numbers::pi_v<float>;
                const float targetYaw = std::atan2(dx, dz);
                float yawDiff = std::fmod(targetYaw - playerRotate_.y, twoPi);
                if (yawDiff > std::numbers::pi_v<float>) yawDiff -= twoPi;
                else if (yawDiff < -std::numbers::pi_v<float>) yawDiff += twoPi;
                playerRotate_.y += yawDiff * 0.25f;

                // ガレージのシャッター入口へダッシュ前進
                const float garageRunSpeed = 6.5f;
                if (dist > 0.1f && !isPlayerEnteredGarage_) {
                    playerPos_.x += (dx / dist) * garageRunSpeed * kDeltaTime;
                    playerPos_.z += (dz / dist) * garageRunSpeed * kDeltaTime;
                }

                // ガレージ内部へ到達したらプレイヤーを収容（非表示）してフェードアウト開始
                const float enterThreshold = 0.45f * garageScale_;
                if (!isPlayerEnteredGarage_ && dist <= enterThreshold) {
                    isPlayerEnteredGarage_ = true;
                    if (!isFadeStarted_) {
                        isFadeStarted_ = true;
                        Fade::GetInstance()->StartFadeOut(fadeOutDuration_);
                    }
                }

                // ガレージ方向へカメラをわずかにズームイン
                garageZoomOffsetZ_ += (1.1f - garageZoomOffsetZ_) * 0.08f;

                // フェイルセーフ：一定時間経過で確実にフェード開始
                if (!isFadeStarted_ && exitTimer_ >= 1.1f) {
                    isFadeStarted_ = true;
                    Fade::GetInstance()->StartFadeOut(fadeOutDuration_);
                }
            }
        }
    }

    // フェード完了後のシーン遷移
    if (isFadeStarted_ && !Fade::GetInstance()->IsFading()) {
        SceneManager::GetInstance()->ChangeScene(nextSceneName_);
        return;
    }

    // 決定時点滅タイマーの更新
    if (isDecided_) {
        decisionBlinkTimer_ += 1.0f / 60.0f;
    }

    // --- 環状キューブ配置 & カルーセルアニメーション計算 ---
    if (itemCount > 0) {
        const float twoPi = 2.0f * std::numbers::pi_v<float>;
        const float angleStep = twoPi / static_cast<float>(itemCount);
        // 選択されたインデックスが手前(正面)に来る目標角度
        targetAngle_ = -static_cast<float>(selectedIndex_) * angleStep;

        // 角度のスムーズ補間 (最短回転補間: -π 〜 π に正規化して大回転を防止)
        float diff = targetAngle_ - currentAngle_;
        diff = std::fmod(diff, twoPi);
        if (diff > std::numbers::pi_v<float>) {
            diff -= twoPi;
        } else if (diff < -std::numbers::pi_v<float>) {
            diff += twoPi;
        }
        currentAngle_ += diff * 0.15f;

        for (int i = 0; i < itemCount; ++i) {
            float itemAngle = currentAngle_ + static_cast<float>(i) * angleStep;

            // XZ平面上の円周配置 (手前が -Z 側)
            float x = ringCenter_.x + ringRadius_ * std::sin(itemAngle);
            float z = ringCenter_.z - ringRadius_ * std::cos(itemAngle);
            float y = ringCenter_.y;

            cubeObjects_[i]->SetTranslate({ x, y, z });

            // 選択中のキューブは強調表示、非選択は小型化
            if (i == selectedIndex_) {
                float scale = isDecided_ ? cubeSelectedScale_ * 1.15f : cubeSelectedScale_;
                cubeObjects_[i]->SetScale({ scale, scale, scale });
                // 選択中の自転アニメーション (決定時は高速回転)
                static float spin = 0.0f;
                spin += isDecided_ ? 0.1f : 0.03f;
                cubeObjects_[i]->SetRotate({ 0.3f, spin, 0.0f });
            } else {
                cubeObjects_[i]->SetScale({ cubeNormalScale_, cubeNormalScale_, cubeNormalScale_ });
                // 外側を向くように回転
                cubeObjects_[i]->SetRotate({ 0.0f, itemAngle, 0.0f });
            }

            // 選択不可（ロック中）のキューブは暗く表示して識別しやすくする
            if (itemList_[i].isSelectable) {
                cubeObjects_[i]->SetModelColor({ 1.0f, 1.0f, 1.0f, 1.0f });
            } else {
                cubeObjects_[i]->SetModelColor({ 0.35f, 0.35f, 0.35f, 1.0f });
            }

            cubeObjects_[i]->Update();
        }
    }

    // --- 換装項目選択時に地面から生えてくる小屋ガレージの更新 ---
    if (garageObject_) {
        constexpr float kDeltaTime = 1.0f / 60.0f;
        const bool isCustomizeFocused =
            (selectedIndex_ == customizeItemIndex_) ||
            (isDecided_ && nextSceneName_ == "CustomizeScene");

        if (isCustomizeFocused) {
            garagePopProgress_ = (std::min)(1.0f, garagePopProgress_ + garagePopSpeed_ * kDeltaTime);
        } else {
            garagePopProgress_ = (std::max)(0.0f, garagePopProgress_ - garagePopSpeed_ * 1.25f * kDeltaTime);
        }

        if (garagePopProgress_ > 0.001f) {
            auto easeOutBack = [](float t) -> float {
                constexpr float c1 = 1.70158f;
                constexpr float c3 = c1 + 1.0f;
                float u = t - 1.0f;
                return 1.0f + c3 * u * u * u + c1 * u * u;
            };

            const float heightT = isCustomizeFocused
                ? easeOutBack(garagePopProgress_)
                : (garagePopProgress_ * garagePopProgress_);

            // 平原テライン高さと garage.obj 底面(-0.5)を考慮して接地位置を算出
            const float groundY = playerPos_.y - 0.50f;
            const float targetY = groundY + 0.50f * garageScale_ + garageBasePos_.y;
            const float startY = targetY - garageBuriedDepth_;
            const float currentY = startY + (targetY - startY) * heightT;

            // 地面からニョキッと伸びながら広がるスケール補間
            const float sxz = garageScale_ * (0.35f + 0.65f * (std::min)(1.0f, garagePopProgress_ * 1.3f));
            const float sy = garageScale_ * (0.20f + 0.80f * (std::max)(0.0f, heightT));

            garageObject_->SetTranslate({ garageBasePos_.x, currentY, garageBasePos_.z });
            garageObject_->SetScale({ sxz, sy, sxz });
            garageObject_->SetRotate({ 0.0f, garageRotateY_, 0.0f });
            garageObject_->SetCamera(activeCamera_);
            garageObject_->Update();
        }
    }

    // --- 平原テライン＆背景シリンダの更新 ---
    if (stageBackground_) {
        stageBackground_->SetCamera(activeCamera_);
        stageBackground_->Update();
    }
    if (terrain_) {
        terrain_->SetCamera(activeCamera_);
        terrain_->Update();
    }

    // --- プレイヤーオブジェクトの更新（退場時はダッシュ、通常時は待機アニメーション） ---
    if (playerObject_ && !isPlayerEnteredGarage_) {
        const bool isRunning =
            (exitDirection_ == ExitDirection::Right) ||
            (exitDirection_ == ExitDirection::Left) ||
            (exitDirection_ == ExitDirection::IntoGarage && garagePopProgress_ >= 0.75f);
        playerObject_->SetCamera(activeCamera_);
        Player::ApplySubPartWalkAnimation(playerObject_.get(), playerPos_, playerRotate_, playerAnimTimer_, 1.0f / 60.0f, isRunning, !isRunning);
        playerObject_->Update();
        equipmentVisual_.Update(playerObject_.get(), activeCamera_);
    }
    // --- ステージテロップの更新 ---
    if (selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(itemList_.size())) {
        const std::string& telopPath = itemList_[selectedIndex_].telopPath;
        auto it = telopSprites_.find(telopPath);
        if (it != telopSprites_.end() && it->second) {
            float scale = isDecided_ ? 1.08f : 1.0f;
            it->second->SetSize({ 340.0f * scale, 68.0f * scale });
            it->second->SetPosition({ static_cast<float>(WinApp::kClientWidth) * 0.5f, 365.0f });
            it->second->Update();
        }
    }
    // 換装ショートカット案内スプライトの更新
    if (customizeShortcutSprite_) {
        customizeShortcutSprite_->Update();
    }
}

void StageSelectScene::Draw()
{
    if (skyBox_) {
        skyBox_->Draw();
    }

    // 背景シリンダの描画
    if (stageBackground_) {
        stageBackground_->Draw();
    }

    // 平原テラインの描画
    if (terrain_) {
        terrain_->Draw();
    }

    // プレイヤー＆カスタマイズ装備の描画（ガレージ入室後は非表示）
    if (playerObject_ && !isPlayerEnteredGarage_) {
        playerObject_->Draw();
        equipmentVisual_.Draw();
    }

    // 環状キューブオブジェクトの描画
    for (size_t i = 0; i < cubeObjects_.size(); ++i) {
        if (cubeObjects_[i]) {
            // 決定演出中、選択されたキューブを高速点滅（チカチカ表示）
            if (isDecided_ && static_cast<int>(i) == selectedIndex_) {
                bool isBlinkVisible = (static_cast<int>(decisionBlinkTimer_ * 24.0f) % 2) == 0;
                if (!isBlinkVisible) {
                    continue; // 点滅の消灯フレームは描画をスキップ
                }
            }
            cubeObjects_[i]->Draw();
        }
    }

    // 地面から生えてきた小屋ガレージモデルの描画
    if (garageObject_ && garagePopProgress_ > 0.001f) {
        garageObject_->Draw();
    }

    // 選択中キューブの下にステージテロップを描画
    if (selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(itemList_.size())) {
        const std::string& telopPath = itemList_[selectedIndex_].telopPath;
        auto it = telopSprites_.find(telopPath);
        if (it != telopSprites_.end() && it->second) {
            it->second->Draw();
        }
    }

    // 画面右下の換装ショートカット案内を描画
    if (customizeShortcutSprite_) {
        customizeShortcutSprite_->Draw();
    }
}

bool StageSelectScene::SaveSceneConfig()
{
    JsonManager::json root;
    root["cameraPos"]         = { cameraPos_.x, cameraPos_.y, cameraPos_.z };
    root["ringCenter"]        = { ringCenter_.x, ringCenter_.y, ringCenter_.z };
    root["ringRadius"]        = ringRadius_;
    root["cubeSelectedScale"] = cubeSelectedScale_;
    root["cubeNormalScale"]   = cubeNormalScale_;
    root["garageBasePos"]     = { garageBasePos_.x, garageBasePos_.y, garageBasePos_.z };
    root["garageScale"]       = garageScale_;
    root["garageRotateY"]     = garageRotateY_;
    root["garageBuriedDepth"] = garageBuriedDepth_;
    root["garagePopSpeed"]    = garagePopSpeed_;
    root["playerPos"]         = { playerPos_.x, playerPos_.y, playerPos_.z };
    root["playerRotate"]      = { playerRotate_.x, playerRotate_.y, playerRotate_.z };
    root["fadeInDuration"]    = fadeInDuration_;
    root["fadeOutDuration"]   = fadeOutDuration_;
    return JsonManager::GetInstance()->Save("resources/config/scenes/StageSelectScene.json", root);
}

bool StageSelectScene::LoadSceneConfig()
{
    bool ok = false;
    auto root = JsonManager::GetInstance()->LoadDirect("resources/config/scenes/StageSelectScene.json", &ok);
    if (!ok) return false;
    auto loadVec3 = [&](const char* key, Vector3& dst) {
        if (root.contains(key) && root[key].is_array() && root[key].size() == 3) {
            dst = { root[key][0], root[key][1], root[key][2] };
        }
    };
    loadVec3("cameraPos", cameraPos_);
    loadVec3("ringCenter", ringCenter_);
    if (root.contains("ringRadius"))        ringRadius_        = root["ringRadius"].get<float>();
    if (root.contains("cubeSelectedScale")) cubeSelectedScale_ = root["cubeSelectedScale"].get<float>();
    if (root.contains("cubeNormalScale"))   cubeNormalScale_   = root["cubeNormalScale"].get<float>();
    loadVec3("garageBasePos", garageBasePos_);
    if (root.contains("garageScale"))       garageScale_       = root["garageScale"].get<float>();
    if (root.contains("garageRotateY"))     garageRotateY_     = root["garageRotateY"].get<float>();
    if (root.contains("garageBuriedDepth")) garageBuriedDepth_ = root["garageBuriedDepth"].get<float>();
    if (root.contains("garagePopSpeed"))    garagePopSpeed_    = root["garagePopSpeed"].get<float>();
    if (root.contains("fadeInDuration"))    fadeInDuration_    = root["fadeInDuration"].get<float>();
    if (root.contains("fadeOutDuration"))   fadeOutDuration_   = root["fadeOutDuration"].get<float>();
    loadVec3("playerPos", playerPos_);
    loadVec3("playerRotate", playerRotate_);
    return true;
}
