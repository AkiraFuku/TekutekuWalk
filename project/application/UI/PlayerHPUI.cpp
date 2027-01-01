#include "PlayerHPUI.h"
#include "Input.h"
#include "JsonConfigHelper.h"
#include "Player.h"
#include "PlayerState.h"
#include "Sprite.h"
#include "TextureManager.h"
#include <algorithm>
#include <filesystem>
#include <string>

using namespace F9Engine;

namespace {

void ReadVec2(const JsonManager::json &obj, const char *key, Vector2 &out) {
  if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 2) {
    out.x = obj[key][0].get<float>();
    out.y = obj[key][1].get<float>();
  }
}

void ReadVec4(const JsonManager::json &obj, const char *key, Vector4 &out) {
  if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 4) {
    out.x = obj[key][0].get<float>();
    out.y = obj[key][1].get<float>();
    out.z = obj[key][2].get<float>();
    out.w = obj[key][3].get<float>();
  }
}

} // namespace

void PlayerHPUI::LoadConfig(const std::string &filePath) {
  JsonConfigHelper::LoadConfig(
      "PlayerHPUIConfig", filePath, "PlayerHPUI",
      [this](const JsonManager::json &root) {
        JsonConfigHelper::ReadSection(
            root, "bar", [this](const JsonManager::json &s) {
              ReadVec2(s, "position", position_);
              JsonConfigHelper::ReadValue(s, "width", hpSpriteWidth_);
              JsonConfigHelper::ReadValue(s, "height", uiConfig_.barHeight);
              JsonConfigHelper::ReadValue(s, "trimHeight", uiConfig_.trimHeight);
              ReadVec4(s, "color", uiConfig_.barColor);
              ReadVec4(s, "trimColor", uiConfig_.trimColor);
            });

        JsonConfigHelper::ReadSection(
            root, "hpCounter", [this](const JsonManager::json &s) {
              ReadVec2(s, "offset", counterOffset_);
              JsonConfigHelper::ReadValue(s, "spacing", counterSpacing_);
              ReadVec2(s, "size", counterSize_);
            });

        JsonConfigHelper::ReadSection(
            root, "stateCard", [this](const JsonManager::json &s) {
              ReadVec2(s, "cardOffset", uiConfig_.stateCardOffset);
              ReadVec2(s, "cardSize", uiConfig_.stateCardSize);
              ReadVec4(s, "cardColor", uiConfig_.stateCardColor);
              ReadVec2(s, "markOffset", uiConfig_.stateMarkOffset);
              JsonConfigHelper::ReadValue(s, "markSize", markSize_);
            });

        JsonConfigHelper::ReadSection(
            root, "weaponSlots", [this](const JsonManager::json &s) {
              JsonConfigHelper::ReadValue(s, "startX", uiConfig_.slotStartX);
              JsonConfigHelper::ReadValue(s, "spacing", uiConfig_.slotSpacing);
              JsonConfigHelper::ReadValue(s, "centerY", uiConfig_.slotCenterY);
              ReadVec2(s, "cardSize", weaponIconCardSize_);
              ReadVec2(s, "iconSize", weaponIconBaseSize_);
              ReadVec2(s, "btnMarkOffset", weaponBtnMarkOffset_);
              ReadVec2(s, "btnMarkSize", weaponBtnMarkSize_);
              ReadVec2(s, "jumpBtnMarkSizeKeyMouse",
                       uiConfig_.jumpBtnMarkSizeKeyMouse);
              ReadVec2(s, "jumpBtnMarkOffset", uiConfig_.jumpBtnMarkOffset);
              JsonConfigHelper::ReadValue(s, "popScale", uiConfig_.popScale);
              JsonConfigHelper::ReadValue(s, "popReturnSpeed",
                                          uiConfig_.popReturnSpeed);
              JsonConfigHelper::ReadValue(s, "lowEnergyThreshold",
                                          uiConfig_.lowEnergyThreshold);
              ReadVec4(s, "cardBgColor", uiConfig_.cardBgColor);
              ReadVec4(s, "cardFillNormalColor", uiConfig_.cardFillNormalColor);
              ReadVec4(s, "cardFillLowColor", uiConfig_.cardFillLowColor);
              ReadVec4(s, "cardFillCooldownColor",
                       uiConfig_.cardFillCooldownColor);
              ReadVec4(s, "iconCooldownColor", uiConfig_.iconCooldownColor);
              ReadVec4(s, "markCooldownColor", uiConfig_.markCooldownColor);
            });
      });
}

