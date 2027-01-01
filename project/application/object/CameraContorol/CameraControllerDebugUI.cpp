#include "CameraController.h"
#include "Camera.h"
#include "EditorManager.h"
#include "Player.h"
#include "RailMover.h"
#ifdef USE_IMGUI
#include "imgui.h"
#endif

using namespace F9Engine;

void CameraController::RegisterDebugUI() {
#ifdef USE_IMGUI
    EditorManager::GetInstance()->RegisterInspectorItem("CameraController", "Camera Controller", "Cameras", [this]() {
        if (railMover_) {
            ImGui::Text("Rail Progress: %.2f", railMover_->GetProgress());
        }
        if (target_) {
            Vector3 pos = target_->GetTransform().translate;
            ImGui::Text("Player Pos: (%.2f, %.2f, %.2f)", pos.x, pos.y, pos.z);
        }

        ImGui::Separator();
        ImGui::Text("--- Config File Actions ---");
        if (ImGui::Button("Save Camera Config to JSON")) {
            SaveConfig();
        }
        ImGui::SameLine();
        if (ImGui::Button("Reload from JSON")) {
            LoadConfig();
            if (camera_) {
                camera_->SetDrawDistance(config_.rendering.drawDistance);
            }
        }

        ImGui::Separator();
        // カメラモード切り替え
        const char* modeNames[] = { "AutoOffset (自動計算)", "RailCamera (カメラレール)" };
        int currentModeIdx = (mode_ == CameraMode::AutoOffset) ? 0 : 1;
        if (ImGui::Combo("Camera Mode", &currentModeIdx, modeNames, 2)) {
            mode_ = (currentModeIdx == 0) ? CameraMode::AutoOffset : CameraMode::RailCamera;
            config_.mode = currentModeIdx;
        }

        if (mode_ == CameraMode::AutoOffset) {
            ImGui::DragFloat("Offset Distance", &config_.autoOffset.distance, 0.5f, 5.0f, 100.0f);
            ImGui::DragFloat("Offset Height", &config_.autoOffset.height, 0.2f, -20.0f, 50.0f);
            ImGui::DragFloat("LookAt Height", &config_.autoOffset.lookAtHeight, 0.1f, 0.0f, 10.0f);
            ImGui::DragFloat("Smooth Speed", &config_.autoOffset.smoothSpeed, 0.01f, 0.01f, 1.0f);
            ImGui::DragFloat("Smooth Speed Y", &config_.autoOffset.smoothSpeedY, 0.01f, 0.01f, 1.0f);
            ImGui::DragFloat("Cam Follow Speed Y", &config_.autoOffset.camFollowSpeedY, 0.01f, 0.01f, 1.0f);
            ImGui::DragFloat("Max Lag Y", &config_.autoOffset.maxLagY, 0.1f, 0.1f, 10.0f);
            ImGui::Checkbox("Clamp Cam Y", &config_.autoOffset.clampCamY);
            if (config_.autoOffset.clampCamY) {
                ImGui::DragFloat("Min Cam Y", &config_.autoOffset.minCamY, 0.1f, -20.0f, 50.0f);
                ImGui::DragFloat("Max Cam Y", &config_.autoOffset.maxCamY, 0.1f, -20.0f, 100.0f);
            }
            ImGui::Checkbox("Flip Side", &config_.autoOffset.flipSide);

            ImGui::Separator();
            ImGui::Text("--- Enemy Framing ---");
            ImGui::Checkbox("Enable Enemy Framing", &config_.enemyFraming.enabled);
            if (config_.enemyFraming.enabled) {
                ImGui::DragFloat("Detect Range (XZ)", &config_.enemyFraming.detectRange, 0.5f, 1.0f, 50.0f);
                ImGui::DragFloat("Detect Range (Y)", &config_.enemyFraming.detectRangeY, 0.5f, 1.0f, 50.0f);
                ImGui::SliderFloat("Blend Start Ratio", &config_.enemyFraming.blendStartRatio, 0.0f, 0.99f);
                ImGui::SliderFloat("Focus Weight (XZ)", &config_.enemyFraming.focusWeight, 0.0f, 0.5f);
                ImGui::SliderFloat("Focus Weight (Y)", &config_.enemyFraming.focusWeightY, 0.0f, 1.0f);
                ImGui::SliderFloat("Cam Y Follow Ratio", &config_.enemyFraming.camYFollowRatio, 0.0f, 1.0f);
                ImGui::DragFloat("Min Cam Offset Y", &config_.enemyFraming.minCamOffsetY, 0.1f, -5.0f, 0.0f);
                ImGui::SliderFloat("Extra Height Ratio", &config_.enemyFraming.extraHeightRatio, -0.5f, 1.0f);
                ImGui::DragFloat("Padding H", &config_.enemyFraming.paddingHorizontal, 0.2f, 0.0f, 20.0f);
                ImGui::DragFloat("Padding V", &config_.enemyFraming.paddingVertical, 0.2f, 0.0f, 20.0f);
                ImGui::DragFloat("Max Extra Distance", &config_.enemyFraming.maxExtraDistance, 0.5f, 0.0f, 30.0f);
                ImGui::DragFloat("Focus Smooth Speed (XZ)", &config_.enemyFraming.focusSmoothSpeed, 0.005f, 0.005f, 1.0f);
                ImGui::DragFloat("Focus Smooth Speed (Y)", &config_.enemyFraming.focusSmoothSpeedY, 0.005f, 0.005f, 1.0f);
                ImGui::DragFloat("Zoom Smooth Speed", &config_.enemyFraming.zoomSmoothSpeed, 0.005f, 0.005f, 1.0f);
            }

            ImGui::Separator();
            ImGui::Text("--- Landing Framing ---");
            ImGui::Checkbox("Enable Landing Framing", &config_.landingFraming.enabled);
            if (config_.landingFraming.enabled) {
                ImGui::DragFloat("Min Height Threshold", &config_.landingFraming.minHeightThreshold, 0.1f, 0.0f, 5.0f);
                ImGui::SliderFloat("Focus Down Ratio", &config_.landingFraming.focusDownRatio, 0.0f, 1.0f);
                ImGui::DragFloat("Max Focus Down", &config_.landingFraming.maxFocusDown, 0.1f, 0.0f, 10.0f);
                ImGui::SliderFloat("Cam Down Ratio", &config_.landingFraming.camDownRatio, 0.0f, 1.0f);
                ImGui::DragFloat("Max Cam Down", &config_.landingFraming.maxCamDown, 0.1f, 0.0f, 10.0f);
                ImGui::DragFloat("Max Extra Dist (Landing)", &config_.landingFraming.maxExtraDistance, 0.2f, 0.0f, 20.0f);
                ImGui::DragFloat("Padding Bottom", &config_.landingFraming.paddingBottom, 0.1f, 0.0f, 10.0f);
                ImGui::DragFloat("Landing Smooth Speed", &config_.landingFraming.smoothSpeed, 0.01f, 0.01f, 1.0f);
                ImGui::DragFloat("Landing Zoom Speed", &config_.landingFraming.zoomSmoothSpeed, 0.005f, 0.005f, 1.0f);
            }

            ImGui::Separator();
            ImGui::Text("--- Abyss Framing ---");
            ImGui::Checkbox("Enable Abyss Framing", &config_.abyssFraming.enabled);
            if (config_.abyssFraming.enabled) {
                ImGui::DragFloat("Detect Margin XZ (Abyss)", &config_.abyssFraming.detectMarginXZ, 0.1f, 0.0f, 10.0f);
                ImGui::DragFloat("Min Extra Dist (Abyss)", &config_.abyssFraming.minExtraDistance, 0.2f, 0.0f, 20.0f);
                ImGui::DragFloat("Max Extra Dist (Abyss)", &config_.abyssFraming.maxExtraDistance, 0.2f, 0.0f, 30.0f);
                ImGui::DragFloat("Extra Height (Abyss)", &config_.abyssFraming.extraHeight, 0.1f, -5.0f, 15.0f);
                ImGui::DragFloat("Focus Down Offset (Abyss)", &config_.abyssFraming.focusDownOffset, 0.1f, 0.0f, 10.0f);
                ImGui::DragFloat("Pit Look Depth", &config_.abyssFraming.pitLookDepth, 0.2f, 0.0f, 15.0f);
                ImGui::DragFloat("Padding H (Abyss)", &config_.abyssFraming.paddingHorizontal, 0.2f, 0.0f, 15.0f);
                ImGui::DragFloat("Padding Bottom (Abyss)", &config_.abyssFraming.paddingBottom, 0.2f, 0.0f, 10.0f);
                ImGui::DragFloat("Abyss Smooth Speed", &config_.abyssFraming.smoothSpeed, 0.01f, 0.01f, 1.0f);
                ImGui::DragFloat("Abyss Zoom Speed", &config_.abyssFraming.zoomSmoothSpeed, 0.01f, 0.01f, 1.0f);
            }
        }

        if (ImGui::DragFloat("Draw Distance (FarClip)", &config_.rendering.drawDistance, 1.0f, 20.0f, 500.0f)) {
            SetDrawDistance(config_.rendering.drawDistance);
        }
    });
#endif // USE_IMGUI
}
