#include "StageSelectScene.h"
#include "EditorManager.h"
#include "GameScene.h"
#ifdef USE_IMGUI
#include "imgui.h"
#endif

using namespace F9Engine;

void StageSelectScene::RegisterDebugUI()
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
}