void PlayerHPUI::Initialize(Player *player) {
  if (!player) {
    return;
  }
  player_ = player;
  LoadConfig("resources/config/player_hp_ui.json");

  // 1. カービィ64風 下部UIベースバー（木目調の温かみのあるゴールド・オーカー色）
  hpSprite_ = std::make_unique<Sprite>();
  hpSprite_->Initialize("resources/textures/common/white.png");
  hpSprite_->SetColor(uiConfig_.barColor);
  hpSprite_->SetAnchorPoint({Anchor::TopLeft});
  hpSprite_->SetPosition({position_.x, position_.y});
  hpSprite_->SetSize({hpSpriteWidth_, uiConfig_.barHeight});

  // バー上部の木枠トリムライン（濃い茶色）
  barTrimSprite_ = std::make_unique<Sprite>();
  barTrimSprite_->Initialize("resources/textures/common/white.png");
  barTrimSprite_->SetColor(uiConfig_.trimColor);
  barTrimSprite_->SetAnchorPoint({Anchor::TopLeft});
  barTrimSprite_->SetPosition({position_.x, position_.y});
  barTrimSprite_->SetSize({hpSpriteWidth_, uiConfig_.trimHeight});

  // 2. HPカウンター（卵型アイコン）の雛形
  baseCounterSprite_ = std::make_unique<Sprite>();
  baseCounterSprite_->Initialize("resources/ui/hp/ActiveHP.png");
  baseCounterSprite_->RegisterTexture("resources/ui/hp/DeactiveHP.png");
  baseCounterSprite_->SetSize({counterSize_.x, counterSize_.y});
  baseCounterSprite_->SetAnchorPoint({Anchor::TopLeft});

  // プレイヤーの最大HPを取得してスプライト生成
  int maxHP = player_->GetMaxHitPoints();
  CounterSprite_.clear();

  float counterStartX = position_.x + counterOffset_.x;
  float counterStartY = position_.y + counterOffset_.y;

  for (int i = 0; i < maxHP; i++) {
    auto counterSprite = baseCounterSprite_->Clone();
    counterSprite->SetPosition(
        {counterStartX + i * counterSpacing_, counterStartY});
    CounterSprite_.push_back(std::move(counterSprite));
  }

  // 3. カービィ64風 右側：コピー能力（形態）表示カード枠（白カード）
  stateCardSprite_ = std::make_unique<Sprite>();
  stateCardSprite_->Initialize("resources/textures/common/white.png");
  stateCardSprite_->SetColor(uiConfig_.stateCardColor);
  stateCardSprite_->SetAnchorPoint({Anchor::TopLeft});
  stateCardSprite_->SetPosition(
      {position_.x + uiConfig_.stateCardOffset.x,
       position_.y + uiConfig_.stateCardOffset.y});
  stateCardSprite_->SetSize(uiConfig_.stateCardSize);

  // 形態アイコンスプライト
  stateSprite_ = std::make_unique<Sprite>();
  stateSprite_->Initialize("resources/ui/mark/WarlkMark.png");
  stateSprite_->RegisterTexture("resources/ui/mark/JumpMark.png");
  stateSprite_->RegisterTexture("resources/ui/mark/BulletMark.png");
  stateSprite_->SetAnchorPoint({Anchor::TopLeft});
  stateSprite_->SetPosition(
      {position_.x + uiConfig_.stateMarkOffset.x,
       position_.y + uiConfig_.stateMarkOffset.y});
  stateSprite_->SetSize({markSize_, markSize_});

  // 4. 操作・武器アイコンUI（ジャンプ・ダッシュ・近接攻撃・マシンガン）
  const float slotStartX = uiConfig_.slotStartX;
  const float slotSpacing = uiConfig_.slotSpacing;
  const float slotCenterY = uiConfig_.slotCenterY;

  wasAirborne_ = !player_->IsGround();
  wasHoverIconActive_ = player_->IsHoverIconActive();
  InitializeWeaponSlot(
      jumpIcon_, {slotStartX + slotSpacing * 0.0f, slotCenterY},
      "resources/ui/buttons/JumpIcon.png", "resources/ui/buttons/BtnKeySpace.png",
      "resources/ui/buttons/BtnPadA.png", player_->GetHoverEnergyRatio());
  jumpIcon_.btnMarkSizeKeyMouse = uiConfig_.jumpBtnMarkSizeKeyMouse;
  jumpIcon_.btnMarkOffset = uiConfig_.jumpBtnMarkOffset;
  if (jumpIcon_.buttonMarkSprite && !jumpIcon_.isBtnGamepad) {
    jumpIcon_.buttonMarkSprite->SetSize(jumpIcon_.btnMarkSizeKeyMouse);
    jumpIcon_.buttonMarkSprite->SetPosition(
        {position_.x + jumpIcon_.centerOffset.x + jumpIcon_.btnMarkOffset.x,
         position_.y + jumpIcon_.centerOffset.y + jumpIcon_.btnMarkOffset.y});
  }
  jumpIcon_.iconTexIndexDefault = 0;
  if (std::filesystem::exists("resources/ui/buttons/HoverIcon.png")) {
    jumpIcon_.iconTexIndexAlt =
        jumpIcon_.iconSprite->RegisterTexture("resources/ui/buttons/HoverIcon.png");
  } else {
    jumpIcon_.iconTexIndexAlt = jumpIcon_.iconTexIndexDefault;
  }

  wasDashStepping_ = player_->IsDashStepActive();
  InitializeWeaponSlot(
      dashIcon_, {slotStartX + slotSpacing * 1.0f, slotCenterY},
      "resources/ui/buttons/DashIcon.png", "resources/ui/buttons/BtnKeyShift.png",
      "resources/ui/buttons/BtnPadRB.png", player_->GetDashStepRecoveryRatio());

  wasMeleeAttacking_ = player_->IsAttacking();
  wasDashAttackIcon_ = player_->IsDashing() || player_->IsDashAttackActive();
  wasHasDisposableWeapon_ = player_->HasDisposableWeapon();
  prevDisposableAmmo_ = player_->GetDisposableWeaponAmmo();
  InitializeWeaponSlot(
      meleeIcon_, {slotStartX + slotSpacing * 2.0f, slotCenterY},
      "resources/ui/buttons/MeleeIcon.png", "resources/ui/buttons/BtnMouseLeft.png",
      "resources/ui/buttons/BtnPadB.png", player_->GetMeleeRecoveryRatio());
  meleeIcon_.iconTexIndexDefault = 0;
  if (std::filesystem::exists("resources/ui/buttons/DashAttackIcon.png")) {
    meleeIcon_.iconTexIndexAlt =
        meleeIcon_.iconSprite->RegisterTexture("resources/ui/buttons/DashAttackIcon.png");
  } else {
    meleeIcon_.iconTexIndexAlt = meleeIcon_.iconTexIndexDefault;
  }
  if (std::filesystem::exists("resources/ui/buttons/MachineGunIcon.png")) {
    meleeTexIndexDisposableMG_ =
        meleeIcon_.iconSprite->RegisterTexture("resources/ui/buttons/MachineGunIcon.png");
  } else {
    meleeTexIndexDisposableMG_ = meleeIcon_.iconTexIndexDefault;
  }
  currentMeleeTexIndex_ = meleeIcon_.iconTexIndexDefault;

  prevShootEnergyRatio_ = player_->GetShootEnergyRatio();
  wasShootOverheated_ = player_->IsShootOverheated();
  InitializeWeaponSlot(
      shootIcon_, {slotStartX + slotSpacing * 3.0f, slotCenterY},
      "resources/ui/buttons/MachineGunIcon.png", "resources/ui/buttons/BtnMouseRight.png",
      "resources/ui/buttons/BtnPadX.png", prevShootEnergyRatio_);
}

