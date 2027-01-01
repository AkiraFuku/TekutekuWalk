#include "TutorialManager.h"
#include "GpuParticleManager.h"
#include "Input.h"
#include "JsonConfigHelper.h"
#include "Model.h"
#include "ModelManager.h"
#include "Player.h"
#include "TextureManager.h"
#include "WinApp.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace F9Engine;

namespace {

void EnsureTutorialModelsRegistered(float halfW, float halfH) {
    static bool sRegistered = false;
    if (sRegistered) {
        return;
    }
    sRegistered = true;

    // カメラ(+X側)に向かって正面を向く垂直プレート（ローカル+X法線）
    // CameraRail は +X(16, 4, z) から 0 を見るため、左が -Z、右が +Z になるようUVを配置
    std::vector<Model::VertexData> verts = {
        // { pos, uv, normal }
        { { 0.0f,  halfH, -halfW, 1.0f }, { 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } }, // 左上
        { { 0.0f,  halfH,  halfW, 1.0f }, { 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } }, // 右上
        { { 0.0f, -halfH, -halfW, 1.0f }, { 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f } }, // 左下
        { { 0.0f, -halfH,  halfW, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 0.0f, 0.0f } }, // 右下
    };
    std::vector<uint32_t> inds = { 0, 1, 2,  2, 1, 3 };
    auto plateModel = Model::CreateFromMeshData(verts, inds, "resources/textures/common/white.png");
    plateModel->SetEnableLighting(false);
    ModelManager::GetInstance()->RegisterModel("TutorialPlateQuad", std::move(plateModel));

    ModelManager::GetInstance()->CreateBoxModel("TutorialPoleBox");
}

TutorialManager::StepType ParseStepType(const std::string& typeStr) {
    if (typeStr == "Move") {
        return TutorialManager::StepType::Move;
    }
    if (typeStr == "Jump") {
        return TutorialManager::StepType::Jump;
    }
    if (typeStr == "Shoot") {
        return TutorialManager::StepType::Shoot;
    }
    if (typeStr == "Dodge") {
        return TutorialManager::StepType::Dodge;
    }
    if (typeStr == "LockOnMelee") {
        return TutorialManager::StepType::LockOnMelee;
    }
    if (typeStr == "DisposableWeapon") {
        return TutorialManager::StepType::DisposableWeapon;
    }
    return TutorialManager::StepType::Move;
}

void ReadVec2(const JsonManager::json& obj, const char* key, Vector2& out) {
    if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 2) {
        out.x = obj[key][0].get<float>();
        out.y = obj[key][1].get<float>();
    }
}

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

} // namespace

