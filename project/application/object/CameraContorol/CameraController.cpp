#include "CameraController.h"
#include "Player.h"  
#include "Enemy.h"
#include "MathFunction.h"  
#include "Camera.h"
#include "transform.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include "RailMover.h"
#include "RailPath.h"
#include "Terrain.h"
#include "Imgui.h"
#include "EditorManager.h"
#include <cstdlib>
#include "JsonConfigHelper.h"
#include "JsonManager.h"
#include "Logger.h"

using namespace std;

using namespace F9Engine;


CameraController::CameraController() = default;
CameraController::~CameraController() = default;

namespace {
template <typename CamCfg>
void BindCameraConfig(JsonConfigHelper::JsonBinder& b, CamCfg& cfg) {
    b.Section("autoOffset", [&](JsonConfigHelper::JsonBinder& ja) {
        ja.Field("distance", cfg.autoOffset.distance);
        ja.Field("height", cfg.autoOffset.height);
        ja.Field("lookAtHeight", cfg.autoOffset.lookAtHeight);
        ja.Field("smoothSpeed", cfg.autoOffset.smoothSpeed);
        ja.Field("smoothSpeedY", cfg.autoOffset.smoothSpeedY);
        ja.Field("camFollowSpeedY", cfg.autoOffset.camFollowSpeedY);
        ja.Field("maxLagY", cfg.autoOffset.maxLagY);
        ja.Field("clampCamY", cfg.autoOffset.clampCamY);
        ja.Field("minCamY", cfg.autoOffset.minCamY);
        ja.Field("maxCamY", cfg.autoOffset.maxCamY);
        ja.Field("flipSide", cfg.autoOffset.flipSide);
        ja.Field("adaptiveYThreshold", cfg.autoOffset.adaptiveYThreshold);
        ja.Field("adaptiveYMultiplier", cfg.autoOffset.adaptiveYMultiplier);
        ja.Field("adaptiveYMaxRate", cfg.autoOffset.adaptiveYMaxRate);
        ja.Field("lookAheadDistance", cfg.autoOffset.lookAheadDistance);
        ja.Field("lookAheadCamWeight", cfg.autoOffset.lookAheadCamWeight);
    });
    b.Section("rendering", [&](JsonConfigHelper::JsonBinder& jr) {
        jr.Field("drawDistance", cfg.rendering.drawDistance);
    });
    b.Section("clearPhase", [&](JsonConfigHelper::JsonBinder& jc) {
        jc.Field("targetOffsetGoal", cfg.clearPhase.targetOffsetGoal);
        jc.Field("clearOffset", cfg.clearPhase.clearOffset);
    });
    b.Section("enemyFraming", [&](JsonConfigHelper::JsonBinder& je) {
        je.Field("enabled", cfg.enemyFraming.enabled);
        je.Field("detectRange", cfg.enemyFraming.detectRange);
        je.Field("detectRangeY", cfg.enemyFraming.detectRangeY);
        je.Field("blendStartRatio", cfg.enemyFraming.blendStartRatio);
        je.Field("focusWeight", cfg.enemyFraming.focusWeight);
        je.Field("focusWeightY", cfg.enemyFraming.focusWeightY);
        je.Field("camYFollowRatio", cfg.enemyFraming.camYFollowRatio);
        je.Field("minCamOffsetY", cfg.enemyFraming.minCamOffsetY);
        je.Field("extraHeightRatio", cfg.enemyFraming.extraHeightRatio);
        je.Field("paddingHorizontal", cfg.enemyFraming.paddingHorizontal);
        je.Field("paddingVertical", cfg.enemyFraming.paddingVertical);
        je.Field("maxExtraDistance", cfg.enemyFraming.maxExtraDistance);
        je.Field("focusSmoothSpeed", cfg.enemyFraming.focusSmoothSpeed);
        je.Field("focusSmoothSpeedY", cfg.enemyFraming.focusSmoothSpeedY);
        je.Field("zoomSmoothSpeed", cfg.enemyFraming.zoomSmoothSpeed);
    });
    b.Section("landingFraming", [&](JsonConfigHelper::JsonBinder& jl) {
        jl.Field("enabled", cfg.landingFraming.enabled);
        jl.Field("minHeightThreshold", cfg.landingFraming.minHeightThreshold);
        jl.Field("focusDownRatio", cfg.landingFraming.focusDownRatio);
        jl.Field("maxFocusDown", cfg.landingFraming.maxFocusDown);
        jl.Field("camDownRatio", cfg.landingFraming.camDownRatio);
        jl.Field("maxCamDown", cfg.landingFraming.maxCamDown);
        jl.Field("maxExtraDistance", cfg.landingFraming.maxExtraDistance);
        jl.Field("paddingBottom", cfg.landingFraming.paddingBottom);
        jl.Field("headMarginTop", cfg.landingFraming.headMarginTop);
        jl.Field("smoothSpeed", cfg.landingFraming.smoothSpeed);
        jl.Field("zoomSmoothSpeed", cfg.landingFraming.zoomSmoothSpeed);
    });
    b.Section("abyssFraming", [&](JsonConfigHelper::JsonBinder& jab) {
        jab.Field("enabled", cfg.abyssFraming.enabled);
        jab.Field("detectMarginXZ", cfg.abyssFraming.detectMarginXZ);
        jab.Field("minExtraDistance", cfg.abyssFraming.minExtraDistance);
        jab.Field("maxExtraDistance", cfg.abyssFraming.maxExtraDistance);
        jab.Field("extraHeight", cfg.abyssFraming.extraHeight);
        jab.Field("focusDownOffset", cfg.abyssFraming.focusDownOffset);
        jab.Field("pitLookDepth", cfg.abyssFraming.pitLookDepth);
        jab.Field("paddingHorizontal", cfg.abyssFraming.paddingHorizontal);
        jab.Field("paddingBottom", cfg.abyssFraming.paddingBottom);
        jab.Field("smoothSpeed", cfg.abyssFraming.smoothSpeed);
        jab.Field("zoomSmoothSpeed", cfg.abyssFraming.zoomSmoothSpeed);
    });
}
} // namespace

