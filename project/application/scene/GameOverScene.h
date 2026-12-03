#pragma once
#include "Scene.h"
#include "Camera.h"
#include "SkyBox.h"
#include "Audio.h"
#include <memory>

namespace F9Engine { class Sprite; }

/// <summary>
/// ゲームオーバー画面シーン
/// </summary>
class GameOverScene : public F9Engine::Scene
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
    std::unique_ptr<F9Engine::Camera> camera_;
    std::unique_ptr<F9Engine::SkyBox> skyBox_;
    std::unique_ptr<F9Engine::Sprite> gameOverLogo_;
    F9Engine::Vector2 gameOverLogoBaseSize_ = { 500.0f, 272.0f };

    // 遷移先選択ボタンスプライト
    std::unique_ptr<F9Engine::Sprite> stageSelectButtonSprite_; // resources/GAMOVER/StageSerect.png
    std::unique_ptr<F9Engine::Sprite> titleButtonSprite_;       // resources/GAMOVER/GoToTitle.png
    F9Engine::Vector2 stageSelectBaseSize_ = { 330.0f, 106.0f };
    F9Engine::Vector2 titleBaseSize_ = { 300.0f, 126.0f };

    float blinkTimer_ = 0.0f;
    MenuItem selectedMenu_ = MenuItem::StageSelect;

    F9Engine::Audio::SoundHandle decisionSE_ = 0;
    bool isTransitioning_ = false;
    bool imguiTriggerStageSelect_ = false;
    bool imguiTriggerTitle_ = false;
};
