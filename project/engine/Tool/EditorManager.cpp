#include "EditorManager.h"
#include "ImGuiManager.h"
#include "DXCommon.h"
#include "SrvManager.h"
#include "SceneManager.h"
#include "Scene.h"
#include "OffScreen.h"
#include "PrimitiveDrawer.h"
#include "Camera.h"
#include "Sprite.h"
#include "LightManager.h"
#include "MathFunction.h"
#include "WinApp.h"
#include <algorithm>
#include <cmath>
#include <format>
#include <unordered_set>

#ifdef USE_IMGUI
#include "imgui.h"
#include "imgui_internal.h"
#endif

namespace F9Engine {


void EditorManager::Initialize() {
    debugCamera_ = std::make_unique<Camera>();
    debugCamera_->SetTranslate({ 0.0f, 4.0f, -18.0f });
    debugCamera_->SetRotate({ 0.15f, 0.0f, 0.0f });
#ifdef USE_IMGUI
    debugCamera_->SetEditorMode(true);
    ApplyUnityTheme();
#endif
}

void EditorManager::Finalize() {
    debugCamera_.reset();
    inspectorItems_.clear();
    debugSections_.clear();
}

void EditorManager::BeginFrame() {
    inspectorItems_.clear();
    debugSections_.clear();
    if (!showGameViewport_) {
        isGameViewportActive_ = false;
    }
    if (!showSceneViewport_) {
        isSceneViewportHovered_ = false;
        isSceneViewportFocused_ = false;
    }
    if (saveStatusTimer_ > 0.0f) {
        saveStatusTimer_ -= DXCommon::kDeltaTime;
        if (saveStatusTimer_ <= 0.0f) {
            saveStatusMessage_.clear();
        }
    }
}

void EditorManager::UpdateDebugCamera() {
    if (!debugCamera_) return;

    // シーンが切り替わった直後や DebugMode OFF 中はゲームカメラ位置へ自動同期しておく
    Scene* curScene = SceneManager::GetInstance()->GetCurrentScene();
    std::string curSceneName = curScene ? curScene->GetSceneName() : "";
    if (!curSceneName.empty() && curSceneName != lastSyncedSceneName_) {
        SyncDebugCameraToMain();
        lastSyncedSceneName_ = curSceneName;
    } else if (!isDebugMode_) {
        SyncDebugCameraToMain();
    }

#ifdef USE_IMGUI
    debugCamera_->SetEditorMode(true);
#endif
    debugCamera_->Update();
}

void EditorManager::SyncDebugCameraToMain() {
    if (!debugCamera_) return;
    Scene* curScene = SceneManager::GetInstance()->GetCurrentScene();
    if (curScene && curScene->GetActiveCamera()) {
        Camera* mainCam = curScene->GetActiveCamera();
        debugCamera_->SetTransform(mainCam->GetTransform());
        debugCamera_->SetFovY(mainCam->GetFovY());
        debugCamera_->Update();
    }
}

void EditorManager::RegisterInspectorItem(const std::string& id, const std::string& label, const std::string& group,
                                          std::function<void()> drawFn,
                                          std::function<bool()> getVisible,
                                          std::function<void(bool)> setVisible) {
    for (auto& item : inspectorItems_) {
        if (item.id == id) {
            item.label = label;
            item.group = group;
            item.drawFn = std::move(drawFn);
            item.getVisible = std::move(getVisible);
            item.setVisible = std::move(setVisible);
            return;
        }
    }
    inspectorItems_.push_back({ id, label, group, std::move(drawFn), std::move(getVisible), std::move(setVisible) });
}

void EditorManager::DrawSceneGizmos() {
#ifdef USE_IMGUI
    auto* drawer = PrimitiveDrawer::GetInstance();
    if (!drawer || !drawer->IsEnable()) {
        return;
    }

    Scene* curScene = SceneManager::GetInstance()->GetCurrentScene();

    // 1. ゲームカメラの位置・視錐台（Frustum）ギズモ & 動線表示
    if (curScene && curScene->GetActiveCamera()) {
        Camera* cam = curScene->GetActiveCamera();
        const Matrix4x4& wm = cam->GetWorldMatrix();
        Vector3 pos = cam->GetTranslate();
        Vector3 right   = Normalize(Vector3{ wm.m[0][0], wm.m[0][1], wm.m[0][2] });
        Vector3 up      = Normalize(Vector3{ wm.m[1][0], wm.m[1][1], wm.m[1][2] });
        Vector3 forward = Normalize(Vector3{ wm.m[2][0], wm.m[2][1], wm.m[2][2] });

        float fovY = cam->GetFovY();
        float aspect = cam->GetAspectRatio();
        float nearD = 0.6f;
        float farD  = 5.0f;
        float nearH = std::tan(fovY * 0.5f) * nearD;
        float nearW = nearH * aspect;
        float farH  = std::tan(fovY * 0.5f) * farD;
        float farW  = farH * aspect;

        Vector3 nc = pos + forward * nearD;
        Vector3 fc = pos + forward * farD;

        Vector3 ntl = nc + up * nearH - right * nearW;
        Vector3 ntr = nc + up * nearH + right * nearW;
        Vector3 nbl = nc - up * nearH - right * nearW;
        Vector3 nbr = nc - up * nearH + right * nearW;

        Vector3 ftl = fc + up * farH - right * farW;
        Vector3 ftr = fc + up * farH + right * farW;
        Vector3 fbl = fc - up * farH - right * farW;
        Vector3 fbr = fc - up * farH + right * farW;

        Vector4 camCol = { 0.85f, 0.95f, 1.0f, 1.0f };
        // ニア面・ファー面
        drawer->DrawLine(ntl, ntr, camCol); drawer->DrawLine(ntr, nbr, camCol);
        drawer->DrawLine(nbr, nbl, camCol); drawer->DrawLine(nbl, ntl, camCol);
        drawer->DrawLine(ftl, ftr, camCol); drawer->DrawLine(ftr, fbr, camCol);
        drawer->DrawLine(fbr, fbl, camCol); drawer->DrawLine(fbl, ftl, camCol);
        // 4隅の接続線とカメラ原点からの視線
        drawer->DrawLine(ntl, ftl, camCol); drawer->DrawLine(ntr, ftr, camCol);
        drawer->DrawLine(nbl, fbl, camCol); drawer->DrawLine(nbr, fbr, camCol);
        drawer->DrawLine(pos, ntl, camCol); drawer->DrawLine(pos, ntr, camCol);
        drawer->DrawLine(pos, nbl, camCol); drawer->DrawLine(pos, nbr, camCol);

        // カメラ位置球
        drawer->DrawSphere({ pos, 0.25f }, { 0.3f, 0.85f, 1.0f, 1.0f });

        // シーン固有のカメラ動線ギズモ
        curScene->DrawCameraPathGizmo();
    }

    // 2. LightManager の全ライト位置・向き・範囲ギズモ表示
    auto* lm = LightManager::GetInstance();
    for (const auto& [id, dl] : lm->GetDirectionalLights()) {
        if (!dl.enabled) continue;
        Vector3 origin = { 0.0f, 8.0f, 0.0f };
        Vector3 dir = Normalize(dl.direction);
        Vector4 col = { dl.color.x, dl.color.y, dl.color.z, 1.0f };
        drawer->DrawSphere({ origin, 0.35f }, col);
        drawer->DrawLine(origin, origin + dir * 3.5f, col);
        drawer->DrawLine(origin + Vector3{ 0.3f, 0.0f, 0.0f }, origin + Vector3{ 0.3f, 0.0f, 0.0f } + dir * 2.5f, col);
        drawer->DrawLine(origin - Vector3{ 0.3f, 0.0f, 0.0f }, origin - Vector3{ 0.3f, 0.0f, 0.0f } + dir * 2.5f, col);
    }
    for (const auto& [id, pl] : lm->GetPointLights()) {
        if (!pl.enabled) continue;
        Vector4 col = { pl.color.x, pl.color.y, pl.color.z, 1.0f };
        drawer->DrawSphere({ pl.position, 0.25f }, col);
        // 影響半径リング（XZ / XY）
        constexpr int kSeg = 24;
        for (int s = 0; s < kSeg; ++s) {
            float a0 = (static_cast<float>(s) / kSeg) * 6.2831853f;
            float a1 = (static_cast<float>(s + 1) / kSeg) * 6.2831853f;
            Vector3 p0 = pl.position + Vector3{ std::cos(a0) * pl.radius, 0.0f, std::sin(a0) * pl.radius };
            Vector3 p1 = pl.position + Vector3{ std::cos(a1) * pl.radius, 0.0f, std::sin(a1) * pl.radius };
            drawer->DrawLine(p0, p1, col);
        }
    }
    for (const auto& [id, sl] : lm->GetSpotLights()) {
        if (!sl.enabled) continue;
        Vector4 col = { sl.color.x, sl.color.y, sl.color.z, 1.0f };
        Vector3 dir = Normalize(sl.direction);
        drawer->DrawSphere({ sl.position, 0.25f }, col);
        drawer->DrawLine(sl.position, sl.position + dir * sl.distance, col);
    }
#endif
}

void EditorManager::RegisterSection(const std::string& category, const std::string& label, std::function<void()> drawFn) {
    debugSections_[category].push_back({ label, std::move(drawFn) });
}

void EditorManager::ApplyUnityTheme() {
#ifdef USE_IMGUI
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;

    // Unity風ダークテーマ配色
    colors[ImGuiCol_Text]                   = ImVec4(0.86f, 0.86f, 0.86f, 1.00f);
    colors[ImGuiCol_TextDisabled]           = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);
    colors[ImGuiCol_WindowBg]               = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
    colors[ImGuiCol_ChildBg]                = ImVec4(0.19f, 0.19f, 0.19f, 1.00f);
    colors[ImGuiCol_PopupBg]                = ImVec4(0.18f, 0.18f, 0.18f, 0.96f);
    colors[ImGuiCol_Border]                 = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    colors[ImGuiCol_BorderShadow]           = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    colors[ImGuiCol_FrameBg]                = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
    colors[ImGuiCol_FrameBgHovered]         = ImVec4(0.26f, 0.26f, 0.26f, 1.00f);
    colors[ImGuiCol_FrameBgActive]          = ImVec4(0.32f, 0.32f, 0.32f, 1.00f);
    colors[ImGuiCol_TitleBg]                = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    colors[ImGuiCol_TitleBgActive]          = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    colors[ImGuiCol_TitleBgCollapsed]       = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);
    colors[ImGuiCol_MenuBarBg]              = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    colors[ImGuiCol_ScrollbarBg]            = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
    colors[ImGuiCol_ScrollbarGrab]          = ImVec4(0.34f, 0.34f, 0.34f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabHovered]   = ImVec4(0.45f, 0.45f, 0.45f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabActive]    = ImVec4(0.55f, 0.55f, 0.55f, 1.00f);
    colors[ImGuiCol_CheckMark]              = ImVec4(0.35f, 0.65f, 0.95f, 1.00f);
    colors[ImGuiCol_SliderGrab]             = ImVec4(0.35f, 0.65f, 0.95f, 1.00f);
    colors[ImGuiCol_SliderGrabActive]       = ImVec4(0.45f, 0.75f, 1.00f, 1.00f);
    colors[ImGuiCol_Button]                 = ImVec4(0.31f, 0.31f, 0.31f, 1.00f);
    colors[ImGuiCol_ButtonHovered]          = ImVec4(0.38f, 0.38f, 0.38f, 1.00f);
    colors[ImGuiCol_ButtonActive]           = ImVec4(0.24f, 0.46f, 0.68f, 1.00f);
    colors[ImGuiCol_Header]                 = ImVec4(0.27f, 0.27f, 0.27f, 1.00f);
    colors[ImGuiCol_HeaderHovered]          = ImVec4(0.34f, 0.34f, 0.34f, 1.00f);
    colors[ImGuiCol_HeaderActive]           = ImVec4(0.17f, 0.36f, 0.53f, 1.00f);
    colors[ImGuiCol_Separator]              = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);
    colors[ImGuiCol_Tab]                    = ImVec4(0.18f, 0.18f, 0.18f, 1.00f);
    colors[ImGuiCol_TabHovered]             = ImVec4(0.28f, 0.28f, 0.28f, 1.00f);
    colors[ImGuiCol_TabActive]              = ImVec4(0.24f, 0.24f, 0.24f, 1.00f);
    colors[ImGuiCol_TabUnfocused]           = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    colors[ImGuiCol_TabUnfocusedActive]     = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
    colors[ImGuiCol_DockingPreview]         = ImVec4(0.24f, 0.52f, 0.80f, 0.70f);
    colors[ImGuiCol_DockingEmptyBg]         = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);

    style.WindowRounding    = 2.0f;
    style.FrameRounding     = 2.0f;
    style.GrabRounding      = 2.0f;
    style.TabRounding       = 2.0f;
    style.WindowBorderSize  = 1.0f;
    style.FrameBorderSize   = 1.0f;
    style.ItemSpacing       = ImVec2(6.0f, 4.0f);
    style.FramePadding      = ImVec2(6.0f, 3.0f);