void CameraController::LoadConfig(const std::string& filePath)
{
    JsonConfigHelper::LoadConfig("CameraConfig", filePath, "Camera", [&](const JsonManager::json& jConst) {
        JsonManager::json& j = const_cast<JsonManager::json&>(jConst);
        if (j.contains("mode")) {
            std::string modeStr = j.value("mode", "AutoOffset");
            mode_ = (modeStr == "RailCamera") ? CameraMode::RailCamera : CameraMode::AutoOffset;
            config_.mode = (mode_ == CameraMode::RailCamera) ? 1 : 0;
        }
        JsonConfigHelper::JsonBinder b(j, JsonConfigHelper::JsonBinder::Mode::Load);
        BindCameraConfig(b, config_);
    });
}

void CameraController::SaveConfig(const std::string& filePath)
{
    JsonConfigHelper::SaveConfig(filePath, "Camera", [&](JsonManager::json& j) {
        j["mode"] = (mode_ == CameraMode::RailCamera) ? "RailCamera" : "AutoOffset";
        JsonConfigHelper::JsonBinder b(j, JsonConfigHelper::JsonBinder::Mode::Save);
        BindCameraConfig(b, config_);
    });
}

void CameraController::Initialize(Camera* camera) {
    camera_ = camera;
    railMover_ = std::make_unique<RailMover>();

    // JSON設定の読み込み
    LoadConfig();

    if (camera_) {
        camera_->SetDrawDistance(config_.rendering.drawDistance);
    }
}

void CameraController::SetDrawDistance(float distance) {
    config_.rendering.drawDistance = distance;
    if (camera_) {
        camera_->SetDrawDistance(distance);
    }
}

void CameraController::Update() {
    if (!camera_)
    {
        return;
    }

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

    if (mode_ == CameraMode::RailCamera && railMover_ && railMover_->IsRailSet()) {
        RailCamera();
    } else {
        AutoOffsetCamera();
    }

    RotateCamera();
    // シェイクの更新
    UpdateShake();
    camera_->Update();
}

