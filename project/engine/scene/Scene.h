#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "Audio.h"
#include "DrawFunction.h"

class Phase;
class Player;

namespace F9Engine {


class SceneManager;
class Camera;

class Scene
{
public:
    virtual ~Scene() = default;
    virtual void Initialize() = 0;
    virtual void Finalize() = 0;
    virtual void Update() = 0;
    virtual void Draw() = 0;

    virtual void SetSceneManager(SceneManager* sceneManager) {
        sceneManager_ = sceneManager;
    }
    SceneManager* GetSceneManager() {
        return sceneManager_;
    }

    void ChangeActiveCamera(Camera* targetCamera);

    Camera* GetActiveCamera() const {
        return activeCamera_;
    }

   void ChangePhase(std::unique_ptr<Phase> nextPhase);

   Audio::VoiceHandle getBGMPlayHundle(){
       return bgmHandle_;
   };

   void PrayBGM(Audio::SoundHandle bgmHundle);

   // --- ゲームプレイ共通の仮想関数（ポリモーフィズム） ---
   virtual void TriggerHitStop(float duration = 0.1f) {}
   virtual void RequestCameraShake(float duration = 0.1f, float power = 1.0f) {}
   virtual const std::vector<Triangle>& GetTriangle() const {
       static const std::vector<Triangle> empty;
       return empty;
   }
   virtual Player* GetPlayer() { return nullptr; }
   virtual bool IsGameTimeStopped() const;

   // --- Unity風エディター連携用インターフェース ---
   virtual const char* GetSceneName() const { return "Scene"; }
   virtual void DrawDebugView() { Draw(); }
   virtual void DrawCameraPathGizmo() {}
   virtual bool SaveSceneConfig() { return false; }
   virtual bool LoadSceneConfig() { return false; }
   virtual bool IsEditorPaused() const;
   virtual void SetEditorPaused(bool paused) { isEditorPaused_ = paused; }
   virtual void RequestEditorStep() { isEditorStepFrame_ = true; }
   virtual bool IsUsingDebugCamera() const { return false; }
   virtual void SetUsingDebugCamera(bool use) { (void)use; }

   // 全シーン共通のシミュレーション進行判定 (F1/DebugMode停止 & 1コマ送り対応)
   bool BeginSimulationFrame();
   bool IsLastFrameSimulated() const { return isSimulatedThisFrame_; }

private:
    SceneManager* sceneManager_ = nullptr;

protected:
    Audio::VoiceHandle bgmHandle_ = 0;
    Camera* activeCamera_ = nullptr;
    std::map<std::string, std::unique_ptr<Camera>> cameraMap_;

    std::unique_ptr<Phase> currentPhase_;
    bool isEditorPaused_ = false;
    bool isEditorStepFrame_ = false;
    bool isSimulatedThisFrame_ = true;

};

} // namespace F9Engine