#endif
}

#ifdef USE_IMGUI
void EditorManager::BuildDefaultLayout(unsigned int dockspaceId) {
    ImGuiViewport* viewport = ImGui::GetMainViewport();

    ImGui::DockBuilderRemoveNode(dockspaceId);
    ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->WorkSize);

    ImGuiID dockMain = dockspaceId;
    ImGuiID dockLeft = 0;
    ImGuiID dockRight = 0;
    ImGuiID dockBottom = 0;

    // Unity標準レイアウト分割: 左(Hierarchy 18%) / 右(Inspector 27%) / 下(Debug Tools 28%) / 中央(Scene & Game)
    ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Left, 0.18f, &dockLeft, &dockMain);
    ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Right, 0.33f, &dockRight, &dockMain);
    ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Down, 0.28f, &dockBottom, &dockMain);

    ImGui::DockBuilderDockWindow("Hierarchy", dockLeft);
    ImGui::DockBuilderDockWindow("Inspector", dockRight);
    ImGui::DockBuilderDockWindow("Scene (Debug)", dockMain);
    ImGui::DockBuilderDockWindow("Game", dockMain);
    ImGui::DockBuilderDockWindow("Debug Tools", dockBottom);
    ImGui::DockBuilderDockWindow("Post Effect", dockBottom);
    ImGui::DockBuilderDockWindow("Stats", dockBottom);

    ImGui::DockBuilderFinish(dockspaceId);
}
#endif

