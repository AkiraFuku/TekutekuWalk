#include "PlayerCustomizeManager.h"
#include "JsonManager.h"
#include <algorithm>

using namespace F9Engine;

PlayerCustomizeManager* PlayerCustomizeManager::GetInstance() {
    static PlayerCustomizeManager instance;
    instance.EnsureInitialized();
    return &instance;
}

PlayerCustomizeManager::PlayerCustomizeManager() = default;

void PlayerCustomizeManager::EnsureInitialized() {
    if (!isInitialized_) {
        Initialize();
    }
}

void PlayerCustomizeManager::Initialize() {
    if (isInitialized_) {
        return;
    }
    isInitialized_ = true;

    weaponSpecs_.clear();
    {
        MainWeaponSpec assault{};
        assault.type = MainWeaponType::AssaultRifle;
        assault.name = "アサルトライフル";
        assault.description = "扱いやすい標準的な連射ライフル";
        assault.color = { 0.25f, 0.28f, 0.32f, 1.0f };
        assault.scale = { 0.26f, 0.26f, 0.56f };
        assault.handOffsetIdle = { 0.0f, 0.0f, 0.08f };
        assault.handOffsetShooting = { 0.0f, 0.02f, 0.14f };
        assault.fireInterval = 0.09f;
        assault.bulletSpeed = 0.72f;
        assault.pelletCount = 1;
        assault.spreadAngleRad = 0.025f;
        assault.heatPerShot = 0.08f;
        assault.heatCoolRate = 0.35f;
        weaponSpecs_.push_back(assault);
    }
    {
        MainWeaponSpec hmg{};
        hmg.type = MainWeaponType::HeavyMachineGun;
        hmg.name = "ヘビィマシンガン";
        hmg.description = "圧倒的な連射速度を誇る重機関砲";
        hmg.color = { 0.18f, 0.22f, 0.28f, 1.0f };
        hmg.scale = { 0.30f, 0.30f, 0.66f };
        hmg.handOffsetIdle = { 0.0f, 0.0f, 0.10f };
        hmg.handOffsetShooting = { 0.0f, 0.02f, 0.18f };
        hmg.fireInterval = 0.055f;
        hmg.bulletSpeed = 0.68f;
        hmg.pelletCount = 1;
        hmg.spreadAngleRad = 0.048f;
        hmg.heatPerShot = 0.06f;
        hmg.heatCoolRate = 0.32f;
        weaponSpecs_.push_back(hmg);
    }
    {
        MainWeaponSpec shotgun{};
        shotgun.type = MainWeaponType::Shotgun;
        shotgun.name = "スキャッターショット";
        shotgun.description = "5発の散弾を同時に放つ近距離制圧兵器";
        shotgun.color = { 0.72f, 0.24f, 0.18f, 1.0f };
        shotgun.scale = { 0.32f, 0.32f, 0.48f };
        shotgun.handOffsetIdle = { 0.0f, 0.0f, 0.06f };
        shotgun.handOffsetShooting = { 0.0f, 0.02f, 0.12f };
        shotgun.fireInterval = 0.32f;
        shotgun.bulletSpeed = 0.62f;
        shotgun.pelletCount = 5;
        shotgun.spreadAngleRad = 0.18f;
        shotgun.heatPerShot = 0.22f;
        shotgun.heatCoolRate = 0.42f;
        weaponSpecs_.push_back(shotgun);
    }
    {
        MainWeaponSpec precision{};
        precision.type = MainWeaponType::PrecisionRifle;
        precision.name = "プレシジョンライフル";
        precision.description = "超高速・低拡散の精密狙撃ライフル";
        precision.color = { 0.22f, 0.48f, 0.78f, 1.0f };
        precision.scale = { 0.22f, 0.22f, 0.76f };
        precision.handOffsetIdle = { 0.0f, 0.0f, 0.12f };
        precision.handOffsetShooting = { 0.0f, 0.02f, 0.20f };
        precision.fireInterval = 0.25f;
        precision.bulletSpeed = 1.10f;
        precision.pelletCount = 1;
        precision.spreadAngleRad = 0.004f;
        precision.heatPerShot = 0.16f;
        precision.heatCoolRate = 0.40f;
        weaponSpecs_.push_back(precision);
    }

    legSpecs_.clear();
    {
        LegPartSpec stdLeg{};
        stdLeg.type = LegPartType::StandardLeg;
        stdLeg.name = "スタンダードレッグ";
        stdLeg.description = "バランスに優れた標準脚部ユニット";
        stdLeg.color = { 0.28f, 0.32f, 0.38f, 1.0f };
        stdLeg.scale = { 0.24f, 0.22f, 0.32f };
        stdLeg.footOffset = { 0.0f, -0.02f, 0.02f };
        stdLeg.walkSpeedMult = 1.0f;
        stdLeg.dashSpeedMult = 1.0f;
        stdLeg.jumpMult = 1.0f;
        stdLeg.extraAirJumps = 0;
        stdLeg.hoverDurationMult = 1.0f;
        stdLeg.hoverAscendMult = 1.0f;
        stdLeg.wallKickMult = 1.0f;
        legSpecs_.push_back(stdLeg);
    }
    {
        LegPartSpec lightLeg{};
        lightLeg.type = LegPartType::LightweightLeg;
        lightLeg.name = "ライトウェイトレッグ";
        lightLeg.description = "移動・壁けり高速化＆2段ジャンプ可能";
        lightLeg.color = { 0.20f, 0.68f, 0.85f, 1.0f };
        lightLeg.scale = { 0.21f, 0.20f, 0.30f };
        lightLeg.footOffset = { 0.0f, -0.01f, 0.03f };
        lightLeg.walkSpeedMult = 1.22f;
        lightLeg.dashSpeedMult = 1.25f;
        lightLeg.jumpMult = 1.08f;
        lightLeg.extraAirJumps = 1;
        lightLeg.hoverDurationMult = 0.85f;
        lightLeg.hoverAscendMult = 1.0f;
        lightLeg.wallKickMult = 1.22f;
        legSpecs_.push_back(lightLeg);
    }
    {
        LegPartSpec hoverLeg{};
        hoverLeg.type = LegPartType::HoverHeavyLeg;
        hoverLeg.name = "ホバーヘビィレッグ";
        hoverLeg.description = "ホバー持続時間と上昇力を大幅強化";
        hoverLeg.color = { 0.82f, 0.54f, 0.18f, 1.0f };
        hoverLeg.scale = { 0.30f, 0.25f, 0.40f };
        hoverLeg.footOffset = { 0.0f, -0.03f, 0.0f };
        hoverLeg.walkSpeedMult = 0.90f;
        hoverLeg.dashSpeedMult = 0.92f;
        hoverLeg.jumpMult = 0.95f;
        hoverLeg.extraAirJumps = 0;
        hoverLeg.hoverDurationMult = 1.75f;
        hoverLeg.hoverAscendMult = 1.35f;
        hoverLeg.wallKickMult = 0.92f;
        legSpecs_.push_back(hoverLeg);
    }

    Load();
}

