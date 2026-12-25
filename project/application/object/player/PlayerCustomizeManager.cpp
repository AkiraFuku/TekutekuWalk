#include "PlayerCustomizeManager.h"
#include "JsonConfigHelper.h"
#include "JsonManager.h"
#include "ModelManager.h"
#include <algorithm>
#include <cmath>

using namespace F9Engine;

namespace {

void ReadVec3(const JsonManager::json& obj, const char* key, Vector3& out) {
    if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 3) {
        out.x = obj[key][0].get<float>();
        out.y = obj[key][1].get<float>();
        out.z = obj[key][2].get<float>();
    }
}

void ReadVec4(const JsonManager::json& obj, const char* key, Vector4& out) {
    if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 4) {
        out.x = obj[key][0].get<float>();
        out.y = obj[key][1].get<float>();
        out.z = obj[key][2].get<float>();
        out.w = obj[key][3].get<float>();
    }
}

bool TryParseWeaponType(const std::string& typeStr, MainWeaponType& out) {
    if (typeStr == "AssaultRifle") { out = MainWeaponType::AssaultRifle; return true; }
    if (typeStr == "HeavyMachineGun") { out = MainWeaponType::HeavyMachineGun; return true; }
    if (typeStr == "Shotgun") { out = MainWeaponType::Shotgun; return true; }
    if (typeStr == "PrecisionRifle") { out = MainWeaponType::PrecisionRifle; return true; }
    return false;
}

bool TryParseLegType(const std::string& typeStr, LegPartType& out) {
    if (typeStr == "StandardLeg") { out = LegPartType::StandardLeg; return true; }
    if (typeStr == "LightweightLeg") { out = LegPartType::LightweightLeg; return true; }
    if (typeStr == "HoverHeavyLeg") { out = LegPartType::HoverHeavyLeg; return true; }
    return false;
}

} // namespace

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
        stdLeg.useCustomModel = false; // 初期装備は元の足をそのまま使用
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

    LoadSpecs();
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