void CameraController::SetRailPath(const RailPath* path)
{
    if (railMover_) {
        railMover_->SetPath(path);
    }
}

void CameraController::SetRailProgress(float progress)
{
    if (railMover_)
    {
        railMover_->BindProgress(&progress);
    }
}

void CameraController::Reset() {
    const EulerTransform& targetWorldTransform = target_->GetTransform();
    camera_->SetTranslate(targetWorldTransform.translate + targetOffset_);
    isFocusInitialized_ = false;
    isYInitialized_ = false;
    currentExtraDistance_ = 0.0f;
    currentEnemyFocusOffset_ = { 0.0f, 0.0f, 0.0f };
    currentEnemyCamOffsetY_ = 0.0f;
    currentLandingFocusOffsetY_ = 0.0f;
    currentLandingCamOffsetY_ = 0.0f;
    currentLandingExtraDist_ = 0.0f;
    currentAbyssFocusOffsetY_ = 0.0f;
    currentAbyssCamOffsetY_ = 0.0f;
    currentAbyssExtraDist_ = 0.0f;
}

void CameraController::RotateCamera() {
    if (!target_ || !camera_) return;

    Vector3 targetPos = currentFocusPos_;
    if (!isFocusInitialized_) {
        targetPos = target_->GetTransform().translate;
        targetPos.y += config_.autoOffset.lookAtHeight;
    }

    // LookAt関数の実装（ターゲットの方向を向くように回転角を計算）
    Vector3 cameraPos = camera_->GetTranslate();
    Vector3 direction = Normalize(targetPos - cameraPos);

    float angleY = std::atan2(direction.x, direction.z);
    float distanceXZ = std::sqrt(direction.x * direction.x + direction.z * direction.z);
    float angleX = std::atan2(-direction.y, distanceXZ);

    camera_->SetRotate({ angleX, angleY, 0.0f });
}

void CameraController::RailCamera()
{
    if (!target_ || !railMover_ || !railMover_->IsRailSet()) return;
    railMover_->SyncWith(target_->GetRailMover());
    camera_->SetTranslate(railMover_->GetCurrentPosition());
}