void PlayerCustomizeManager::SetMainWeapon(MainWeaponType type) {
    int idx = static_cast<int>(type);
    if (idx >= 0 && idx < static_cast<int>(weaponSpecs_.size())) {
        currentMainWeapon_ = type;
    }
}

void PlayerCustomizeManager::SetLegPart(LegPartType type) {
    int idx = static_cast<int>(type);
    if (idx >= 0 && idx < static_cast<int>(legSpecs_.size())) {
        currentLegPart_ = type;
    }
}

const MainWeaponSpec& PlayerCustomizeManager::GetCurrentMainWeapon() const {
    return GetMainWeaponSpec(currentMainWeapon_);
}

const LegPartSpec& PlayerCustomizeManager::GetCurrentLegPart() const {
    return GetLegPartSpec(currentLegPart_);
}

const MainWeaponSpec& PlayerCustomizeManager::GetMainWeaponSpec(MainWeaponType type) const {
    int idx = std::clamp(static_cast<int>(type), 0, static_cast<int>(weaponSpecs_.size()) - 1);
    return weaponSpecs_[idx];
}

const LegPartSpec& PlayerCustomizeManager::GetLegPartSpec(LegPartType type) const {
    int idx = std::clamp(static_cast<int>(type), 0, static_cast<int>(legSpecs_.size()) - 1);
    return legSpecs_[idx];
}

bool PlayerCustomizeManager::Save(const std::string& path) {
    JsonManager::json root;
    root["mainWeapon"] = static_cast<int>(currentMainWeapon_);
    root["legPart"] = static_cast<int>(currentLegPart_);
    return JsonManager::GetInstance()->Save(path, root);
}

bool PlayerCustomizeManager::Load(const std::string& path) {
    bool ok = false;
    auto root = JsonManager::GetInstance()->LoadDirect(path, &ok);
    if (!ok) {
        return false;
    }
    if (root.contains("mainWeapon") && root["mainWeapon"].is_number_integer()) {
        SetMainWeapon(static_cast<MainWeaponType>(root["mainWeapon"].get<int>()));
    }
    if (root.contains("legPart") && root["legPart"].is_number_integer()) {
        SetLegPart(static_cast<LegPartType>(root["legPart"].get<int>()));
    }
    return true;
}