bool PlayerCustomizeManager::LoadSpecs(const std::string& path) {
    return JsonConfigHelper::LoadConfig(
        "PlayerCustomizeSpecs", path, "PlayerCustomizeManager",
        [this](const JsonManager::json& root) {
            if (root.contains("weapons") && root["weapons"].is_array()) {
                for (const auto& item : root["weapons"]) {
                    if (!item.contains("type") || !item["type"].is_string()) {
                        continue;
                    }
                    MainWeaponType wType = MainWeaponType::AssaultRifle;
                    if (!TryParseWeaponType(item["type"].get<std::string>(), wType)) {
                        continue;
                    }
                    int idx = static_cast<int>(wType);
                    if (idx < 0 || idx >= static_cast<int>(weaponSpecs_.size())) {
                        continue;
                    }
                    MainWeaponSpec& spec = weaponSpecs_[idx];
                    JsonConfigHelper::ReadValue(item, "name", spec.name);
                    JsonConfigHelper::ReadValue(item, "description", spec.description);
                    JsonConfigHelper::ReadValue(item, "modelName", spec.modelName);
                    JsonConfigHelper::ReadValue(item, "texturePath", spec.texturePath);
                    ReadVec4(item, "color", spec.color);
                    ReadVec3(item, "scale", spec.scale);
                    ReadVec3(item, "handOffsetIdle", spec.handOffsetIdle);
                    ReadVec3(item, "handOffsetShooting", spec.handOffsetShooting);
                    JsonConfigHelper::ReadValue(item, "fireInterval", spec.fireInterval);
                    JsonConfigHelper::ReadValue(item, "bulletSpeed", spec.bulletSpeed);
                    JsonConfigHelper::ReadValue(item, "pelletCount", spec.pelletCount);
                    JsonConfigHelper::ReadValue(item, "spreadAngleRad", spec.spreadAngleRad);
                    JsonConfigHelper::ReadValue(item, "heatPerShot", spec.heatPerShot);
                    JsonConfigHelper::ReadValue(item, "heatCoolRate", spec.heatCoolRate);
                }
            }

            if (root.contains("legs") && root["legs"].is_array()) {
                for (const auto& item : root["legs"]) {
                    if (!item.contains("type") || !item["type"].is_string()) {
                        continue;
                    }
                    LegPartType lType = LegPartType::StandardLeg;
                    if (!TryParseLegType(item["type"].get<std::string>(), lType)) {
                        continue;
                    }
                    int idx = static_cast<int>(lType);
                    if (idx < 0 || idx >= static_cast<int>(legSpecs_.size())) {
                        continue;
                    }
                    LegPartSpec& spec = legSpecs_[idx];
                    JsonConfigHelper::ReadValue(item, "name", spec.name);
                    JsonConfigHelper::ReadValue(item, "description", spec.description);
                    JsonConfigHelper::ReadValue(item, "modelName", spec.modelName);
                    JsonConfigHelper::ReadValue(item, "texturePath", spec.texturePath);
                    JsonConfigHelper::ReadValue(item, "useCustomModel", spec.useCustomModel);
                    ReadVec4(item, "color", spec.color);
                    ReadVec3(item, "scale", spec.scale);
                    ReadVec3(item, "footOffset", spec.footOffset);
                    JsonConfigHelper::ReadValue(item, "walkSpeedMult", spec.walkSpeedMult);
                    JsonConfigHelper::ReadValue(item, "dashSpeedMult", spec.dashSpeedMult);
                    JsonConfigHelper::ReadValue(item, "jumpMult", spec.jumpMult);
                    JsonConfigHelper::ReadValue(item, "extraAirJumps", spec.extraAirJumps);
                    JsonConfigHelper::ReadValue(item, "hoverDurationMult", spec.hoverDurationMult);
                    JsonConfigHelper::ReadValue(item, "hoverAscendMult", spec.hoverAscendMult);
                    JsonConfigHelper::ReadValue(item, "wallKickMult", spec.wallKickMult);
                }
            }
        });
}

// --- PlayerEquipmentVisual ---
void PlayerEquipmentVisual::Initialize(Camera* camera) {
    ModelManager::GetInstance()->CreateBoxModel("PlayerMachineGunBox");
    ModelManager::GetInstance()->CreateBoxModel("PlayerLegArmorBox");

    rightWeaponObj_ = std::make_unique<Object3d>();
    rightWeaponObj_->Initialize();
    rightWeaponObj_->SetEnableLighting(true);
    rightWeaponObj_->SetCamera(camera);

    rightFootObj_ = std::make_unique<Object3d>();
    rightFootObj_->Initialize();
    rightFootObj_->SetEnableLighting(true);
    rightFootObj_->SetCamera(camera);

    leftFootObj_ = std::make_unique<Object3d>();
    leftFootObj_->Initialize();
    leftFootObj_->SetEnableLighting(true);
    leftFootObj_->SetCamera(camera);

    RefreshFromManager();
}

void PlayerEquipmentVisual::RefreshFromManager() {
    auto* mgr = PlayerCustomizeManager::GetInstance();
    const auto& wSpec = mgr->GetCurrentMainWeapon();
    if (rightWeaponObj_) {
        rightWeaponObj_->SetModel(wSpec.modelName);
        rightWeaponObj_->SetTexture(wSpec.texturePath);
        rightWeaponObj_->SetModelColor(wSpec.color);
        rightWeaponObj_->SetScale(wSpec.scale);
    }

    const auto& legSpec = mgr->GetCurrentLegPart();
    showCustomLegs_ = legSpec.useCustomModel;
    if (rightFootObj_) {
        rightFootObj_->SetModel(legSpec.modelName);
        rightFootObj_->SetTexture(legSpec.texturePath);
        rightFootObj_->SetModelColor(legSpec.color);
        rightFootObj_->SetScale(legSpec.scale);
    }
    if (leftFootObj_) {
        leftFootObj_->SetModel(legSpec.modelName);
        leftFootObj_->SetTexture(legSpec.texturePath);
        leftFootObj_->SetModelColor(legSpec.color);
        leftFootObj_->SetScale(legSpec.scale);
    }
}

