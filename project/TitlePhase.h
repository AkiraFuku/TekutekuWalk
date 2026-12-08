#pragma once
#include "Phase.h"
#include "Sprite.h"
#include "Audio.h"
#include <memory>

using namespace F9Engine;

class TitlePhase :
    public Phase
{
public:
    ~TitlePhase() override = default;
    void Initialize(Scene* scene) override;
    void Update(Scene* scene) override;
    void Draw(Scene* scene) override;
    void Finalize(Scene* scene) override;
private:
    bool isTransitioning_ = false;

    // ボタン入力指示スプライト (Start.png + SPACE / A ボタンアイコン)
    std::unique_ptr<Sprite> startSprite_;
    std::unique_ptr<Sprite> spaceKeySprite_;
    std::unique_ptr<Sprite> padASprite_;
    float blinkTimer_ = 0.0f;
    float currentBlinkSpeed_ = 4.0f; // 点滅角速度 (通常時: 約1.6秒周期)
    Vector2 baseSize_ = { 0.0f, 0.0f };
    Vector2 spaceKeyBaseSize_ = { 60.0f, 30.0f };
    Vector2 padABaseSize_ = { 34.0f, 34.0f };

    Audio::SoundHandle decisionSE_ = 0;
};