void TutorialManager::LoadConfig(const std::string& filePath) {
    // フォールバック用の既定プレート定義
    config_ = TutorialConfig{};
    config_.plates = {
        { StepType::Move,             6.0f,  "resources/ui/tutorial/plate_move_key.png",       "resources/ui/tutorial/plate_move_pad.png"       },
        { StepType::Jump,             22.0f, "resources/ui/tutorial/plate_jump_key.png",       "resources/ui/tutorial/plate_jump_pad.png"       },
        { StepType::Shoot,            40.0f, "resources/ui/tutorial/plate_shoot_key.png",      "resources/ui/tutorial/plate_shoot_pad.png"      },
        { StepType::Dodge,            60.0f, "resources/ui/tutorial/plate_dodge_key.png",      "resources/ui/tutorial/plate_dodge_pad.png"      },
        { StepType::LockOnMelee,      80.0f, "resources/ui/tutorial/plate_lockon_key.png",     "resources/ui/tutorial/plate_lockon_pad.png"     },
        { StepType::DisposableWeapon, 98.0f, "resources/ui/tutorial/plate_disposable_key.png", "resources/ui/tutorial/plate_disposable_pad.png" },
    };

    JsonConfigHelper::LoadConfig("TutorialConfig", filePath, "TutorialManager", [this](const JsonManager::json& root) {
        JsonConfigHelper::ReadSection(root, "plate", [this](const JsonManager::json& s) {
            JsonConfigHelper::ReadValue(s, "halfWidth", config_.plateHalfWidth);
            JsonConfigHelper::ReadValue(s, "halfHeight", config_.plateHalfHeight);
            JsonConfigHelper::ReadValue(s, "posX", config_.platePosX);
            JsonConfigHelper::ReadValue(s, "posY", config_.platePosY);
            ReadVec3(s, "baseScale", config_.plateBaseScale);
            JsonConfigHelper::ReadValue(s, "poleOffsetX", config_.poleOffsetX);
            JsonConfigHelper::ReadValue(s, "polePosY", config_.polePosY);
            ReadVec3(s, "poleScale", config_.poleScale);
            ReadVec4(s, "poleColor", config_.poleColor);
            ReadVec4(s, "clearPlateColor", config_.clearPlateColor);
            ReadVec4(s, "clearPoleColor", config_.clearPoleColor);
            JsonConfigHelper::ReadValue(s, "clearPopAmplitude", config_.clearPopAmplitude);
            JsonConfigHelper::ReadValue(s, "clearPopDecay", config_.clearPopDecay);
        });

        JsonConfigHelper::ReadSection(root, "rules", [this](const JsonManager::json& s) {
            JsonConfigHelper::ReadValue(s, "zoneHalfLength", config_.zoneHalfLength);
            JsonConfigHelper::ReadValue(s, "moveRequiredDistance", config_.moveRequiredDistance);
            JsonConfigHelper::ReadValue(s, "disposableAmmo", config_.disposableAmmo);
            JsonConfigHelper::ReadValue(s, "clearSE", config_.clearSEPath);
            JsonConfigHelper::ReadValue(s, "clearSEVolume", config_.clearSEVolume);
            JsonConfigHelper::ReadValue(s, "grantSEVolume", config_.grantSEVolume);
        });

        JsonConfigHelper::ReadSection(root, "goNextUI", [this](const JsonManager::json& s) {
            JsonConfigHelper::ReadValue(s, "texture", config_.goNextTexture);
            ReadVec2(s, "size", config_.goNextSize);
            JsonConfigHelper::ReadValue(s, "offsetFromRight", config_.goNextOffsetFromRight);
            JsonConfigHelper::ReadValue(s, "posY", config_.goNextPosY);
            JsonConfigHelper::ReadValue(s, "displayDuration", config_.goNextDisplayDuration);
            JsonConfigHelper::ReadValue(s, "fadeOutDuration", config_.goNextFadeOutDuration);
            JsonConfigHelper::ReadValue(s, "earlyFadeDuration", config_.goNextEarlyFadeDuration);
            JsonConfigHelper::ReadValue(s, "earlyFadeBeforeNextZ", config_.goNextEarlyFadeBeforeNextZ);
            JsonConfigHelper::ReadValue(s, "bounceSpeed", config_.goNextBounceSpeed);
            JsonConfigHelper::ReadValue(s, "bounceAmplitude", config_.goNextBounceAmplitude);
        });

        if (root.contains("plates") && root["plates"].is_array() && !root["plates"].empty()) {
            config_.plates.clear();
            for (const auto& item : root["plates"]) {
                PlateDefConfig def;
                if (item.contains("type") && item["type"].is_string()) {
                    def.type = ParseStepType(item["type"].get<std::string>());
                }
                JsonConfigHelper::ReadValue(item, "zPos", def.zPos);
                JsonConfigHelper::ReadValue(item, "keyTex", def.keyTexPath);
                JsonConfigHelper::ReadValue(item, "padTex", def.padTexPath);
                config_.plates.push_back(std::move(def));
            }
        }
    });
}

