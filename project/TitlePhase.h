#pragma once
#include "Phase.h"
#include "Sprite.h"
#include "Audio.h"
#include <memory>

class TitlePhase :
    public Phase
{
public:
    ~TitlePhase() override = default;
    void Initialize(F9Engine::Scene* scene) override;
    void Update(F9Engine::Scene* scene) override;
    void Draw(F9Engine::Scene* scene) override;
    void Finalize(F9Engine::Scene* scene) override;
private:
    bool isTransitioning_ = false;

    // ボタン入力指示スプライト (Start.png)
    std::unique_ptr<F9Engine::Sprite> startSprite_;
    float blinkTimer_ = 0.0f;
    float currentBlinkSpeed_ = 4.0f; // 点滅角速度 (通常時: 約1.6秒周期)
    F9Engine::Vector2 baseSize_ = { 0.0f, 0.0f };

    F9Engine::Audio::SoundHandle decisionSE_ = 0;
};