void CameraController::AutoOffsetCamera()
{
    if (!target_ || !camera_) return;

    Vector3 playerPos = target_->GetTransform().translate;
    if (!isYInitialized_) {
        smoothedFocusY_ = playerPos.y;
        isYInitialized_ = true;
    } else {
        float dy = playerPos.y - smoothedFocusY_;
        float adaptiveRate = (std::abs(dy) > config_.autoOffset.adaptiveYThreshold)
            ? (std::min)(config_.autoOffset.smoothSpeedY * config_.autoOffset.adaptiveYMultiplier, config_.autoOffset.adaptiveYMaxRate)
            : config_.autoOffset.smoothSpeedY;
        smoothedFocusY_ += dy * adaptiveRate;
        float maxLag = (std::max)(config_.autoOffset.maxLagY, 0.1f);
        smoothedFocusY_ = std::clamp(smoothedFocusY_, playerPos.y - maxLag, playerPos.y + maxLag);
    }

    // 近くの敵をカメラに収めるための注視点オフセット・カメラ高さ・追加距離を算出
    float targetExtraDistance = 0.0f;
    Vector3 targetEnemyFocusOffset = { 0.0f, 0.0f, 0.0f };
    float targetEnemyCamOffsetY = 0.0f;

    if (config_.enemyFraming.enabled && enemies_ && !enemies_->empty()) {
        float detectRangeXZ = (std::max)(config_.enemyFraming.detectRange, 0.01f);
        float detectRangeY = (std::max)(config_.enemyFraming.detectRangeY, 0.01f);
        float blendStart = std::clamp(config_.enemyFraming.blendStartRatio, 0.0f, 0.99f);
        float fadeSpanNorm = (std::max)(1.0f - blendStart, 0.001f);

        // 検出範囲内の敵から最も近い1体を優先ターゲットとして選択
        const Enemy* nearestEnemy = nullptr;
        float minNormDist = 1.0f;
        Vector3 nearestEnemyPos = { 0.0f, 0.0f, 0.0f };

        for (const auto& enemy : *enemies_) {
            if (!enemy || enemy->IsDead()) {
                continue;
            }
            Vector3 enemyPos = enemy->GetCameraFocusPosition();
            Vector3 diff = enemyPos - playerPos;
            float distXZ = std::hypot(diff.x, diff.z);
            float distY = std::abs(diff.y);
            float normDist = std::hypot(distXZ / detectRangeXZ, distY / detectRangeY);

            if (normDist <= 1.0f && normDist < minNormDist) {
                minNormDist = normDist;
                nearestEnemy = enemy.get();
                nearestEnemyPos = enemyPos;
            }
        }

        if (nearestEnemy != nullptr) {
            // 境界付近で0、近づくにつれて滑らかに1へ変化するSmoothstep重み
            float t = std::clamp((1.0f - minNormDist) / fadeSpanNorm, 0.0f, 1.0f);
            float maxWeight = t * t * (3.0f - 2.0f * t);

            Vector3 effectiveEnemyPos = Lerp(playerPos, nearestEnemyPos, maxWeight);
            Vector3 minPos = {
                (std::min)(playerPos.x, effectiveEnemyPos.x),
                (std::min)(playerPos.y, effectiveEnemyPos.y),
                (std::min)(playerPos.z, effectiveEnemyPos.z)
            };
            Vector3 maxPos = {
                (std::max)(playerPos.x, effectiveEnemyPos.x),
                (std::max)(playerPos.y, effectiveEnemyPos.y),
                (std::max)(playerPos.z, effectiveEnemyPos.z)
            };

            Vector3 boundingCenter = (minPos + maxPos) * 0.5f;
            targetEnemyFocusOffset.x = (boundingCenter.x - playerPos.x) * config_.enemyFraming.focusWeight;
            targetEnemyFocusOffset.z = (boundingCenter.z - playerPos.z) * config_.enemyFraming.focusWeight;
            targetEnemyFocusOffset.y = (boundingCenter.y - smoothedFocusY_) * config_.enemyFraming.focusWeightY;

            // カメラ位置のY追従は注視点より控えめにし、下方向への潜り込みを制限（自然なチルトを実現）
            targetEnemyCamOffsetY = (std::max)(
                targetEnemyFocusOffset.y * config_.enemyFraming.camYFollowRatio,
                config_.enemyFraming.minCamOffsetY * maxWeight
            );

            float actualFocusX = playerPos.x + targetEnemyFocusOffset.x;
            float actualFocusZ = playerPos.z + targetEnemyFocusOffset.z;
            float actualFocusY = smoothedFocusY_ + targetEnemyFocusOffset.y + config_.autoOffset.lookAtHeight;

            // 注視点から最も遠い端までの片側スパンを算出（重み付けによる偏りも考慮）
            float halfSpanH = (std::max)(
                std::hypot(actualFocusX - minPos.x, actualFocusZ - minPos.z),
                std::hypot(maxPos.x - actualFocusX, maxPos.z - actualFocusZ)
            ) + config_.enemyFraming.paddingHorizontal * 0.5f * maxWeight;

            float halfSpanV = (std::max)(
                std::abs(actualFocusY - minPos.y),
                std::abs(maxPos.y - actualFocusY)
            ) + config_.enemyFraming.paddingVertical * 0.5f * maxWeight;

            float halfFovY = camera_->GetFovY() * 0.5f;
            float aspect = camera_->GetAspectRatio();
            float tanHalfFovY = std::tan(halfFovY);
            float tanHalfFovX = tanHalfFovY * aspect;

            float reqDistH = (tanHalfFovX > 1e-4f) ? (halfSpanH / tanHalfFovX) : config_.autoOffset.distance;
            float reqDistV = (tanHalfFovY > 1e-4f) ? (halfSpanV / tanHalfFovY) : config_.autoOffset.distance;
            float requiredDist = (std::max)(reqDistH, reqDistV);

            if (requiredDist > config_.autoOffset.distance) {
                targetExtraDistance = (std::min)(requiredDist - config_.autoOffset.distance, config_.enemyFraming.maxExtraDistance);
            }
        }
    }

    currentExtraDistance_ = Lerp(currentExtraDistance_, targetExtraDistance, config_.enemyFraming.zoomSmoothSpeed);
    currentEnemyFocusOffset_.x = Lerp(currentEnemyFocusOffset_.x, targetEnemyFocusOffset.x, config_.enemyFraming.focusSmoothSpeed);
    currentEnemyFocusOffset_.z = Lerp(currentEnemyFocusOffset_.z, targetEnemyFocusOffset.z, config_.enemyFraming.focusSmoothSpeed);
    currentEnemyFocusOffset_.y = Lerp(currentEnemyFocusOffset_.y, targetEnemyFocusOffset.y, config_.enemyFraming.focusSmoothSpeedY);
    currentEnemyCamOffsetY_ = Lerp(currentEnemyCamOffsetY_, targetEnemyCamOffsetY, config_.enemyFraming.focusSmoothSpeedY);

    // 空中時にプレイヤー真下の着地点（地面・足場）が画面内に収まるよう注視点・高さ・引き距離を調整
    float targetLandingFocusOffsetY = 0.0f;
    float targetLandingCamOffsetY = 0.0f;
    float targetLandingExtraDist = 0.0f;
    if (config_.landingFraming.enabled && !target_->IsGrounded() && target_->HasGroundBelow()) {
        float groundY = target_->GetGroundBelowY();
        float playerBottomY = playerPos.y - target_->GetConfig().collider.heightOffset;
        float heightAboveGround = (std::max)(0.0f, playerBottomY - groundY);

        if (heightAboveGround > config_.landingFraming.minHeightThreshold) {
            targetLandingFocusOffsetY = -(std::min)(
                heightAboveGround * config_.landingFraming.focusDownRatio,
                config_.landingFraming.maxFocusDown
            );
            targetLandingCamOffsetY = -(std::min)(
                heightAboveGround * config_.landingFraming.camDownRatio,
                config_.landingFraming.maxCamDown
            );

            float actualFocusY = smoothedFocusY_ + targetLandingFocusOffsetY + config_.autoOffset.lookAtHeight;
            float topY = playerPos.y + config_.landingFraming.headMarginTop;
            float bottomY = groundY - config_.landingFraming.paddingBottom;
            float halfSpanV = (std::max)(std::abs(topY - actualFocusY), std::abs(actualFocusY - bottomY));

            float tanHalfFovY = std::tan(camera_->GetFovY() * 0.5f);
            float requiredDist = (tanHalfFovY > 1e-4f) ? (halfSpanV / tanHalfFovY) : config_.autoOffset.distance;
            if (requiredDist > config_.autoOffset.distance) {
                targetLandingExtraDist = (std::min)(
                    requiredDist - config_.autoOffset.distance,
                    config_.landingFraming.maxExtraDistance
                );
            }
        }
    }

    currentLandingFocusOffsetY_ = Lerp(currentLandingFocusOffsetY_, targetLandingFocusOffsetY, config_.landingFraming.smoothSpeed);
    currentLandingCamOffsetY_ = Lerp(currentLandingCamOffsetY_, targetLandingCamOffsetY, config_.landingFraming.smoothSpeed);
    currentLandingExtraDist_ = Lerp(currentLandingExtraDist_, targetLandingExtraDist, config_.landingFraming.zoomSmoothSpeed);

    // 奈落の落とし穴の上（および直近の縁）にいるとき、落とし穴全体が映るようカメラを引いて見下ろす
    float targetAbyssFocusOffsetY = 0.0f;
    float targetAbyssCamOffsetY = 0.0f;
    float targetAbyssExtraDist = 0.0f;
    if (config_.abyssFraming.enabled) {
        float bestWeight = 0.0f;
        const Terrain::AbyssPitInfo* activePit = nullptr;

        if (terrain_ && !terrain_->GetAbyssPits().empty()) {
            const float margin = (std::max)(config_.abyssFraming.detectMarginXZ, 0.01f);
            for (const auto& pit : terrain_->GetAbyssPits()) {
                // プレイヤー位置から落とし穴AABB(XZ)までの最短水平距離を算出（穴の真上なら0）
                float dx = 0.0f;
                if (playerPos.x < pit.minPos.x) {
                    dx = pit.minPos.x - playerPos.x;
                } else if (playerPos.x > pit.maxPos.x) {
                    dx = playerPos.x - pit.maxPos.x;
                }
                float dz = 0.0f;
                if (playerPos.z < pit.minPos.z) {
                    dz = pit.minPos.z - playerPos.z;
                } else if (playerPos.z > pit.maxPos.z) {
                    dz = playerPos.z - pit.maxPos.z;
                }
                float distXZ = std::hypot(dx, dz);
                if (distXZ <= margin) {
                    float t = std::clamp(1.0f - (distXZ / margin), 0.0f, 1.0f);
                    float weight = t * t * (3.0f - 2.0f * t);
                    if (weight > bestWeight) {
                        bestWeight = weight;
                        activePit = &pit;
                    }
                }
            }
        }

        // フォールバック: 穴領域外でも空中で真下に床が無い（奈落の上）場合
        if (bestWeight <= 0.0f && !target_->IsGrounded() && !target_->HasGroundBelow()) {
            if (!terrain_ || terrain_->IsAbyssEnabled()) {
                bestWeight = 1.0f;
            }
        }

        if (bestWeight > 0.0f) {
            float minExtra = (std::max)(0.0f, config_.abyssFraming.minExtraDistance);
            float maxExtra = (std::max)(minExtra, config_.abyssFraming.maxExtraDistance);
            float requiredExtra = minExtra;

            if (activePit != nullptr) {
                float spanX = (std::max)(
                    std::abs(playerPos.x - activePit->minPos.x),
                    std::abs(activePit->maxPos.x - playerPos.x)
                );
                float spanZ = (std::max)(
                    std::abs(playerPos.z - activePit->minPos.z),
                    std::abs(activePit->maxPos.z - playerPos.z)
                );
                float halfSpanH = std::hypot(spanX, spanZ) + config_.abyssFraming.paddingHorizontal * 0.5f;

                float actualFocusY = smoothedFocusY_ + config_.autoOffset.lookAtHeight - config_.abyssFraming.focusDownOffset;
                float topY = playerPos.y + 1.0f;
                float bottomY = activePit->center.y - config_.abyssFraming.pitLookDepth - config_.abyssFraming.paddingBottom;
                float halfSpanV = (std::max)(std::abs(topY - actualFocusY), std::abs(actualFocusY - bottomY));

                float halfFovY = camera_->GetFovY() * 0.5f;
                float aspect = camera_->GetAspectRatio();
                float tanHalfFovY = std::tan(halfFovY);
                float tanHalfFovX = tanHalfFovY * aspect;

                float reqDistH = (tanHalfFovX > 1e-4f) ? (halfSpanH / tanHalfFovX) : config_.autoOffset.distance;
                float reqDistV = (tanHalfFovY > 1e-4f) ? (halfSpanV / tanHalfFovY) : config_.autoOffset.distance;
                float requiredDist = (std::max)(reqDistH, reqDistV);

                requiredExtra = std::clamp(requiredDist - config_.autoOffset.distance, minExtra, maxExtra);
            }

            targetAbyssExtraDist = requiredExtra * bestWeight;
            targetAbyssCamOffsetY = config_.abyssFraming.extraHeight * bestWeight;
            targetAbyssFocusOffsetY = -config_.abyssFraming.focusDownOffset * bestWeight;
        }
    }

    currentAbyssFocusOffsetY_ = Lerp(currentAbyssFocusOffsetY_, targetAbyssFocusOffsetY, config_.abyssFraming.smoothSpeed);
    currentAbyssCamOffsetY_ = Lerp(currentAbyssCamOffsetY_, targetAbyssCamOffsetY, config_.abyssFraming.smoothSpeed);
    currentAbyssExtraDist_ = Lerp(currentAbyssExtraDist_, targetAbyssExtraDist, config_.abyssFraming.zoomSmoothSpeed);

    float effectiveDistance = config_.autoOffset.distance + (std::max)({ currentExtraDistance_, currentLandingExtraDist_, currentAbyssExtraDist_ });
    float effectiveHeight = config_.autoOffset.height + currentExtraDistance_ * config_.enemyFraming.extraHeightRatio + currentEnemyCamOffsetY_ + currentLandingCamOffsetY_ + currentAbyssCamOffsetY_;

    Vector3 focusBasePos = { playerPos.x, smoothedFocusY_, playerPos.z };
    Vector3 railFwd = { 0.0f, 0.0f, 1.0f };

    const RailMover* pMover = target_->GetRailMover();
    const RailPath* rail = (pMover && pMover->IsRailSet()) ? pMover->GetRailPath() : stageRail_;

    if (rail && rail->GetPointCount() >= 2) {
        if (!rail->IsLoop() && rail->GetTotalLength() > 0.0f) {
            // カメラの視野角(FOV)とアスペクト比、距離から画面端に映るレール上の半幅を算出
            float d = effectiveDistance;
            float h = effectiveHeight;
            float hLook = config_.autoOffset.lookAtHeight;
            float dh = h - hLook;
            float lookDist = std::sqrt(d * d + dh * dh);
            float railDepth = (lookDist > 1e-4f) ? ((d * d + h * dh) / lookDist) : d;

            float halfFovY = camera_->GetFovY() * 0.5f;
            float aspect = camera_->GetAspectRatio();
            float halfVisibleLength = railDepth * std::tan(halfFovY) * aspect;

            float totalLen = rail->GetTotalLength();
            float playerDist = pMover ? pMover->GetCurrentDistance() : 0.0f;

            float clampedDist = playerDist;
            if (totalLen > halfVisibleLength * 2.0f) {
                clampedDist = std::clamp(playerDist, halfVisibleLength, totalLen - halfVisibleLength);
            } else {
                clampedDist = totalLen * 0.5f;
            }

            float clampedT = rail->GetTFromDistance(clampedDist);
            Vector3 clampedRailPos = rail->GetPosition(clampedT);
            focusBasePos = { clampedRailPos.x, smoothedFocusY_, clampedRailPos.z };
            railFwd = rail->GetDirection(clampedT);
        } else {
            railFwd = (pMover && pMover->IsRailSet()) ? pMover->GetCurrentDirection() : rail->GetDirection(0.0f);
        }
    }

    // 水平進行方向を抽出
    railFwd.y = 0.0f;
    float len = Length(railFwd);
    if (len > 1e-4f) {
        railFwd = railFwd * (1.0f / len);
    } else {
        railFwd = { 0.0f, 0.0f, 1.0f };
    }

    Vector3 up = { 0.0f, 1.0f, 0.0f };
    // レール進行方向に対して右側（外側）ベクトル
    Vector3 right = Cross(up, railFwd);
    float rLen = Length(right);
    if (rLen > 1e-4f) {
        right = right * (1.0f / rLen);
    } else {
        right = { 1.0f, 0.0f, 0.0f };
    }

    if (config_.autoOffset.flipSide) {
        right = right * -1.0f;
    }

    // 奈落への落下中（床より下に落ち始めたとき）はカメラを少し上から見下ろす位置へ持ち上げ、
    // 手前地面に隠れずに穴へ落ちていくプレイヤーが見やすいようにする
    const float abyssFallFactor = std::clamp((-1.8f - playerPos.y) / 3.2f, 0.0f, 1.0f);

    // 目標カメラ位置と注視点: クランプ済み基準位置 + 敵フレーミングオフセット + 進行方向のわずかな先読み + オフセット
    Vector3 lookAhead = railFwd * config_.autoOffset.lookAheadDistance;
    Vector3 framedCamBasePos = {
        focusBasePos.x + currentEnemyFocusOffset_.x,
        focusBasePos.y,
        focusBasePos.z + currentEnemyFocusOffset_.z
    };
    Vector3 framedFocusBasePos = focusBasePos + currentEnemyFocusOffset_;
    Vector3 targetCamPos = framedCamBasePos + lookAhead * config_.autoOffset.lookAheadCamWeight + right * effectiveDistance + up * (effectiveHeight + abyssFallFactor * 3.8f);
    if (config_.autoOffset.clampCamY) {
        float minY = config_.autoOffset.minCamY + abyssFallFactor * 2.5f;
        float maxY = (std::max)(minY, config_.autoOffset.maxCamY);
        targetCamPos.y = std::clamp(targetCamPos.y, minY, maxY);
    }
    Vector3 targetFocusPos = framedFocusBasePos + lookAhead + up * (config_.autoOffset.lookAtHeight + currentLandingFocusOffsetY_ + currentAbyssFocusOffsetY_);
    if (abyssFallFactor > 0.0f) {
        targetFocusPos.y = (std::max)(targetFocusPos.y, -4.5f);
    }

    Vector3 currentCamPos = camera_->GetTranslate();
    if (!isFocusInitialized_ || Length(currentCamPos) < 1e-4f) {
        currentCamPos = targetCamPos;
        currentFocusPos_ = targetFocusPos;
        isFocusInitialized_ = true;
    }

    Vector3 newCamPos;
    newCamPos.x = Lerp(currentCamPos.x, targetCamPos.x, config_.autoOffset.smoothSpeed);
    newCamPos.z = Lerp(currentCamPos.z, targetCamPos.z, config_.autoOffset.smoothSpeed);
    newCamPos.y = Lerp(currentCamPos.y, targetCamPos.y, config_.autoOffset.camFollowSpeedY);

    currentFocusPos_.x = Lerp(currentFocusPos_.x, targetFocusPos.x, config_.autoOffset.smoothSpeed);
    currentFocusPos_.z = Lerp(currentFocusPos_.z, targetFocusPos.z, config_.autoOffset.smoothSpeed);
    currentFocusPos_.y = Lerp(currentFocusPos_.y, targetFocusPos.y, config_.autoOffset.camFollowSpeedY);
    camera_->SetTranslate(newCamPos);
}


