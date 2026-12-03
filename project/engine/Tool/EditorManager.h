#pragma once
#include "Singleton.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#ifdef USE_IMGUI
#include "imgui.h"
#include "Object3d.h"
#include "Sprite.h"
#include "PbdCloth2D.h"
#include "PbdCloth.h"
#include "SkyBox.h"
#include "LightManager.h"
#endif

namespace F9Engine {


class Camera;

class EditorManager : public Singleton<EditorManager> {
public:
    friend class Singleton<EditorManager>;
    friend struct std::default_delete<EditorManager>;

    struct InspectorItem {
        std::string id;
        std::string label;
        std::string group;
        std::function<void()> drawFn;
        std::function<bool()> getVisible;
        std::function<void(bool)> setVisible;
    };

    struct DebugSection {
        std::string label;
        std::function<void()> drawFn;
    };

    void Initialize();
    void Finalize();

    /// <summary>
    /// 毎フレーム開始時（ImGuiManager::Begin()直後）に呼び出し、登録リストをリセットします。
    /// </summary>
    void BeginFrame();

    /// <summary>
    /// 時間停止中も毎フレーム呼ばれ、デバッグビューポート用カメラを更新します。
    /// </summary>
    void UpdateDebugCamera();

    /// <summary>
    /// Unity風エディターUI全体を描画します。
    /// </summary>
    void Draw();

    /// <summary>
    /// Hierarchyに表示し、選択時にInspectorで操作できる項目を登録します。
    /// </summary>
    void RegisterInspectorItem(const std::string& id, const std::string& label, const std::string& group,
                               std::function<void()> drawFn,
                               std::function<bool()> getVisible = nullptr,
                               std::function<void(bool)> setVisible = nullptr);

    /// <summary>
    /// Scene(Debug)ビュー専用のカメラ・ライト・動線ギズモを描画します。
    /// </summary>
    void DrawSceneGizmos();

    /// <summary>
    /// Debug Toolsパネル内の指定カテゴリタブにデバッグUIを登録します。
    /// </summary>
    void RegisterSection(const std::string& category, const std::string& label, std::function<void()> drawFn);

