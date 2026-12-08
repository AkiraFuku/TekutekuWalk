#include "TutorialManager.h"
#include "GpuParticleManager.h"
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
void EnsureTutorialModelsRegistered() {
    static bool sRegistered = false;
    if (sRegistered) {
        return;
    }
    sRegistered = true;

    // カメラ(+X側)に向かって正面を向く垂直プレート (幅3.8m × 高さ1.9m、ローカル+X法線)
    // CameraRail は +X(16, 4, z) から 0 を見るため、左が -Z、右が +Z になるようUVを配置
    const float halfW = 1.9f;
    const float halfH = 0.95f;
    std::vector<Model::VertexData> verts = {
        // { pos, uv, normal }
        { { 0.0f,  halfH, -halfW, 1.0f }, { 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } }, // 左上
        { { 0.0f,  halfH,  halfW, 1.0f }, { 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } }, // 右上
        { { 0.0f, -halfH, -halfW, 1.0f }, { 0.0f, 1.0f }, { 1.0f, 0.0f, 0.0f } }, // 左下
        { { 0.0f, -halfH,  halfW, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 0.0f, 0.0f } }, // 右下
    };
    std::vector<uint32_t> inds = { 0, 1, 2,  2, 1, 3 };
    auto plateModel = Model::CreateFromMeshData(verts, inds, "resources/white.png");
    plateModel->SetEnableLighting(false);
    ModelManager::GetInstance()->RegisterModel("TutorialPlateQuad", std::move(plateModel));

    ModelManager::GetInstance()->CreateBoxModel("TutorialPoleBox");
}
} // namespace

