#include "Scene.h"
#include "Object3dCommon.h"
#include "ParticleManager.h"
#include "PrimitiveDrawer.h"
#include "OffScreen.h"
#include "Phase.h"
#include "ImGuiManager.h"
#include "EditorManager.h"
#include "Input.h"

namespace F9Engine {


// Sceneクラスに共通関数として作ると便利です
void Scene::ChangeActiveCamera(Camera* targetCamera) {
    activeCamera_ = targetCamera;

    // 各マネージャーに新しいカメラを通知
    Object3dCommon::GetInstance()->SetDefaultCamera(activeCamera_);
    ParticleManager::GetInstance()->SetCamera(activeCamera_);
    PrimitiveDrawer::GetInstance()->SetCamera(activeCamera_);
    OffScreen::GetInstance()->SetCamera(activeCamera_);


}

void Scene::ChangePhase(std::unique_ptr<Phase> nextPhase)
{
    // 現在のフェーズをクリア
    if (currentPhase_) {
        currentPhase_->Finalize(this);
        currentPhase_.reset();
    }

    // 新しいフェーズを設定して初期化
    currentPhase_ = std::move(nextPhase);
    if (currentPhase_) {
        currentPhase_->Initialize(this);
    }
}

void Scene::PrayBGM(Audio::SoundHandle bgmHundle)
{

    bgmHandle_ = Audio::GetInstance()->PlayAudio(bgmHundle, true, 0.25f, "BGM");

}

bool Scene::IsEditorPaused() const
{
#ifdef USE_IMGUI
    if (ImGuiManager::GetInstance()->IsShow() && EditorManager::GetInstance()->IsDebugMode()) {
        return true;
    }
#endif
    return isEditorPaused_;
}

bool Scene::IsGameTimeStopped() const
{
    if (IsEditorPaused() && !isSimulatedThisFrame_) {
        return true;
    }
    return false;
}

bool Scene::BeginSimulationFrame()
{
#ifdef USE_IMGUI
    if (Input::GetInstance()->TriggerSystemKeyDown(DIK_F1)) {
        isEditorPaused_ = !isEditorPaused_;
    }
    if (Input::GetInstance()->TriggerSystemKeyDown(DIK_F2)) {
        isEditorStepFrame_ = true;
    }
#endif
    bool allow = !IsEditorPaused() || isEditorStepFrame_;
    isEditorStepFrame_ = false;
    isSimulatedThisFrame_ = allow;
    return allow;
}

} // namespace F9Engine
