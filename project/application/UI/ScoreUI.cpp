#include "ScoreUI.h"
#include "JsonConfigHelper.h"
#include "NumberTex.h"
#include "Player.h"
#include "Sprite.h"
#include "WinApp.h"

using namespace F9Engine;

void ScoreUI::LoadConfig(const std::string &filePath) {
  JsonConfigHelper::LoadConfig(
      "ScoreUIConfig", filePath, "ScoreUI",
      [this](const JsonManager::json &root) {
        if (root.contains("position") && root["position"].is_array() &&
            root["position"].size() >= 2) {
          position_ = {root["position"][0].get<float>(),
                       root["position"][1].get<float>()};
        }
        JsonConfigHelper::ReadValue(root, "scale", scale_);
        JsonConfigHelper::ReadValue(root, "plateWidth", scoreSpriteWidth_);
        JsonConfigHelper::ReadValue(root, "plateHeight", scoreSpriteHeight_);
        if (root.contains("plateColor") && root["plateColor"].is_array() &&
            root["plateColor"].size() >= 4) {
          plateColor_ = {root["plateColor"][0].get<float>(),
                         root["plateColor"][1].get<float>(),
                         root["plateColor"][2].get<float>(),
                         root["plateColor"][3].get<float>()};
        }
        if (root.contains("counterOffset") && root["counterOffset"].is_array() &&
            root["counterOffset"].size() >= 2) {
          counterOffset_ = {root["counterOffset"][0].get<float>(),
                            root["counterOffset"][1].get<float>()};
        }
        JsonConfigHelper::ReadValue(root, "counterSpacing", counterSpacing_);
        JsonConfigHelper::ReadValue(root, "counterWidth", counterWidth_);
        JsonConfigHelper::ReadValue(root, "counterHeight", counterHeight_);
      });
}

void ScoreUI::Initialize(Player *player) {
  player_ = player;
  position_ = {kDefaultPositionX, kDefaultPositionY};
  scoreSpriteHeight_ = kDefaultScoreSpriteHeight;
  LoadConfig();

  // 1. カービィ64風 左下スコア枠（濃い茶色の木枠・プレート）
  scoreSprite_ = std::make_unique<Sprite>();
  scoreSprite_->Initialize("resources/textures/common/white.png");
  scoreSprite_->SetColor(plateColor_);
  scoreSprite_->SetAnchorPoint({Anchor::TopLeft});

  scoreSprite_->SetPosition(position_);
  scoreSprite_->SetSize(
      {scoreSpriteWidth_ * scale_, scoreSpriteHeight_ * scale_});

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
