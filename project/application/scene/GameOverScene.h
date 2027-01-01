#pragma once
#include "Scene.h"
#include "Camera.h"
#include "SkyBox.h"
#include "Object3d.h"
#include "Terrain.h"
#include "StageBackground.h"
#include "PlayerCustomizeManager.h"
#include "Audio.h"
#include <memory>

namespace F9Engine { class Sprite; }

using namespace F9Engine;

/// <summary>
/// ゲームオーバー画面シーン
/// </summary>
class GameOverScene : public Scene
{
public:
    enum class MenuItem {
        StageSelect = 0,
        Title,
        Count
    };

    GameOverScene();
    ~GameOverScene() override;

    void Initialize() override;
    void Finalize() override;
    void Update() override;
    void Draw() override;
    const char* GetSceneName() const override { return "GameOverScene"; }

private:
    struct GameOverConfig {
        Vector3 camPos = { 0.0f, 1.35f, -4.2f };
        Vector3 camRot = { 0.18f, 0.0f, 0.0f };

        Vector4 dirColor = { 0.22f, 0.25f, 0.40f, 1.0f };
        Vector3 dirDirection = { 0.35f, -0.85f, 0.40f };
        float dirIntensity = 0.20f;
        Vector4 spotColor = { 0.90f, 0.94f, 1.0f, 1.0f };
        Vector3 spotPos = { 0.0f, 3.8f, -0.4f };
        float spotIntensity = 3.0f;
        Vector3 spotDir = { 0.0f, -1.0f, 0.1f };
        float spotDistance = 9.0f;
        float spotDecay = 2.2f;
        float spotAngleRad = 0.45f;
        float spotFalloffRad = 0.22f;

        float terrainPosY = -0.50f;
        float terrainSize = 160.0f;
        Vector4 terrainColor = { 0.14f, 0.16f, 0.24f, 1.0f };
        Vector3 bgDarkenMul = { 0.16f, 0.18f, 0.28f };
        Vector3 playerRotate = { 0.22f, 0.35f, 0.0f };

        Vector2 logoPosRatio = { 0.5f, 0.32f };
        Vector2 stageSelectBtnPosRatio = { 0.36f, 0.72f };
        Vector2 titleBtnPosRatio = { 0.64f, 0.72f };
        float pulseAmp = 0.04f;
        float pulseSpeed = 6.0f;
        float selectedScale = 1.12f;
        float unselectedScale = 0.95f;
        Vector4 unselectedColor = { 0.55f, 0.55f, 0.55f, 0.75f };

        float fadeInDuration = 1.0f;
        float fadeOutDuration = 1.0f;
        float decisionSEVolume = 0.8f;
    };

    void LoadConfig(const std::string& filePath = "resources/config/scenes/GameOverScene.json");

    GameOverConfig config_;
    std::unique_ptr<Camera> camera_;
    std::unique_ptr<SkyBox> skyBox_;
    std::unique_ptr<Terrain> terrain_;
    std::unique_ptr<StageBackground> stageBackground_;
    std::unique_ptr<Object3d> playerObject_;
    PlayerEquipmentVisual equipmentVisual_;
    int dirLightId_ = -1;
    int spotLightId_ = -1;
    std::unique_ptr<Sprite> gameOverLogo_;
    Vector2 gameOverLogoBaseSize_ = { 500.0f, 272.0f };

    // 遷移先選択ボタンスプライト
    std::unique_ptr<Sprite> stageSelectButtonSprite_; // resources/ui/result/StageSerect.png
    std::unique_ptr<Sprite> titleButtonSprite_;       // resources/ui/result/GoToTitle.png
    Vector2 stageSelectBaseSize_ = { 330.0f, 106.0f };
    Vector2 titleBaseSize_ = { 300.0f, 126.0f };

    float blinkTimer_ = 0.0f;
    MenuItem selectedMenu_ = MenuItem::StageSelect;

    Audio::SoundHandle decisionSE_ = 0;
    bool isTransitioning_ = false;
    bool imguiTriggerStageSelect_ = false;
    bool imguiTriggerTitle_ = false;
};