void EditorManager::Draw() {
#ifdef USE_IMGUI
    if (!ImGuiManager::GetInstance()->IsShow()) {
        return;
    }

    // 生存中の全SpriteインスタンスをHierarchyのSpritesグループへ自動登録（同表示名の重複は除外）
    const auto& sprites = Sprite::GetActiveSprites();
    std::unordered_set<std::string> seenSpriteNames;
    for (size_t i = 0; i < sprites.size(); ++i) {
        Sprite* sp = sprites[i];
        if (!sp || !sp->IsInitialized()) {
            continue;
        }
        const std::string& displayName = sp->GetDisplayName();
        if (!seenSpriteNames.insert(displayName).second) {
            continue;
        }
        std::string spId = std::format("Sprite_{:x}", reinterpret_cast<uintptr_t>(sp));
        RegisterInstance(spId, displayName, "Sprites", sp);
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float toolbarHeight = 34.0f;

    // 1. メインメニューバー
    DrawMainMenuBar();

    // 2. ツールバー（メニューバー直下に固定配置）
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x, viewport->WorkPos.y));
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, toolbarHeight));
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGuiWindowFlags toolbarFlags =
        ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoSavedSettings;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 4.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.18f, 0.18f, 0.18f, 1.00f));
    if (ImGui::Begin("##EditorToolbar", nullptr, toolbarFlags)) {
        DrawToolbar();
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();

    // 3. フルスクリーン DockSpace ホストウィンドウ
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x, viewport->WorkPos.y + toolbarHeight));
    ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, viewport->WorkSize.y - toolbarHeight));
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags hostFlags =
        ImGuiWindowFlags_NoDocking |
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus |
        ImGuiWindowFlags_NoBackground;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("UnityEditorDockSpaceHost", nullptr, hostFlags);
    ImGui::PopStyleVar(3);

    ImGuiID dockspaceId = ImGui::GetID("UnityEditorDockSpace");
    if (!layoutInitialized_) {
        layoutInitialized_ = true;
        BuildDefaultLayout(dockspaceId);
    }
    ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);
    ImGui::End();

    // 4. 各パネル描画
    if (showSceneViewport_) {
        DrawSceneViewportWindow();
    }
    if (showGameViewport_) {
        DrawGameViewportWindow();
    }
    if (showHierarchy_) {
        DrawHierarchyWindow();
    }
    if (showInspector_) {
        DrawInspectorWindow();
    }
    if (showPostEffect_) {
        DrawPostEffectWindow();
    }
    if (showDebugTools_) {
        DrawDebugToolsWindow();
    }
    if (showStats_) {
        DrawStatsWindow();
    }