    /// <summary>
    /// 全シーン共通のインスタンス登録テンプレート (Object3d, PbdCloth2D, PbdCloth, SkyBox, Player/Enemy等)
    /// </summary>
    template <typename T>
    void RegisterInstance(const std::string& id, const std::string& label, const std::string& group,
                          T* instance, std::function<void()> extraDrawFn = nullptr) {
#ifdef USE_IMGUI
        if (!instance) return;

        std::function<bool()> getVis = nullptr;
        std::function<void(bool)> setVis = nullptr;

        if constexpr (requires(T* obj) { obj->IsVisible(); obj->SetVisible(true); }) {
            getVis = [instance]() { return instance->IsVisible(); };
            setVis = [instance](bool v) { instance->SetVisible(v); };
        } else if constexpr (std::is_same_v<T, LightManager::DirectionalLightData> ||
                             std::is_same_v<T, LightManager::PointLightData> ||
                             std::is_same_v<T, LightManager::SpotLightData>) {
            getVis = [instance]() { return instance->enabled; };
            setVis = [instance](bool v) { instance->enabled = v; instance->isDirty = true; };
        }

        RegisterInspectorItem(id, label, group, [instance, extraDrawFn]() {
            if constexpr (requires(T* obj) { obj->IsVisible(); obj->SetVisible(true); }) {
                bool visible = instance->IsVisible();
                if (ImGui::Checkbox("Visible", &visible)) {
                    instance->SetVisible(visible);
                }
                ImGui::Separator();
            }

            if constexpr (std::is_same_v<T, Object3d>) {
                Vector3 t = instance->GetTranslate();
                Vector3 r = instance->GetRotate();
                Vector3 s = instance->GetScale();
                bool changed = false;
                if (ImGui::DragFloat3("Translate", &t.x, 0.05f)) { instance->SetTranslate(t); changed = true; }
                if (ImGui::DragFloat3("Rotate", &r.x, 0.02f))    { instance->SetRotate(r);    changed = true; }
                if (ImGui::DragFloat3("Scale", &s.x, 0.02f))     { instance->SetScale(s);     changed = true; }
                if (changed) {
                    instance->Update();
                }
            } else if constexpr (std::is_same_v<T, Sprite>) {
                if (!instance->GetTextureFilePath().empty()) {
                    ImGui::TextDisabled("Tex: %s", instance->GetTextureFilePath().c_str());
                }
                if (instance->IsInitialized()) {
                    Vector2 pos  = instance->GetPosition();
                    Vector2 size = instance->GetSize();
                    float rot    = instance->GetRotation();
                    Vector4 col  = instance->GetColor();
                    bool changed = false;
                    if (ImGui::DragFloat2("Position", &pos.x, 1.0f))  { instance->SetPosition(pos); changed = true; }
                    if (ImGui::DragFloat2("Size", &size.x, 1.0f))     { instance->SetSize(size);    changed = true; }
                    if (ImGui::DragFloat("Rotation", &rot, 0.02f))    { instance->SetRotation(rot); changed = true; }
                    if (ImGui::ColorEdit4("Color", &col.x))           { instance->SetColor(col);    changed = true; }
                    if (changed) {
                        instance->Update();
                    }
                }
            } else if constexpr (std::is_same_v<T, PbdCloth2D>) {
                ImGui::DragFloat2("Position", &instance->GetPosition().x, 1.0f, 0.0f, 1280.0f);
                if (ImGui::DragFloat2("Size", &instance->GetSize().x, 1.0f, 50.0f, 1280.0f)) {
                    instance->Reset();
                }
                ImGui::DragFloat("Rotation", &instance->GetRotation(), 0.02f, -3.14f, 3.14f);
                ImGui::Checkbox("Enable Wind", &instance->GetWindEnabledRef());
                if (ImGui::Button("Reset Cloth")) {
                    instance->Reset();
                }
                ImGui::SameLine();
                if (ImGui::Button("Gust (-X)")) {
                    instance->ApplyGust(-400.0f);
                }
                ImGui::SameLine();
                if (ImGui::Button("Gust (+X)")) {
                    instance->ApplyGust(400.0f);
                }
            } else if constexpr (std::is_same_v<T, PbdCloth>) {
                Vector3 t = instance->GetTranslate();
                Vector3 r = instance->GetRotate();
                Vector3 s = instance->GetScale();
                if (ImGui::DragFloat3("Translate", &t.x, 0.05f)) instance->SetTranslate(t);
                if (ImGui::DragFloat3("Rotate", &r.x, 0.02f))    instance->SetRotate(r);
                if (ImGui::DragFloat3("Scale", &s.x, 0.02f))     instance->SetScale(s);
            } else if constexpr (std::is_same_v<T, SkyBox>) {
                Vector3 t = instance->GetTranslate();
                Vector3 r = instance->GetRotate();
                Vector3 s = instance->GetScale();
                if (ImGui::DragFloat3("Translate", &t.x, 0.1f))  instance->SetTranslate(t);
                if (ImGui::DragFloat3("Rotate", &r.x, 0.02f))    instance->SetRotate(r);
                if (ImGui::DragFloat3("Scale", &s.x, 0.5f))      instance->SetScale(s);
            } else if constexpr (std::is_same_v<T, LightManager::DirectionalLightData>) {
                bool dirty = false;
                dirty |= ImGui::Checkbox("Enabled", &instance->enabled);
                dirty |= ImGui::ColorEdit4("Color", &instance->color.x);
                dirty |= ImGui::DragFloat3("Direction", &instance->direction.x, 0.02f, -1.0f, 1.0f);
                dirty |= ImGui::DragFloat("Intensity", &instance->intensity, 0.05f, 0.0f, 10.0f);
                if (dirty) instance->isDirty = true;
            } else if constexpr (std::is_same_v<T, LightManager::PointLightData>) {
                bool dirty = false;
                dirty |= ImGui::Checkbox("Enabled", &instance->enabled);
                dirty |= ImGui::ColorEdit4("Color", &instance->color.x);
                dirty |= ImGui::DragFloat3("Position", &instance->position.x, 0.1f);
                dirty |= ImGui::DragFloat("Intensity", &instance->intensity, 0.05f, 0.0f, 20.0f);
                dirty |= ImGui::DragFloat("Radius", &instance->radius, 0.2f, 0.1f, 200.0f);
                dirty |= ImGui::DragFloat("Decay", &instance->decay, 0.05f, 0.1f, 10.0f);
                if (dirty) instance->isDirty = true;
            } else if constexpr (std::is_same_v<T, LightManager::SpotLightData>) {
                bool dirty = false;
                dirty |= ImGui::Checkbox("Enabled", &instance->enabled);
                dirty |= ImGui::ColorEdit4("Color", &instance->color.x);
                dirty |= ImGui::DragFloat3("Position", &instance->position.x, 0.1f);
                dirty |= ImGui::DragFloat3("Direction", &instance->direction.x, 0.02f, -1.0f, 1.0f);
                dirty |= ImGui::DragFloat("Intensity", &instance->intensity, 0.05f, 0.0f, 20.0f);
                dirty |= ImGui::DragFloat("Distance", &instance->distance, 0.2f, 0.1f, 200.0f);
                dirty |= ImGui::DragFloat("Decay", &instance->decay, 0.05f, 0.1f, 10.0f);
                dirty |= ImGui::SliderFloat("CosAngle", &instance->cosAngle, 0.0f, 1.0f);
                dirty |= ImGui::SliderFloat("CosFalloffStart", &instance->cosFalloffStart, 0.0f, 1.0f);
                if (dirty) instance->isDirty = true;
            } else if constexpr (requires(T* obj) { obj->DrawDebugImGui(); }) {
                instance->DrawDebugImGui();
            }

            if (extraDrawFn) {
                ImGui::Separator();
                extraDrawFn();
            }
        }, std::move(getVis), std::move(setVis));
#else
        (void)id; (void)label; (void)group; (void)instance; (void)extraDrawFn;
#endif
    }

