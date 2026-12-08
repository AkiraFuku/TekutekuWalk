#include "TitlePhase.h"
#include "Input.h"
#include "SceneManager.h"
#include "Fade.h"
#include "TextureManager.h"
#include "WinApp.h"
#include <cmath>

using namespace F9Engine;


void TitlePhase::Initialize(Scene* scene)
{
    isTransitioning_ = false;
    blinkTimer_ = 0.0f;
    currentBlinkSpeed_ = 4.0f; // 通常時の点滅速度（約1.6秒周期）

    // テクスチャロードとスプライト生成
    TextureManager::GetInstance()->LoadTexture("resources/Gaid/Start.png");
    TextureManager::GetInstance()->LoadTexture("resources/Gaid/push.png");
    startSprite_ = std::make_unique<Sprite>();
    startSprite_->Initialize("resources/Gaid/Start.png");
    startSprite_->SetAnchorPoint(Anchor::Center);

    Vector2 texSize = startSprite_->GetSize();
    float aspect = (texSize.x > 0.0f && texSize.y > 0.0f) ? (texSize.y / texSize.x) : 0.25f;
    baseSize_ = { 200.0f, 200.0f * aspect };
    startSprite_->SetSize(baseSize_);

    // 画面下部中央（幅1280の中央 640、高さ720の下寄り 595）に配置
    const float centerX = static_cast<float>(WinApp::kClientWidth) * 0.5f;
    const float posY = static_cast<float>(WinApp::kClientHeight) * 0.83f;
    startSprite_->SetPosition({ centerX, posY });

    // 操作ボタンアイコン (SPACEキー / Aボタン) を左右に添えて直感的な案内にする
    TextureManager::GetInstance()->LoadTexture("resources/UI/BtnKeySpace.png");
    spaceKeySprite_ = std::make_unique<Sprite>();
    spaceKeySprite_->Initialize("resources/UI/BtnKeySpace.png");
    spaceKeySprite_->SetAnchorPoint(Anchor::Center);
    spaceKeySprite_->SetSize(spaceKeyBaseSize_);
    spaceKeySprite_->SetPosition({ centerX - baseSize_.x * 0.5f - 44.0f, posY });

    TextureManager::GetInstance()->LoadTexture("resources/UI/BtnPadA.png");
    padASprite_ = std::make_unique<Sprite>();
    padASprite_->Initialize("resources/UI/BtnPadA.png");
    padASprite_->SetAnchorPoint(Anchor::Center);
    padASprite_->SetSize(padABaseSize_);
    padASprite_->SetPosition({ centerX + baseSize_.x * 0.5f + 30.0f, posY });

    // 決定効果音のロード
    decisionSE_ = Audio::GetInstance()->LoadAudio("resources/Audio/SE/Hit.mp3");
}

void TitlePhase::Update(Scene* scene)
{
    blinkTimer_ += 1.0f / 60.0f;

    Input* input = Input::GetInstance();

    if (!isTransitioning_) {
        // 通常のゆったりとしたサイン波点滅＋わずかな脈動スケール
        float wave = std::sin(blinkTimer_ * currentBlinkSpeed_);
        float alpha = 0.35f + 0.65f * (0.5f + 0.5f * wave);
        float pulse = 1.0f + 0.04f * wave;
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
            currentBlinkSpeed_ = 35.0f; // ボタン押下で高速点滅モードへ加速！

            // 決定音の再生
            if (decisionSE_ != 0) {
                Audio::GetInstance()->PlayAudio(decisionSE_, false, 0.8f, "SE");
            }

            // フェードアウト開始（1.2秒かけて暗転）
            Fade::GetInstance()->StartFadeOut(1.2f);
        }
    } else {
        // ボタン押下後：高速ピカピカ点滅（明瞭なオン・オフ）＆少し拡大してフィードバック
        float wave = std::sin(blinkTimer_ * currentBlinkSpeed_);
        float fastAlpha = (wave > 0.0f) ? 1.0f : 0.08f;
        if (startSprite_) {
            startSprite_->SetSize({ baseSize_.x * 1.15f, baseSize_.y * 1.15f });
            startSprite_->SetColor({ 1.0f, 1.0f, 1.0f, fastAlpha });
        }
        if (spaceKeySprite_) {
            spaceKeySprite_->SetSize({ spaceKeyBaseSize_.x * 1.15f, spaceKeyBaseSize_.y * 1.15f });
            spaceKeySprite_->SetColor({ 1.0f, 1.0f, 1.0f, fastAlpha });
        }
        if (padASprite_) {
            padASprite_->SetSize({ padABaseSize_.x * 1.15f, padABaseSize_.y * 1.15f });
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