#endif
}

void EditorManager::DrawMainMenuBar() {
#ifdef USE_IMGUI
    if (ImGui::BeginMainMenuBar()) {
        Scene* cur = SceneManager::GetInstance()->GetCurrentScene();

        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Save Scene Config", "Ctrl+S", false, cur != nullptr)) {
                if (cur && cur->SaveSceneConfig()) {
                    saveStatusMessage_ = "Saved!";
                    saveStatusTimer_ = 2.0f;
                }
            }
            if (ImGui::MenuItem("Reload Scene Config", nullptr, false, cur != nullptr)) {
                if (cur && cur->LoadSceneConfig()) {
                    saveStatusMessage_ = "Loaded!";
                    saveStatusTimer_ = 2.0f;
                }
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Reset Unity Layout")) {
                ResetLayout();
            }
            if (ImGui::MenuItem("Hide Editor (F3)")) {
                ImGuiManager::GetInstance()->SetShow(false);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Exit")) {
                PostQuitMessage(0);
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Scene")) {
            const char* sceneNames[] = { "TitleScene", "StageSelectScene", "GameScene", "ClearScene", "GameOverScene" };
            std::string curName = cur ? cur->GetSceneName() : "";
            for (const char* name : sceneNames) {
                bool isCurrent = (curName == name);
                if (ImGui::MenuItem(name, nullptr, isCurrent)) {
                    SceneManager::GetInstance()->ChangeScene(name);
                }
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Window")) {
            ImGui::MenuItem("Scene (Debug)", nullptr, &showSceneViewport_);
            ImGui::MenuItem("Game", nullptr, &showGameViewport_);
            ImGui::MenuItem("Hierarchy", nullptr, &showHierarchy_);
            ImGui::MenuItem("Inspector", nullptr, &showInspector_);
            ImGui::MenuItem("Post Effect", nullptr, &showPostEffect_);
            ImGui::MenuItem("Debug Tools", nullptr, &showDebugTools_);
            ImGui::MenuItem("Stats", nullptr, &showStats_);
            ImGui::Separator();
            if (ImGui::MenuItem("Reset Layout")) {
                ResetLayout();
            }
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
#endif
}

void EditorManager::DrawToolbar() {
#ifdef USE_IMGUI
    Scene* curScene = SceneManager::GetInstance()->GetCurrentScene();

    // 左側：現在のシーン名 & Save ボタン
    ImGui::AlignTextToFramePadding();
    ImGui::Text("Scene: %s", curScene ? curScene->GetSceneName() : "None");
    ImGui::SameLine();
    if (ImGui::Button("Save", ImVec2(48.0f, 0.0f))) {
        if (curScene) {
            if (curScene->SaveSceneConfig()) {
                saveStatusMessage_ = "Saved!";
            } else {
                saveStatusMessage_ = "No Save Handler";
            }
            saveStatusTimer_ = 2.0f;
        }
    }
    if (!saveStatusMessage_.empty()) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.4f, 1.0f, 0.4f, 1.0f), "%s", saveStatusMessage_.c_str());
    }

    // 中央：Debug Mode / Play / Pause / Step / Gizmos / Sync Cam
    float centerX = ImGui::GetWindowWidth() * 0.5f - 230.0f;
    if (centerX > ImGui::GetCursorPosX()) {
        ImGui::SameLine(centerX);
    } else {
        ImGui::SameLine();
    }

    if (isDebugMode_) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.25f, 0.20f, 1.0f));
    }
    if (ImGui::Button(isDebugMode_ ? "Debug Mode: ON" : "Debug Mode: OFF", ImVec2(120.0f, 0.0f))) {
        isDebugMode_ = !isDebugMode_;
        if (isDebugMode_) {
            SyncDebugCameraToMain();
        }
    }
    if (isDebugMode_) {
        ImGui::PopStyleColor();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("ONの間はゲーム側の入力操作を無効化します");
    }

    ImGui::SameLine();
    bool isPaused = curScene ? curScene->IsEditorPaused() : false;
    if (isPaused) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.17f, 0.45f, 0.72f, 1.0f));
    }
    if (ImGui::Button(isPaused ? "Play (F1)" : "Pause (F1)", ImVec2(85.0f, 0.0f))) {
        if (curScene) {
            curScene->SetEditorPaused(!isPaused);
        }
    }
    if (isPaused) {
        ImGui::PopStyleColor();
    }

    ImGui::SameLine();
    if (ImGui::Button("Step (F2)", ImVec2(72.0f, 0.0f))) {
        if (curScene) {
            curScene->RequestEditorStep();
        }
    }

    ImGui::SameLine();
    bool isDebugDraw = PrimitiveDrawer::GetInstance()->IsEnable();
    if (isDebugDraw) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.50f, 0.30f, 1.0f));
    }
    if (ImGui::Button("Gizmos (F4)", ImVec2(90.0f, 0.0f))) {
        PrimitiveDrawer::GetInstance()->ToggleEnable();
    }
    if (isDebugDraw) {
        ImGui::PopStyleColor();
    }

    ImGui::SameLine();
    if (ImGui::Button("Sync Cam", ImVec2(72.0f, 0.0f))) {
        SyncDebugCameraToMain();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("デバッグカメラを現在のゲームカメラ位置へ移動します");
    }

    // 右側：フルスクリーンゲーム表示切替
    float rightX = ImGui::GetWindowWidth() - 125.0f;
    if (rightX > ImGui::GetCursorPosX()) {
        ImGui::SameLine(rightX);
        if (ImGui::Button("Game Only (F3)", ImVec2(115.0f, 0.0f))) {
            ImGuiManager::GetInstance()->SetShow(false);
        }
    }