void CameraController::RequestShake(float duration, float power, std::function<float(float)> easingFunc) {
    if (duration <= 0.0f) return;
    
    shakeTimer_ = duration;
    shakeDuration_ = duration; // 最大時間を保存
    shakePower_ = power;
    shakeEasing_ = easingFunc; // イージング関数を登録
}

void CameraController::UpdateShake()
{
    if (shakeTimer_ > 0.0f)
    {
        // 残り時間の割合 (1.0 から始まって 0.0 に近づく)
        float progress = shakeTimer_ / shakeDuration_;

        // イージングを適用して現在のパワーを計算
        float currentPower = shakePower_;
        if (shakeEasing_) {
            currentPower = shakePower_ * shakeEasing_(progress);
        }

        // 減衰したパワーでランダムなズレを計算
        float rx = (((float)std::rand() / RAND_MAX) * 2.0f - 1.0f) * currentPower;
        float ry = (((float)std::rand() / RAND_MAX) * 2.0f - 1.0f) * currentPower;

        shakeOffset_ = { rx, ry, 0.0f };

        // 現在のカメラ座標にシェイクを足す
        Vector3 currentPos = camera_->GetTranslate();
        camera_->SetTranslate(currentPos + shakeOffset_);

        // タイマー更新
        shakeTimer_ -= DXCommon::kDeltaTime;
        if (shakeTimer_ <= 0.0f)
        {
            shakeTimer_ = 0.0f;
            shakeDuration_ = 0.0f;
            shakeOffset_ = { 0.0f, 0.0f, 0.0f };
            shakeEasing_ = nullptr;
        }
    }
    else
    {
        shakeOffset_ = { 0.0f, 0.0f, 0.0f };
    }
}