void TutorialManager::Initialize(Camera* camera) {
    LoadConfig("resources/config/tutorial.json");
    EnsureTutorialModelsRegistered(config_.plateHalfWidth, config_.plateHalfHeight);
    plates_.clear();
    hasRecordedStartDist_ = false;
    lastMeleeHitCount_ = 0;

    clearSE_ = Audio::GetInstance()->LoadAudio(config_.clearSEPath);

    // 条件達成時に進行を促す「CLEAR! 次へ進もう ▶▶」UIスプライト
    TextureManager::GetInstance()->LoadTexture(config_.goNextTexture);
    goNextSprite_ = std::make_unique<Sprite>();
    goNextSprite_->Initialize(config_.goNextTexture);
    goNextSprite_->SetAnchorPoint({ 0.5f, 0.5f });
    goNextSprite_->SetSize(config_.goNextSize);
    goNextSprite_->SetPosition({ static_cast<float>(WinApp::kClientWidth) - config_.goNextOffsetFromRight, config_.goNextPosY });
    goNextSprite_->Update();
    goNextTimer_ = 0.0f;
    goNextAnimTimer_ = 0.0f;
    lastCompletedIndex_ = -1;
    hasGrantedDisposable_ = false;
    grantedDisposableAmmo_ = 0;

    isUsingGamepad_ = Input::GetInstance()->IsUsingGamepad();

    for (const auto& d : config_.plates) {
        TextureManager::GetInstance()->LoadTexture(d.keyTexPath);
        TextureManager::GetInstance()->LoadTexture(d.padTexPath);

        TutorialPlate plate;
        plate.type = d.type;
        plate.keyTexPath = d.keyTexPath;
        plate.padTexPath = d.padTexPath;
        plate.worldPos = { config_.platePosX, config_.platePosY, d.zPos };
        plate.baseScale = config_.plateBaseScale;

        plate.plateObj = std::make_unique<Object3d>();
        plate.plateObj->Initialize();
        plate.plateObj->SetModel("TutorialPlateQuad");
        plate.plateObj->SetTexture(isUsingGamepad_ ? plate.padTexPath : plate.keyTexPath);
        plate.plateObj->SetEnableLighting(false);
        plate.plateObj->SetModelColor({ 1.0f, 1.0f, 1.0f, 1.0f });
        plate.plateObj->SetTranslate(plate.worldPos);
        plate.plateObj->SetScale(plate.baseScale);
        plate.plateObj->SetCamera(camera);
        plate.plateObj->Update();

        plate.poleObj = std::make_unique<Object3d>();
        plate.poleObj->Initialize();
        plate.poleObj->SetModel("TutorialPoleBox");
        plate.poleObj->SetTexture("resources/textures/common/white.png");
        plate.poleObj->SetEnableLighting(true);
        plate.poleObj->SetModelColor(config_.poleColor);
        plate.poleObj->SetTranslate({ plate.worldPos.x + config_.poleOffsetX, config_.polePosY, plate.worldPos.z });
        plate.poleObj->SetScale(config_.poleScale);
        plate.poleObj->SetCamera(camera);
        plate.poleObj->Update();

        plates_.push_back(std::move(plate));
    }
}

void TutorialManager::ApplyInputDeviceTextures(bool useGamepad) {
    for (auto& p : plates_) {
        if (p.plateObj) {
            const std::string& texPath = useGamepad ? p.padTexPath : p.keyTexPath;
            if (!texPath.empty()) {
                p.plateObj->SetTexture(texPath);
            }
        }
    }
}

bool TutorialManager::CheckStepCondition(StepType type, Player* player) {
    if (!player) {
        return false;
    }

    switch (type) {
    case StepType::Move: {
        float dist = player->GetCurrentDistance();
        if (!hasRecordedStartDist_) {
            initialPlayerDist_ = dist;
            hasRecordedStartDist_ = true;
        }
        return std::abs(dist - initialPlayerDist_) >= config_.moveRequiredDistance;
    }
    case StepType::Jump:
        return player->IsHovering() || !player->IsGround();
    case StepType::Shoot:
        return player->IsShootingStance();
    case StepType::Dodge:
        return player->IsDashStepActive() || player->IsDashing();
    case StepType::LockOnMelee: {
        int currentHits = player->GetMeleeHitCount();
        if (currentHits > lastMeleeHitCount_) {
            lastMeleeHitCount_ = currentHits;
            return true;
        }
        return false;
    }
    case StepType::DisposableWeapon:
        if (!hasGrantedDisposable_) {
            return false;
        }
        // 付与された後に撃って残弾が減った、または Q/Y で投棄したら達成
        return !player->HasDisposableWeapon() ||
               (player->GetDisposableWeaponAmmo() < grantedDisposableAmmo_);
    default:
        return false;
    }
}