#endif
}

void EditorManager::DrawGameViewportWindow() {
#ifdef USE_IMGUI
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    bool open = ImGui::Begin("Game", &showGameViewport_);
    ImGui::PopStyleVar();

    if (open) {
        ImVec2 winPos = ImGui::GetWindowPos();
        ImVec2 winSize = ImGui::GetWindowSize();
        gameViewportMinX_ = winPos.x;
        gameViewportMinY_ = winPos.y;
        gameViewportMaxX_ = winPos.x + winSize.x;
        gameViewportMaxY_ = winPos.y + winSize.y;

        bool isGameFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
        bool isGameHovered = ImGui::IsWindowHovered() && !ImGui::IsAnyItemActive();
        isGameViewportActive_ = (isGameFocused || isGameHovered) && !ImGui::GetIO().WantTextInput;

        ImVec2 avail = ImGui::GetContentRegionAvail();
        if (avail.x > 1.0f && avail.y > 1.0f) {
            constexpr float targetAspect = static_cast<float>(WinApp::kClientWidth) / static_cast<float>(WinApp::kClientHeight);
            float availAspect = avail.x / avail.y;

            ImVec2 imageSize = avail;
            if (availAspect > targetAspect) {
                imageSize.x = avail.y * targetAspect;
            } else {
                imageSize.y = avail.x / targetAspect;
            }

            ImVec2 cursorPos = ImGui::GetCursorPos();
            ImGui::SetCursorPos(ImVec2(
                cursorPos.x + (avail.x - imageSize.x) * 0.5f,
                cursorPos.y + (avail.y - imageSize.y) * 0.5f
            ));

            uint32_t srvIndex = DXCommon::GetInstance()->GetRenderTextureSrvIndex(1);
            D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = SrvManager::GetInstance()->GetGPUDescriptorHandle(srvIndex);
            ImGui::Image(static_cast<ImTextureID>(gpuHandle.ptr), imageSize);
        }
    }
    ImGui::End();
#endif
}