void PlayerEquipmentVisual::Update(Object3d* playerObj, Camera* camera) {
    if (!playerObj) {
        return;
    }

    // 置き換え対象サブパーツのスケール制御（右手武器は常時置き換え、足はカスタム時のみ置き換え）
    playerObj->SetSubPartScale("RightHand", { 0.0f, 0.0f, 0.0f });
    if (showCustomLegs_) {
        playerObj->SetSubPartScale("RightFoot", { 0.0f, 0.0f, 0.0f });
        playerObj->SetSubPartScale("LeftFoot", { 0.0f, 0.0f, 0.0f });
    } else {
        playerObj->SetSubPartScale("RightFoot", { 1.0f, 1.0f, 1.0f });
        playerObj->SetSubPartScale("LeftFoot", { 1.0f, 1.0f, 1.0f });
    }

    auto* mgr = PlayerCustomizeManager::GetInstance();
    const auto& wSpec = mgr->GetCurrentMainWeapon();
    const auto& legSpec = mgr->GetCurrentLegPart();

    const Vector3 rot = playerObj->GetRotate();
    const Vector3 pScale = playerObj->GetScale();
    const float yaw = rot.y;
    const Vector3 forward = { std::sin(yaw), 0.0f, std::cos(yaw) };
    const Vector3 rightVec = { std::cos(yaw), 0.0f, -std::sin(yaw) };
    auto rotateLocal = [&](const Vector3& local) -> Vector3 {
        return rightVec * local.x + Vector3{ 0.0f, local.y, 0.0f } + forward * local.z;
    };
    auto scaleVec = [&](const Vector3& v) -> Vector3 {
        return { v.x * pScale.x, v.y * pScale.y, v.z * pScale.z };
    };

    if (rightWeaponObj_) {
        rightWeaponObj_->SetCamera(camera);
        Vector3 handPos = playerObj->GetSubPartWorldPosition("RightHand");
        rightWeaponObj_->SetScale(scaleVec(wSpec.scale));
        rightWeaponObj_->SetTranslate(handPos + rotateLocal(scaleVec(wSpec.handOffsetIdle)));
        rightWeaponObj_->SetRotate({ rot.x, yaw, rot.z });
        rightWeaponObj_->Update();
    }

    if (showCustomLegs_) {
        if (rightFootObj_) {
            rightFootObj_->SetCamera(camera);
            Vector3 rPos = playerObj->GetSubPartWorldPosition("RightFoot");
            rightFootObj_->SetScale(scaleVec(legSpec.scale));
            rightFootObj_->SetTranslate(rPos + rotateLocal(scaleVec(legSpec.footOffset)));
            rightFootObj_->SetRotate({ rot.x, yaw, rot.z });
            rightFootObj_->Update();
        }
        if (leftFootObj_) {
            leftFootObj_->SetCamera(camera);
            Vector3 lPos = playerObj->GetSubPartWorldPosition("LeftFoot");
            leftFootObj_->SetScale(scaleVec(legSpec.scale));
            leftFootObj_->SetTranslate(lPos + rotateLocal(scaleVec(legSpec.footOffset)));
            leftFootObj_->SetRotate({ rot.x, yaw, rot.z });
            leftFootObj_->Update();
        }
    }
}

void PlayerEquipmentVisual::Draw() {
    if (rightWeaponObj_) {
        rightWeaponObj_->Draw();
    }
    if (showCustomLegs_) {
        if (rightFootObj_) {
            rightFootObj_->Draw();
        }
        if (leftFootObj_) {
            leftFootObj_->Draw();
        }
    }
}