    const std::string& GetSelectedItemId() const { return selectedItemId_; }
    void SetSelectedItemId(const std::string& id) { selectedItemId_ = id; }

    // デバッグモード（ON中はゲーム操作をブロック）
    bool IsDebugMode() const { return isDebugMode_; }
    void SetDebugMode(bool enabled) { isDebugMode_ = enabled; }
    void ToggleDebugMode() { isDebugMode_ = !isDebugMode_; }

    // Scene (Debug) ビューポート関連
    Camera* GetDebugCamera() const { return debugCamera_.get(); }
    bool IsSceneViewportVisible() const { return showSceneViewport_; }
    bool IsSceneViewportHovered() const { return isSceneViewportHovered_; }
    bool IsSceneViewportFocused() const { return isSceneViewportFocused_; }
    bool IsGameViewportActive() const { return isGameViewportActive_; }
    void ClearGameViewportActive() { isGameViewportActive_ = false; }
    bool IsMouseInGameViewport() const;
    void SyncDebugCameraToMain();

    void ApplyUnityTheme();
    void ResetLayout() { layoutInitialized_ = false; }

protected:
    EditorManager() = default;
    ~EditorManager() override = default;

private:
    void DrawMainMenuBar();
    void DrawToolbar();
    void DrawGameViewportWindow();
    void DrawSceneViewportWindow();
    void DrawHierarchyWindow();
    void DrawInspectorWindow();
    void DrawPostEffectWindow();
    void DrawDebugToolsWindow();
    void DrawStatsWindow();

#ifdef USE_IMGUI
    void BuildDefaultLayout(unsigned int dockspaceId);
#endif

private:
    bool layoutInitialized_ = false;

    // ウィンドウ表示フラグ
    bool showGameViewport_ = true;
    bool showSceneViewport_ = true;
    bool showHierarchy_ = true;
    bool showInspector_ = true;
    bool showPostEffect_ = true;
    bool showDebugTools_ = true;
    bool showStats_ = true;

    // デバッグモード & ビューポートホバー状態
    bool isDebugMode_ = true;
    bool isSceneViewportHovered_ = false;
    bool isSceneViewportFocused_ = false;
    bool isGameViewportActive_ = false;
    float gameViewportMinX_ = 0.0f;
    float gameViewportMinY_ = 0.0f;
    float gameViewportMaxX_ = 0.0f;
    float gameViewportMaxY_ = 0.0f;
    std::string lastSyncedSceneName_;
    std::string saveStatusMessage_;
    float saveStatusTimer_ = 0.0f;

    // エディター専用の独立デバッグカメラ
    std::unique_ptr<Camera> debugCamera_;

    // Hierarchy選択状態
    std::string selectedItemId_ = "SceneSettings";

    // フレーム毎の動的登録リスト
    std::vector<InspectorItem> inspectorItems_;
    std::map<std::string, std::vector<DebugSection>> debugSections_;
};

} // namespace F9Engine