bool EditorManager::IsMouseInGameViewport() const {
#ifdef USE_IMGUI
    ImVec2 mp = ImGui::GetMousePos();
    return mp.x >= gameViewportMinX_ && mp.x <= gameViewportMaxX_ &&
           mp.y >= gameViewportMinY_ && mp.y <= gameViewportMaxY_;
#else
    return true;
#endif
}

void EditorManager::DrawSceneViewportWindow() {
#ifdef USE_IMGUI
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    bool open = ImGui::Begin("Scene (Debug)", &showSceneViewport_);
    ImGui::PopStyleVar();

    if (open) {
        ImVec2 avail = ImGui::GetContentRegionAvail();
        if (avail.x > 1.0f && avail.y > 1.0f) {
            constexpr float targetAspect = static_cast<float>(WinApp::kClientWidth) / static_cast<float>(WinApp::kClientHeight);
            float availAspect = avail.x / avail.y;

            ImVec2 imageSize = avail;
            if (availAspect > targetAspect) {
                imageSize.x = avail.y * targetAspect;
            } else {
                imageSize.y = avail.x / targetAspect;
            }

            ImVec2 cursorPos = ImGui::GetCursorPos();
            ImGui::SetCursorPos(ImVec2(
                cursorPos.x + (avail.x - imageSize.x) * 0.5f,
                cursorPos.y + (avail.y - imageSize.y) * 0.5f
            ));

            uint32_t srvIndex = DXCommon::GetInstance()->GetRenderTextureSrvIndex(2);
            D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = SrvManager::GetInstance()->GetGPUDescriptorHandle(srvIndex);
            ImGui::Image(static_cast<ImTextureID>(gpuHandle.ptr), imageSize);
            isSceneViewportHovered_ = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) || ImGui::IsItemHovered();
            isSceneViewportFocused_ = ImGui::IsWindowFocused();
        } else {
            isSceneViewportHovered_ = false;
            isSceneViewportFocused_ = false;
        }
    } else {
        isSceneViewportHovered_ = false;
        isSceneViewportFocused_ = false;
    }
    ImGui::End();