void TutorialManager::Initialize(Camera* camera) {
    EnsureTutorialModelsRegistered();
    plates_.clear();
    hasRecordedStartDist_ = false;
    lastMeleeHitCount_ = 0;

    clearSE_ = Audio::GetInstance()->LoadAudio("resources/Audio/SE/Hit.mp3");

    // 条件達成時に進行を促す「CLEAR! 次へ進もう ▶▶」UIスプライト
    TextureManager::GetInstance()->LoadTexture("resources/Tutorial/go_next.png");
    goNextSprite_ = std::make_unique<Sprite>();
    goNextSprite_->Initialize("resources/Tutorial/go_next.png");
    goNextSprite_->SetAnchorPoint({ 0.5f, 0.5f });
    goNextSprite_->SetSize({ 320.0f, 92.0f });
    goNextSprite_->SetPosition({ static_cast<float>(WinApp::kClientWidth) - 210.0f, 230.0f });
    goNextSprite_->Update();
    goNextTimer_ = 0.0f;
    goNextAnimTimer_ = 0.0f;
    lastCompletedIndex_ = -1;
    hasGrantedDisposable_ = false;
    grantedDisposableAmmo_ = 0;

    struct PlateDef {
        StepType type;
        float zPos;
        const char* texPath;
    };

    const PlateDef defs[] = {
        { StepType::Move,        6.0f,  "resources/Tutorial/plate_move.png"   },
        { StepType::Jump,        22.0f, "resources/Tutorial/plate_jump.png"   },
        { StepType::Shoot,       40.0f, "resources/Tutorial/plate_shoot.png"  },
        { StepType::Dodge,            60.0f, "resources/Tutorial/plate_dodge.png"      },
        { StepType::LockOnMelee,      80.0f, "resources/Tutorial/plate_lockon.png"     },
        { StepType::DisposableWeapon, 98.0f, "resources/Tutorial/plate_disposable.png" },
    };

    for (const auto& d : defs) {
        TextureManager::GetInstance()->LoadTexture(d.texPath);

        TutorialPlate plate;
        plate.type = d.type;
        plate.worldPos = { -2.8f, 2.15f, d.zPos };
        plate.baseScale = { 1.0f, 1.0f, 1.0f };

        plate.plateObj = std::make_unique<Object3d>();
        plate.plateObj->Initialize();
        plate.plateObj->SetModel("TutorialPlateQuad");
        plate.plateObj->SetTexture(d.texPath);
        plate.plateObj->SetEnableLighting(false);
        plate.plateObj->SetModelColor({ 1.0f, 1.0f, 1.0f, 1.0f });
        plate.plateObj->SetTranslate(plate.worldPos);
        plate.plateObj->SetScale(plate.baseScale);
        plate.plateObj->SetCamera(camera);
        plate.plateObj->Update();

        plate.poleObj = std::make_unique<Object3d>();
        plate.poleObj->Initialize();
        plate.poleObj->SetModel("TutorialPoleBox");
        plate.poleObj->SetTexture("resources/white.png");
        plate.poleObj->SetEnableLighting(true);
        plate.poleObj->SetModelColor({ 0.35f, 0.38f, 0.44f, 1.0f });
        plate.poleObj->SetTranslate({ plate.worldPos.x - 0.12f, 0.9f, plate.worldPos.z });
        plate.poleObj->SetScale({ 0.16f, 2.4f, 0.16f });
        plate.poleObj->SetCamera(camera);
        plate.poleObj->Update();

        plates_.push_back(std::move(plate));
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
        return std::abs(dist - initialPlayerDist_) >= 2.5f;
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
                grantedDisposableAmmo_ = 20;
                player->AcquireDisposableWeapon(Player::DisposableWeaponType::MachineGun, grantedDisposableAmmo_);
                if (clearSE_ != 0) {
                    Audio::GetInstance()->PlayAudio(clearSE_, false, 0.8f, "SE");
                }
                GpuParticleManager::GetInstance()->Emit("PlayerDash", player->GetWorldPosition(), { 0.0f, 1.0f, 0.0f });
            }
        }

        // プレイヤーが該当セクション付近（または通過中）にいるときに達成判定を行う
        if (!p.isCompleted && player) {
            float playerZ = player->GetWorldPosition().z;
            bool inZone = (std::abs(playerZ - p.worldPos.z) <= 14.0f) || (p.type == StepType::Move);
            if (inZone && CheckStepCondition(p.type, player)) {
                p.isCompleted = true;
                p.clearAnimTimer = 0.0f;
                if (p.plateObj) {
                    p.plateObj->SetModelColor({ 0.45f, 1.0f, 0.55f, 1.0f });
                }
                if (p.poleObj) {
                    p.poleObj->SetModelColor({ 0.35f, 0.90f, 0.45f, 1.0f });
                }
                if (clearSE_ != 0) {
                    Audio::GetInstance()->PlayAudio(clearSE_, false, 0.9f, "SE");
                }
                GpuParticleManager::GetInstance()->Emit("PlayerDash", p.worldPos, { 1.0f, 0.5f, 0.0f });
                // 進行を促すUIを表示
                goNextTimer_ = 3.5f;
                goNextAnimTimer_ = 0.0f;
                lastCompletedIndex_ = static_cast<int>(i);
            }
        }

        if (p.isCompleted) {
            p.clearAnimTimer += dt;
            float pop = 1.0f + std::exp(-p.clearAnimTimer * 5.0f) * 0.22f;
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
    if (goNextTimer_ > 0.25f && player && lastCompletedIndex_ >= 0) {
        int nextIdx = lastCompletedIndex_ + 1;
        if (nextIdx < static_cast<int>(plates_.size())) {
            if (player->GetWorldPosition().z >= plates_[nextIdx].worldPos.z - 6.0f) {
                goNextTimer_ = 0.25f;
            }
        }
    }

    // 進行促進UIの右向きバウンド＆フェードアウト更新
    if (goNextTimer_ > 0.0f && goNextSprite_) {
        goNextTimer_ = (std::max)(0.0f, goNextTimer_ - dt);
        goNextAnimTimer_ += dt;
        float slideX = std::sin(goNextAnimTimer_ * 8.0f) * 14.0f;
        float alpha = std::clamp(goNextTimer_ / 0.5f, 0.0f, 1.0f);
        goNextSprite_->SetPosition({ static_cast<float>(WinApp::kClientWidth) - 210.0f + slideX, 230.0f });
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
