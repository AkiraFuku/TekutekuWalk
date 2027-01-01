#include "TitlePhase.h"
#include "Input.h"
#include "JsonConfigHelper.h"
#include "SceneManager.h"
#include "Fade.h"
#include "TextureManager.h"
#include "WinApp.h"
#include <cmath>

using namespace F9Engine;


void TitlePhase::Initialize(Scene* scene)
{
    JsonConfigHelper::LoadConfig(
        "PhasesConfig", "resources/config/phases.json", "TitlePhase",
        [this](const JsonManager::json& root) {
            JsonConfigHelper::ReadSection(root, "titlePhase", [this](const JsonManager::json& s) {
                JsonConfigHelper::ReadValue(s, "blinkSpeed", normalBlinkSpeed_);
                JsonConfigHelper::ReadValue(s, "fastBlinkSpeed", fastBlinkSpeed_);
                JsonConfigHelper::ReadValue(s, "startBaseWidth", startBaseWidth_);
                JsonConfigHelper::ReadValue(s, "posYRatio", posYRatio_);
                JsonConfigHelper::ReadValue(s, "spaceKeyOffsetX", spaceKeyOffsetX_);
                JsonConfigHelper::ReadValue(s, "padAOffsetX", padAOffsetX_);
                JsonConfigHelper::ReadValue(s, "minAlpha", minAlpha_);
                JsonConfigHelper::ReadValue(s, "pulseAmp", pulseAmp_);
                JsonConfigHelper::ReadValue(s, "fastOffAlpha", fastOffAlpha_);
                JsonConfigHelper::ReadValue(s, "fastScale", fastScale_);
                JsonConfigHelper::ReadValue(s, "decisionSEVolume", decisionSEVolume_);
                JsonConfigHelper::ReadValue(s, "fadeOutDuration", fadeOutDuration_);
            });
        });

    isTransitioning_ = false;
    blinkTimer_ = 0.0f;
    currentBlinkSpeed_ = normalBlinkSpeed_;

    // テクスチャロードとスプライト生成
    TextureManager::GetInstance()->LoadTexture("resources/ui/guide/Start.png");
    TextureManager::GetInstance()->LoadTexture("resources/ui/guide/push.png");
    startSprite_ = std::make_unique<Sprite>();
    startSprite_->Initialize("resources/ui/guide/Start.png");
    startSprite_->SetAnchorPoint(Anchor::Center);

    Vector2 texSize = startSprite_->GetSize();
    float aspect = (texSize.x > 0.0f && texSize.y > 0.0f) ? (texSize.y / texSize.x) : 0.25f;
    baseSize_ = { startBaseWidth_, startBaseWidth_ * aspect };
    startSprite_->SetSize(baseSize_);

    // 画面下部中央に配置
    const float centerX = static_cast<float>(WinApp::kClientWidth) * 0.5f;
    const float posY = static_cast<float>(WinApp::kClientHeight) * posYRatio_;
    startSprite_->SetPosition({ centerX, posY });

    // 操作ボタンアイコン (SPACEキー / Aボタン) を左右に添えて直感的な案内にする
    TextureManager::GetInstance()->LoadTexture("resources/ui/buttons/BtnKeySpace.png");
    spaceKeySprite_ = std::make_unique<Sprite>();
    spaceKeySprite_->Initialize("resources/ui/buttons/BtnKeySpace.png");
    spaceKeySprite_->SetAnchorPoint(Anchor::Center);
    spaceKeySprite_->SetSize(spaceKeyBaseSize_);
    spaceKeySprite_->SetPosition({ centerX - baseSize_.x * 0.5f + spaceKeyOffsetX_, posY });

    TextureManager::GetInstance()->LoadTexture("resources/ui/buttons/BtnPadA.png");
    padASprite_ = std::make_unique<Sprite>();
    padASprite_->Initialize("resources/ui/buttons/BtnPadA.png");
    padASprite_->SetAnchorPoint(Anchor::Center);
    padASprite_->SetSize(padABaseSize_);
    padASprite_->SetPosition({ centerX + baseSize_.x * 0.5f + padAOffsetX_, posY });

    // 決定効果音のロード
    decisionSE_ = Audio::GetInstance()->LoadAudio("resources/audio/SE/Hit.mp3");
}

