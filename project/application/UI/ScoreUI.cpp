#include "ScoreUI.h"
#include "NumberTex.h"
#include "Player.h"
#include "Sprite.h"
#include "WinApp.h"

using namespace F9Engine;


void ScoreUI::Initialize(Player *player) {
  player_ = player;

  // 1. カービィ64風 左下スコア枠（濃い茶色の木枠・プレート）
  scoreSprite_ = std::make_unique<Sprite>();
  scoreSprite_->Initialize("resources/white.png");
  scoreSprite_->SetColor({0.22f, 0.13f, 0.06f, 0.95f});
  scoreSprite_->SetAnchorPoint({Anchor::TopLeft});

  position_ = {kDefaultPositionX, kDefaultPositionY};
  scoreSprite_->SetPosition(position_);
  scoreSprite_->SetSize(
      {scoreSpriteWidth_ * scale_, kDefaultScoreSpriteHeight * scale_});

  // 2. 数字用スプライトの雛形を作成
  basecounterSprite_ = std::make_unique<Sprite>();
  basecounterSprite_->RegisterTextures(NumberTextureRegistration());
  basecounterSprite_->SetSize({counterWidth_ * scale_, counterHeight_ * scale_});
  basecounterSprite_->SetAnchorPoint({Anchor::TopLeft});

  // 3. 2桁分のスプライトを生成
  counterSprite_.clear();
  for (int i = 0; i < kMaxDigits; i++) {
    auto counterSprite = basecounterSprite_->Clone();

    // 桁位置に応じてX座標を左から右へ並べる（10の位、1の位）
    float digitPosX =
        position_.x + counterOffset_.x + (i * counterSpacing_ * scale_);
    float digitPosY = position_.y + counterOffset_.y;

    counterSprite->SetPosition({digitPosX, digitPosY});
    counterSprite_.push_back(std::move(counterSprite));
  }
  currentScore_ = 0; // 初期スコアを0に設定
}

void ScoreUI::Update() {
  if (!player_)
    return;

  // 1. スコアを指定値（100）でリセットする（0〜99の範囲に丸める）
  currentScore_ = currentScore_ % kScoreResetBoundary;
  if (currentScore_ < 0) {
    currentScore_ = 0;
  }

  // 2. 各桁の数値を10進数基準で分解
  int32_t tenDigit = currentScore_ / kRadixValue; // 10の位
  int32_t oneDigit = currentScore_ % kRadixValue; // 1の位

  // 各スプライトに対応する数字テクスチャインデックスを適用
  counterSprite_[kTensPlace]->SetTextureByIndex(static_cast<size_t>(tenDigit));
  counterSprite_[kOnesPlace]->SetTextureByIndex(static_cast<size_t>(oneDigit));

  // 3. 行列等の更新処理
  scoreSprite_->Update();
  for (auto &counterSprite : counterSprite_) {
    counterSprite->Update();
  }
}

void ScoreUI::Draw() {
  if (!this)
    return;

  scoreSprite_->Draw();

  for (auto &counterSprite : counterSprite_) {
    counterSprite->Draw();
  }
}