void TutorialManager::Update(Player* player, Camera* camera, float dt) {
    // 入力デバイス（キーボード＆マウス / ゲームパッド）切り替えに応じて全看板テクスチャを更新
    const bool useGamepad = Input::GetInstance()->IsUsingGamepad();
    if (useGamepad != isUsingGamepad_) {
        isUsingGamepad_ = useGamepad;
        ApplyInputDeviceTextures(isUsingGamepad_);
    }

    if (player && !hasRecordedStartDist_) {
        initialPlayerDist_ = player->GetCurrentDistance();
        lastMeleeHitCount_ = player->GetMeleeHitCount();
        hasRecordedStartDist_ = true;
    }

    for (size_t i = 0; i < plates_.size(); ++i) {
        auto& p = plates_[i];
        // STEP 6 案内看板の前を過ぎたら使い捨て武器を自動付与
        if (p.type == StepType::DisposableWeapon && !hasGrantedDisposable_ && player) {
            if (player->GetWorldPosition().z >= p.worldPos.z) {
                hasGrantedDisposable_ = true;
                grantedDisposableAmmo_ = config_.disposableAmmo;
                player->AcquireDisposableWeapon(Player::DisposableWeaponType::MachineGun, grantedDisposableAmmo_);
                if (clearSE_ != 0) {
                    Audio::GetInstance()->PlayAudio(clearSE_, false, config_.grantSEVolume, "SE");
                }
                GpuParticleManager::GetInstance()->Emit("PlayerDash", player->GetWorldPosition(), { 0.0f, 1.0f, 0.0f });
            }
        }

        // プレイヤーが該当セクション付近（または通過中）にいるときに達成判定を行う
        if (!p.isCompleted && player) {
            float playerZ = player->GetWorldPosition().z;
            bool inZone = (std::abs(playerZ - p.worldPos.z) <= config_.zoneHalfLength) || (p.type == StepType::Move);
            if (inZone && CheckStepCondition(p.type, player)) {
                p.isCompleted = true;
                p.clearAnimTimer = 0.0f;
                if (p.plateObj) {
                    p.plateObj->SetModelColor(config_.clearPlateColor);
                }
                if (p.poleObj) {
                    p.poleObj->SetModelColor(config_.clearPoleColor);
                }
                if (clearSE_ != 0) {
                    Audio::GetInstance()->PlayAudio(clearSE_, false, config_.clearSEVolume, "SE");
                }
                GpuParticleManager::GetInstance()->Emit("PlayerDash", p.worldPos, { 1.0f, 0.5f, 0.0f });
                // 進行を促すUIを表示
                goNextTimer_ = config_.goNextDisplayDuration;
                goNextAnimTimer_ = 0.0f;
                lastCompletedIndex_ = static_cast<int>(i);
            }
        }

        if (p.isCompleted) {
            p.clearAnimTimer += dt;
            float pop = 1.0f + std::exp(-p.clearAnimTimer * config_.clearPopDecay) * config_.clearPopAmplitude;
            if (p.plateObj) {
                p.plateObj->SetScale({ p.baseScale.x * pop, p.baseScale.y * pop, p.baseScale.z });
            }
        }

        if (p.plateObj) {
            p.plateObj->SetCamera(camera);
            p.plateObj->Update();
        }
        if (p.poleObj) {
            p.poleObj->SetCamera(camera);
            p.poleObj->Update();
        }
    }

    // 次の看板に到達したら進行促進UIを素早くフェードアウトさせる
    if (goNextTimer_ > config_.goNextEarlyFadeDuration && player && lastCompletedIndex_ >= 0) {
        int nextIdx = lastCompletedIndex_ + 1;
        if (nextIdx < static_cast<int>(plates_.size())) {
            if (player->GetWorldPosition().z >= plates_[nextIdx].worldPos.z - config_.goNextEarlyFadeBeforeNextZ) {
                goNextTimer_ = config_.goNextEarlyFadeDuration;
            }
        }
    }

    // 進行促進UIの右向きバウンド＆フェードアウト更新
    if (goNextTimer_ > 0.0f && goNextSprite_) {
        goNextTimer_ = (std::max)(0.0f, goNextTimer_ - dt);
        goNextAnimTimer_ += dt;
        float slideX = std::sin(goNextAnimTimer_ * config_.goNextBounceSpeed) * config_.goNextBounceAmplitude;
        float fadeDuration = (std::max)(0.001f, config_.goNextFadeOutDuration);
        float alpha = std::clamp(goNextTimer_ / fadeDuration, 0.0f, 1.0f);
        goNextSprite_->SetPosition({ static_cast<float>(WinApp::kClientWidth) - config_.goNextOffsetFromRight + slideX, config_.goNextPosY });
        goNextSprite_->SetColor({ 1.0f, 1.0f, 1.0f, alpha });
        goNextSprite_->Update();
    }
}

void TutorialManager::Draw() {
    for (const auto& p : plates_) {
        if (p.poleObj) {
            p.poleObj->Draw();
        }
        if (p.plateObj) {
            p.plateObj->Draw();
        }
    }
}

void TutorialManager::DrawUI() {
    if (goNextTimer_ > 0.0f && goNextSprite_) {
        goNextSprite_->Draw();
    }
}

bool TutorialManager::IsAllCompleted() const {
    for (const auto& p : plates_) {
        if (!p.isCompleted) {
            return false;
        }
    }
    return !plates_.empty();
}

int TutorialManager::GetCompletedCount() const {
    int count = 0;
    for (const auto& p : plates_) {
        if (p.isCompleted) {
            count++;
        }
    }
    return count;
}