void PlayerHPUI::Update() {
  if (!player_) {
    return;
  }
  int currentHP = player_->GetHitPoints(); // 現在のHPを取得
  int maxHP = player_->GetMaxHitPoints();  // 最大のHPを取得

  float counterStartX = position_.x + counterOffset_.x;
  float counterStartY = position_.y + counterOffset_.y;

  while (CounterSprite_.size() > static_cast<size_t>(maxHP)) {
    CounterSprite_.pop_back();
  }
  while (CounterSprite_.size() < static_cast<size_t>(maxHP)) {
    auto counterSprite = baseCounterSprite_->Clone();
    counterSprite->SetPosition(
        {counterStartX + CounterSprite_.size() * counterSpacing_,
         counterStartY});
    CounterSprite_.push_back(std::move(counterSprite));
  }

  // 各スプライトのテクスチャを現在HPに応じて切り替える
  for (size_t i = 0; i < CounterSprite_.size(); i++) {
    if (static_cast<int>(i) < currentHP) {
      CounterSprite_[i]->SetTextureByIndex(texIndexFull_);
    } else {
      CounterSprite_[i]->SetTextureByIndex(texIndexEmpty_);
    }
  }

  hpSprite_->Update();
  if (barTrimSprite_) {
    barTrimSprite_->Update();
  }
  if (stateCardSprite_) {
    stateCardSprite_->Update();
  }

  for (auto &counterSprite : CounterSprite_) {
    counterSprite->Update();
  }

  // --- Markアイコンの切り替え ---
  if (stateSprite_) {
    const char *stateName =
        player_->GetState() ? player_->GetState()->GetName() : "Normal";
    std::string name(stateName);

    if (name == "Bound") {
      stateSprite_->SetTextureByIndex(markTexIndexJump_);
    } else if (name == "RideOnTest") {
      stateSprite_->SetTextureByIndex(markTexIndexBullet_);
    } else {
      stateSprite_->SetTextureByIndex(markTexIndexWalk_);
    }

    stateSprite_->Update();
  }

  // --- 操作・武器アイコンUI更新 ---
  const float dt = player_->GetDeltaTime();

  // ジャンプ / ホバージャンプ（ホバー発動条件を満たすかホバー中は専用アイコンへ切替＆ゲージ消費）
  const bool isAirborne = !player_->IsGround();
  const float hoverRatio =
      std::clamp(player_->GetHoverEnergyRatio(), 0.0f, 1.0f);
  const bool isHoverIcon = player_->IsHoverIconActive();
  const bool hoverIconSwitched = (wasHoverIconActive_ != isHoverIcon);
  if (hoverIconSwitched && jumpIcon_.iconSprite) {
    jumpIcon_.isIconAlt = isHoverIcon;
    jumpIcon_.iconSprite->SetTextureByIndex(
        isHoverIcon ? jumpIcon_.iconTexIndexAlt
                    : jumpIcon_.iconTexIndexDefault);
  }
  wasHoverIconActive_ = isHoverIcon;
  const bool jumpPop = (wasAirborne_ != isAirborne) || hoverIconSwitched;
  wasAirborne_ = isAirborne;
  UpdateWeaponSlot(jumpIcon_, dt, hoverRatio, (hoverRatio <= 0.0f), jumpPop,
                   true);

  // ダッシュ / ステップ（ステップ中は進捗に応じて貯まり、終了で有効化＋ポップ）
  const bool isDashStep = player_->IsDashStepActive();
  const float dashRatio =
      std::clamp(player_->GetDashStepRecoveryRatio(), 0.0f, 1.0f);
  const bool dashPop = (wasDashStepping_ != isDashStep);
  wasDashStepping_ = isDashStep;
  UpdateWeaponSlot(dashIcon_, dt, dashRatio, isDashStep, dashPop, false);

  // 近接攻撃 / ダッシュ攻撃 / 使い捨て武器（ダッシュ中はダッシュ攻撃、非ダッシュ時は使い捨て武器へ切替）
  const bool isMeleeAttacking = player_->IsAttacking();
  const bool isDashAttackIcon =
      player_->IsDashing() || player_->IsDashAttackActive();
  const bool hasDisposable = player_->HasDisposableWeapon();
  const auto dispType = player_->GetDisposableWeaponType();
  const int currentDispAmmo = player_->GetDisposableWeaponAmmo();

  size_t targetMeleeTex = meleeIcon_.iconTexIndexDefault;
  float meleeSlotRatio =
      std::clamp(player_->GetMeleeRecoveryRatio(), 0.0f, 1.0f);
  bool meleeSlotCooldown = isMeleeAttacking;
  bool useGaugeColor = false;

  if (isDashAttackIcon &&
      !(hasDisposable &&
        dispType == Player::DisposableWeaponType::RocketPunchMissile)) {
    targetMeleeTex = meleeIcon_.iconTexIndexAlt;
  } else if (hasDisposable &&
             (dispType == Player::DisposableWeaponType::MachineGun ||
              dispType == Player::DisposableWeaponType::RocketPunchMissile)) {
    targetMeleeTex = meleeTexIndexDisposableMG_;
    const int maxAmmo = (std::max)(1, player_->GetDisposableWeaponMaxAmmo());
    meleeSlotRatio =
        std::clamp(static_cast<float>(currentDispAmmo) /
                       static_cast<float>(maxAmmo),
                   0.0f, 1.0f);
    meleeSlotCooldown = false;
    useGaugeColor = true;
  }

  const bool meleeIconSwitched = (currentMeleeTexIndex_ != targetMeleeTex);
  if (meleeIconSwitched && meleeIcon_.iconSprite) {
    currentMeleeTexIndex_ = targetMeleeTex;
    meleeIcon_.isIconAlt = (targetMeleeTex != meleeIcon_.iconTexIndexDefault);
    meleeIcon_.iconSprite->SetTextureByIndex(targetMeleeTex);
  }

  const bool dispAmmoUsed =
      (wasHasDisposableWeapon_ && hasDisposable &&
       currentDispAmmo < prevDisposableAmmo_);
  const bool meleePop = (wasMeleeAttacking_ != isMeleeAttacking) ||
                        meleeIconSwitched || dispAmmoUsed;

  wasDashAttackIcon_ = isDashAttackIcon;
  wasMeleeAttacking_ = isMeleeAttacking;
  wasHasDisposableWeapon_ = hasDisposable;
  prevDisposableAmmo_ = currentDispAmmo;

  UpdateWeaponSlot(meleeIcon_, dt, meleeSlotRatio, meleeSlotCooldown, meleePop,
                   useGaugeColor);

  // マシンガン
  const float shootRatio =
      std::clamp(player_->GetShootEnergyRatio(), 0.0f, 1.0f);
  const bool overheated = player_->IsShootOverheated();
  const bool shootPop = (shootRatio < prevShootEnergyRatio_ - 0.001f) ||
                        (wasShootOverheated_ && !overheated);
  prevShootEnergyRatio_ = shootRatio;
  wasShootOverheated_ = overheated;
  UpdateWeaponSlot(shootIcon_, dt, shootRatio, overheated, shootPop, true);
}