void TitlePhase::Update(Scene* scene)
{
    blinkTimer_ += 1.0f / 60.0f;

    Input* input = Input::GetInstance();

    if (!isTransitioning_) {
        // 通常のゆったりとしたサイン波点滅＋わずかな脈動スケール
        float wave = std::sin(blinkTimer_ * currentBlinkSpeed_);
        float alpha = minAlpha_ + (1.0f - minAlpha_) * (0.5f + 0.5f * wave);
        float pulse = 1.0f + pulseAmp_ * wave;
        if (startSprite_) {
            startSprite_->SetSize({ baseSize_.x * pulse, baseSize_.y * pulse });
            startSprite_->SetColor({ 1.0f, 1.0f, 1.0f, alpha });
        }
        if (spaceKeySprite_) {
            spaceKeySprite_->SetSize({ spaceKeyBaseSize_.x * pulse, spaceKeyBaseSize_.y * pulse });
            spaceKeySprite_->SetColor({ 1.0f, 1.0f, 1.0f, alpha });
        }
        if (padASprite_) {
            padASprite_->SetSize({ padABaseSize_.x * pulse, padABaseSize_.y * pulse });
            padASprite_->SetColor({ 1.0f, 1.0f, 1.0f, alpha });
        }

        // キーボード（SPACE, RETURN）またはパッド（A, START）の入力検知
        bool isPressed = input->TriggerKeyDown(DIK_SPACE) ||
                         input->TriggerKeyDown(DIK_RETURN) ||
                         input->TriggerPadDown(0, XINPUT_GAMEPAD_A) ||
                         input->TriggerPadDown(0, XINPUT_GAMEPAD_START);

        if (isPressed) {
            isTransitioning_ = true;
            currentBlinkSpeed_ = fastBlinkSpeed_; // ボタン押下で高速点滅モードへ加速！

            // 決定音の再生
            if (decisionSE_ != 0) {
                Audio::GetInstance()->PlayAudio(decisionSE_, false, decisionSEVolume_, "SE");
            }

            // フェードアウト開始
            Fade::GetInstance()->StartFadeOut(fadeOutDuration_);
        }
    } else {
        // ボタン押下後：高速ピカピカ点滅（明瞭なオン・オフ）＆少し拡大してフィードバック
        float wave = std::sin(blinkTimer_ * currentBlinkSpeed_);
        float fastAlpha = (wave > 0.0f) ? 1.0f : fastOffAlpha_;
        if (startSprite_) {
            startSprite_->SetSize({ baseSize_.x * fastScale_, baseSize_.y * fastScale_ });
            startSprite_->SetColor({ 1.0f, 1.0f, 1.0f, fastAlpha });
        }
        if (spaceKeySprite_) {
            spaceKeySprite_->SetSize({ spaceKeyBaseSize_.x * fastScale_, spaceKeyBaseSize_.y * fastScale_ });
            spaceKeySprite_->SetColor({ 1.0f, 1.0f, 1.0f, fastAlpha });
        }
        if (padASprite_) {
            padASprite_->SetSize({ padABaseSize_.x * fastScale_, padABaseSize_.y * fastScale_ });
            padASprite_->SetColor({ 1.0f, 1.0f, 1.0f, fastAlpha });
        }

        // フェードアウトが完了したらステージセレクトシーンへ遷移
        if (!Fade::GetInstance()->IsFading()) {
            SceneManager::GetInstance()->ChangeScene("StageSelectScene");
        }
    }

    if (startSprite_) {
        startSprite_->Update();
    }
    if (spaceKeySprite_) {
        spaceKeySprite_->Update();
    }
    if (padASprite_) {
        padASprite_->Update();
    }
}

void TitlePhase::Draw(Scene* scene)
{
    if (startSprite_) {
        startSprite_->Draw();
    }
    if (spaceKeySprite_) {
        spaceKeySprite_->Draw();
    }
    if (padASprite_) {
        padASprite_->Draw();
    }
}

void TitlePhase::Finalize(Scene* scene)
{
    startSprite_.reset();
}