#endif
}

void EditorManager::DrawHierarchyWindow() {
#ifdef USE_IMGUI
    if (ImGui::Begin("Hierarchy", &showHierarchy_)) {
        Scene* curScene = SceneManager::GetInstance()->GetCurrentScene();
        if (ImGui::CollapsingHeader(curScene ? curScene->GetSceneName() : "Scene", ImGuiTreeNodeFlags_DefaultOpen)) {
            std::map<std::string, std::vector<const InspectorItem*>> grouped;
            for (const auto& item : inspectorItems_) {
                grouped[item.group].push_back(&item);
            }

            auto drawUniqueItems = [this](const std::vector<const InspectorItem*>& items) {
                std::unordered_set<std::string> seenLabels;
                for (const InspectorItem* item : items) {
                    if (!seenLabels.insert(item->label).second) {
                        continue;
                    }
                    if (item->getVisible && item->setVisible) {
                        bool v = item->getVisible();
                        if (ImGui::Checkbox(("##vis_" + item->id).c_str(), &v)) {
                            item->setVisible(v);
                        }
                        ImGui::SameLine();
                    }
                    bool selected = (selectedItemId_ == item->id);
                    std::string selectableId = item->label + "##" + item->id;
                    if (ImGui::Selectable(selectableId.c_str(), selected)) {
                        selectedItemId_ = item->id;
                    }
                }
            };

            if (grouped.count("")) {
                drawUniqueItems(grouped[""]);
            }

            for (const auto& [groupName, items] : grouped) {
                if (groupName.empty()) continue;
                ImGuiTreeNodeFlags nodeFlags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth;
                if (ImGui::TreeNodeEx(groupName.c_str(), nodeFlags)) {
                    drawUniqueItems(items);
                    ImGui::TreePop();
                }
            }
        }
    }
    ImGui::End();
#endif
}