void PlayerHPUI::Draw() {
  if (!player_) {
    return;
  }

  hpSprite_->Draw();
  if (barTrimSprite_) {
    barTrimSprite_->Draw();
  }
  if (stateCardSprite_) {
    stateCardSprite_->Draw();
  }

  for (auto &counterSprite : CounterSprite_) {
    counterSprite->Draw();
  }

  if (stateSprite_) {
    stateSprite_->Draw();
  }

  DrawWeaponSlot(jumpIcon_, player_->GetHoverEnergyRatio());
  DrawWeaponSlot(dashIcon_, player_->GetDashStepRecoveryRatio());
  DrawWeaponSlot(meleeIcon_, player_->GetMeleeRecoveryRatio());
  DrawWeaponSlot(shootIcon_, player_->GetShootEnergyRatio());
}

void PlayerHPUI::InitializeWeaponSlot(WeaponIconSlot &slot,
                                      const Vector2 &centerOffset,
                                      const std::string &iconPath,
                                      const std::string &keyMouseBtnPath,
                                      const std::string &gamepadBtnPath,
                                      float initialRatio) {
  slot.centerOffset = centerOffset;
  slot.btnMarkSizeKeyMouse = weaponBtnMarkSize_;
  slot.btnMarkSizeGamepad = weaponBtnMarkSize_;
  slot.btnMarkOffset = weaponBtnMarkOffset_;
  slot.scale = 1.0f;

  const Vector2 iconCenter = {position_.x + slot.centerOffset.x,
                              position_.y + slot.centerOffset.y};
  const float clampedRatio = std::clamp(initialRatio, 0.0f, 1.0f);

  // 1. 後ろの暗い下地枠
  slot.cardBgSprite = std::make_unique<Sprite>();
  slot.cardBgSprite->Initialize("resources/textures/common/white.png");
  slot.cardBgSprite->SetColor(uiConfig_.cardBgColor);
  slot.cardBgSprite->SetAnchorPoint(Anchor::Center);
  slot.cardBgSprite->SetPosition(iconCenter);
  slot.cardBgSprite->SetSize(weaponIconCardSize_);

  // 2. 後ろの白いゲージ本体（下基準で高さが ratio に応じて増減）
  slot.cardFillSprite = std::make_unique<Sprite>();
  slot.cardFillSprite->Initialize("resources/textures/common/white.png");
  slot.cardFillSprite->SetColor(uiConfig_.cardFillNormalColor);
  slot.cardFillSprite->SetAnchorPoint(Anchor::BottomMin);
  slot.cardFillSprite->SetPosition(
      {iconCenter.x, iconCenter.y + weaponIconCardSize_.y * 0.5f});
  slot.cardFillSprite->SetSize(
      {weaponIconCardSize_.x, weaponIconCardSize_.y * clampedRatio});

  // 3. 手前の武器アイコン本体（常にフルサイズで表示）
  slot.iconSprite = std::make_unique<Sprite>();
  slot.iconSprite->Initialize(iconPath);
  slot.iconSprite->SetColor({1.0f, 1.0f, 1.0f, 1.0f});
  slot.iconSprite->SetAnchorPoint(Anchor::Center);
  slot.iconSprite->SetPosition(iconCenter);
  slot.iconSprite->SetSize(weaponIconBaseSize_);

  // 4. 上部の発動ボタンマーク
  slot.buttonMarkSprite = std::make_unique<Sprite>();
  slot.buttonMarkSprite->Initialize(keyMouseBtnPath);
  slot.btnTexIndexKeyMouse = 0;
  slot.btnTexIndexGamepad =
      slot.buttonMarkSprite->RegisterTexture(gamepadBtnPath);
  slot.buttonMarkSprite->SetAnchorPoint(Anchor::Center);
  slot.buttonMarkSprite->SetPosition(
      {iconCenter.x + slot.btnMarkOffset.x,
       iconCenter.y + slot.btnMarkOffset.y});

  slot.isBtnGamepad = Input::GetInstance()->IsUsingGamepad();
  slot.buttonMarkSprite->SetTextureByIndex(
      slot.isBtnGamepad ? slot.btnTexIndexGamepad : slot.btnTexIndexKeyMouse);
  const Vector2 &initialBtnSize =
      slot.isBtnGamepad ? slot.btnMarkSizeGamepad : slot.btnMarkSizeKeyMouse;
  slot.buttonMarkSprite->SetSize(initialBtnSize);
}

