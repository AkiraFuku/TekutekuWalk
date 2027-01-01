#pragma once
#include "Phase.h"
#include <memory>
#include "Audio.h"
#include "Vector2.h"
#include "Vector3.h"

namespace F9Engine { class Sprite; }

using namespace F9Engine;

class DefeatPhase :
    public Phase
{
public:
    enum class Step {
        DeathKnockback, // 吹っ飛び・バウンド演出（通常の被弾死）
        FallIntoAbyss,  // 奈落落下専用演出（回転・縮小しながら闇へ吸い込まれる）
        SpriteDropIn,   // スプライト降下演出
        MenuSelect,     // メニュー選択待機
        FadeOut         // 決定後フェードアウト
    };

    enum class MenuItem {
        Retry = 0,
        Quit,
        Count
    };

    void Initialize(Scene* scene) override;
    void Update(Scene* scene) override;
    void Draw(Scene* scene) override;
    void Finalize(Scene* scene) override;

private:
    Step step_ = Step::DeathKnockback;

    // ── 死亡吹っ飛び・バウンド用パラメータ ──
    Vector3 playerAnimPos_ = { 0.0f, 0.0f, 0.0f };
    Vector3 playerAnimRot_ = { 0.0f, 0.0f, 0.0f };
    Vector3 playerBaseScale_ = { 1.0f, 1.0f, 1.0f };
    Vector3 knockbackDir_ = { 0.0f, 0.0f, 0.0f };
    float vy_ = 0.0f;
    float vx_ = 0.0f;
    float rotZSpeed_ = 0.0f;
    float groundY_ = 0.0f;
    float facingDir_ = 1.0f;
    int bounceCount_ = 0;
    float settleTimer_ = 0.0f;

    // ── カメラ画面中央固定用関数 ──
    void UpdateCameraFocus(Scene* scene);
    bool isFallDeath_ = false;
    float fallAnimTimer_ = 0.0f;
    bool fallImpactTriggered_ = false;
    bool isFallPlayerHidden_ = false;
    Vector3 fallImpactPos_ = { 0.0f, 0.0f, 0.0f };

    // ── スプライト降下用パラメータ ──
    float dropTimer_ = 0.0f;
    float dropDuration_ = 0.65f;
    float spriteStartY_ = -200.0f;
    float spriteTargetY_ = 0.0f;

    // ── 死亡演出用ダークフェード ──
    std::unique_ptr<Sprite> darkFadeSprite_;
    float darkFadeAlpha_ = 0.0f;
    float maxDarkFadeAlpha_ = 0.65f; // 薄っすら暗くする最大アルファ値
    float darkFadeSpeed_ = 0.6f;
    float fallDeathThresholdY_ = -5.0f;
    float knockbackVelY_ = 11.5f;
    float knockbackVelX_ = 4.5f;
    float gravity_ = -28.0f;
    float defeatSEVolume_ = 0.25f;
    float dropSEVolume_ = 0.5f;
    float decisionSEVolume_ = 0.8f;
    float fadeOutDuration_ = 1.0f;

    // コンテニュー？スプライト (QContenue.png)
    std::unique_ptr<Sprite> defeatSprite_;
    Vector2 defeatSpriteBaseSize_ = { 576.0f, 136.5f };

    // 下部選択ボタンスプライト
    std::unique_ptr<Sprite> continueButtonSprite_; // resources/ui/result/continue.png
    std::unique_ptr<Sprite> noButtonSprite_;       // resources/ui/result/NO.png
    Vector2 continueButtonBaseSize_ = { 320.0f, 78.5f };
    Vector2 noButtonBaseSize_ = { 160.0f, 99.5f };

    // 選択項目
    MenuItem selectedMenu_ = MenuItem::Retry;

    // ボタン入力指示スプライト (Start.png / push.png)
    std::unique_ptr<Sprite> startSprite_;
    float blinkTimer_ = 0.0f;
    float currentBlinkSpeed_ = 4.0f; // 点滅角速度
    Vector2 baseSize_ = Vector2(0.0f, 0.0f);

    Audio::SoundHandle defeatSE_ = 0;
    Audio::VoiceHandle play_ = 0;
    Audio::SoundHandle decisionSE_ = 0;

    bool isTransitioning_ = false;
    bool imguiTriggerRetry_ = false;
    bool imguiTriggerQuit_ = false;
};