void EditorManager::DrawInspectorWindow() {
#ifdef USE_IMGUI
    if (ImGui::Begin("Inspector", &showInspector_)) {
        const InspectorItem* selected = nullptr;
        for (const auto& item : inspectorItems_) {
            if (item.id == selectedItemId_) {
                selected = &item;
                break;
            }
        }

        if (selected) {
            ImGui::TextColored(ImVec4(0.45f, 0.78f, 1.0f, 1.0f), "%s", selected->label.c_str());
            if (!selected->group.empty()) {
                ImGui::SameLine();
                ImGui::TextDisabled("(%s)", selected->group.c_str());
            }
            ImGui::Separator();
            if (selected->drawFn) {
                selected->drawFn();
            }
        } else {
            ImGui::TextDisabled("Hierarchyからオブジェクトを選択してください。");
        }
    }
    ImGui::End();
#endif
}

void EditorManager::DrawPostEffectWindow() {
#ifdef USE_IMGUI
    if (ImGui::Begin("Post Effect", &showPostEffect_)) {
        OffScreen::GetInstance()->DrawDebugImGui();
    }
    ImGui::End();
#endif
}

void EditorManager::DrawDebugToolsWindow() {
#ifdef USE_IMGUI
    if (ImGui::Begin("Debug Tools", &showDebugTools_)) {
        if (ImGui::BeginTabBar("DebugToolsTabBar")) {
            if (ImGui::BeginTabItem("Gizmos")) {
                PrimitiveDrawer::GetInstance()->DrawImGui();
                ImGui::EndTabItem();
            }

            for (const auto& [category, sections] : debugSections_) {
                if (ImGui::BeginTabItem(category.c_str())) {
                    for (size_t i = 0; i < sections.size(); ++i) {
                        ImGui::PushID(static_cast<int>(i));
                        if (sections.size() == 1) {
                            if (sections[i].drawFn) {
                                sections[i].drawFn();
                            }
                        } else {
                            if (ImGui::TreeNode(sections[i].label.c_str())) {
                                if (sections[i].drawFn) {
                                    sections[i].drawFn();
                                }
                                ImGui::TreePop();
                            }
                        }
                        ImGui::PopID();
                    }
                    ImGui::EndTabItem();
                }
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
#endif
}

void EditorManager::DrawStatsWindow() {
#ifdef USE_IMGUI
    if (ImGui::Begin("Stats", &showStats_)) {
        ImGuiIO& io = ImGui::GetIO();
        ImGui::Text("FPS: %.1f (%.3f ms/frame)", io.Framerate, 1000.0f / (std::max)(io.Framerate, 0.001f));
        ImGui::Text("Resolution: %d x %d", WinApp::kClientWidth, WinApp::kClientHeight);
        Scene* curScene = SceneManager::GetInstance()->GetCurrentScene();
        ImGui::Text("Active Scene: %s", curScene ? curScene->GetSceneName() : "None");
        ImGui::Text("Debug Mode (Input Block): %s", isDebugMode_ ? "ON" : "OFF");
        ImGui::Text("Registered Inspector Items: %zu", inspectorItems_.size());
    }
    ImGui::End();
#endif
}

} // namespace F9Engine