void PlayerHPUI::UpdateWeaponSlot(WeaponIconSlot &slot, float dt, float ratio,
                                  bool isCooldown, bool triggerPop,
                                  bool lowEnergyWarning) {
  if (triggerPop) {
    slot.scale = uiConfig_.popScale;
  }
  slot.scale += (1.0f - slot.scale) *
                (std::min)(1.0f, dt * uiConfig_.popReturnSpeed);

  const float clampedRatio = std::clamp(ratio, 0.0f, 1.0f);
  const Vector2 iconCenter = {position_.x + slot.centerOffset.x,
                              position_.y + slot.centerOffset.y};
  const Vector2 scaledCardSize = {weaponIconCardSize_.x * slot.scale,
                                  weaponIconCardSize_.y * slot.scale};
  const Vector2 scaledIconSize = {weaponIconBaseSize_.x * slot.scale,
                                  weaponIconBaseSize_.y * slot.scale};

  const Vector4 cardFillColor =
      isCooldown
          ? uiConfig_.cardFillCooldownColor
          : ((lowEnergyWarning && clampedRatio <= uiConfig_.lowEnergyThreshold)
                 ? uiConfig_.cardFillLowColor
                 : uiConfig_.cardFillNormalColor);
  const Vector4 iconColor = isCooldown
                                ? uiConfig_.iconCooldownColor
                                : Vector4{1.0f, 1.0f, 1.0f, 1.0f};
  const Vector4 markColor = isCooldown
                                ? uiConfig_.markCooldownColor
                                : Vector4{1.0f, 1.0f, 1.0f, 1.0f};

  if (slot.cardBgSprite) {
    slot.cardBgSprite->SetPosition(iconCenter);
    slot.cardBgSprite->SetSize(scaledCardSize);
    slot.cardBgSprite->Update();
  }
  if (slot.cardFillSprite) {
    slot.cardFillSprite->SetPosition(
        {iconCenter.x, iconCenter.y + scaledCardSize.y * 0.5f});
    slot.cardFillSprite->SetSize(
        {scaledCardSize.x, scaledCardSize.y * clampedRatio});
    slot.cardFillSprite->SetColor(cardFillColor);
    slot.cardFillSprite->Update();
  }
  if (slot.iconSprite) {
    slot.iconSprite->SetPosition(iconCenter);
    slot.iconSprite->SetSize(scaledIconSize);
    slot.iconSprite->SetColor(iconColor);
    slot.iconSprite->Update();
  }
  if (slot.buttonMarkSprite) {
    const bool usePad = Input::GetInstance()->IsUsingGamepad();
    if (usePad != slot.isBtnGamepad) {
      slot.isBtnGamepad = usePad;
      slot.buttonMarkSprite->SetTextureByIndex(
          slot.isBtnGamepad ? slot.btnTexIndexGamepad
                            : slot.btnTexIndexKeyMouse);
    }
    const Vector2 &targetBtnSize =
        slot.isBtnGamepad ? slot.btnMarkSizeGamepad : slot.btnMarkSizeKeyMouse;
    slot.buttonMarkSprite->SetPosition(
        {iconCenter.x + slot.btnMarkOffset.x * slot.scale,
         iconCenter.y + slot.btnMarkOffset.y * slot.scale});
    slot.buttonMarkSprite->SetSize(
        {targetBtnSize.x * slot.scale, targetBtnSize.y * slot.scale});
    slot.buttonMarkSprite->SetColor(markColor);
    slot.buttonMarkSprite->Update();
  }
}

void PlayerHPUI::DrawWeaponSlot(const WeaponIconSlot &slot, float ratio) const {
  if (slot.cardBgSprite) {
    slot.cardBgSprite->Draw();
  }
  if (slot.cardFillSprite && ratio > 0.001f) {
    slot.cardFillSprite->Draw();
  }
  if (slot.iconSprite) {
    slot.iconSprite->Draw();
  }
  if (slot.buttonMarkSprite) {
    slot.buttonMarkSprite->Draw();
  }
}
