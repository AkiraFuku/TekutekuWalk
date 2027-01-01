#include "CannonEnemy.h"
#include "GameScene.h"
#include "JsonManager.h"
#include "MathFunction.h"
#include "ModelManager.h"
#include "Player.h"
#include "PlayerDisposableWeapon.h"
#include "PrimitiveDrawer.h"
#include "Projectile.h"
#include "RailMover.h"
#include "RailPath.h"
#include "TestRobot.h"
#include <algorithm>
#include <cmath>
#include <cfloat>

using namespace F9Engine;

namespace {
constexpr const char* kCannonTurretBoxModel = "CannonTurretBox";

Vector3 GetHorizontalForwardDir(const Enemy* enemy) {
    if (!enemy || !enemy->GetRailMover()) {
        return { 0.0f, 0.0f, 1.0f };
    }
    Vector3 railDir = enemy->GetRailMover()->GetCurrentDirection();
    Vector3 horizDir = { railDir.x, 0.0f, railDir.z };
    Vector3 forwardDir = (Length(horizDir) > 0.001f)
                             ? Normalize(horizDir)
                             : Vector3{ 0.0f, 0.0f, 1.0f };
    if (enemy->GetMoveDirection() < 0.0f) {
        forwardDir = Multiply(-1.0f, forwardDir);
    }
    return forwardDir;
}
} // namespace

void CannonEnemy::LoadGlobalConfig(const std::string& filePath) {
    auto jsonMgr = JsonManager::GetInstance();
    if (!jsonMgr->Load("EnemyTypesConfig", filePath)) {
        return;
    }
    const auto& root = jsonMgr->Get("EnemyTypesConfig");
    if (!root.contains("cannon")) {
        return;
    }

    const auto& j = root["cannon"];
    sConfig.texture = j.value("texture", sConfig.texture);
    sConfig.patrolSpeed = j.value("patrolSpeed", sConfig.patrolSpeed);
    sConfig.ledgeCheckForward = j.value("ledgeCheckForward", sConfig.ledgeCheckForward);
    sConfig.ledgeDropThreshold = j.value("ledgeDropThreshold", sConfig.ledgeDropThreshold);
    sConfig.detectRadius = j.value("detectRadius", sConfig.detectRadius);
    sConfig.telegraphDuration = j.value("telegraphDuration", sConfig.telegraphDuration);
    sConfig.recoilDuration = j.value("recoilDuration", sConfig.recoilDuration);
    sConfig.fireCooldown = j.value("fireCooldown", sConfig.fireCooldown);
    sConfig.initialCooldown = j.value("initialCooldown", sConfig.initialCooldown);
    sConfig.ledgeTurnCooldown = j.value("ledgeTurnCooldown", sConfig.ledgeTurnCooldown);
    sConfig.bulletSpeed = j.value("bulletSpeed", sConfig.bulletSpeed);
    sConfig.muzzleOffset = j.value("muzzleOffset", sConfig.muzzleOffset);
    sConfig.muzzleHeightOffset = j.value("muzzleHeightOffset", sConfig.muzzleHeightOffset);
    sConfig.bulletRadius = j.value("bulletRadius", sConfig.bulletRadius);
    sConfig.bulletLifeTimer = j.value("bulletLifeTimer", sConfig.bulletLifeTimer);
    sConfig.shakePosAmplitude = j.value("shakePosAmplitude", sConfig.shakePosAmplitude);
    sConfig.shakeFrequency = j.value("shakeFrequency", sConfig.shakeFrequency);
    sConfig.dropAmmo = j.value("dropAmmo", sConfig.dropAmmo);
}

void CannonEnemy::SaveGlobalConfig(const std::string& filePath) {
    auto jsonMgr = JsonManager::GetInstance();
    nlohmann::json root;
    if (jsonMgr->Load("EnemyTypesConfig", filePath)) {
        root = jsonMgr->Get("EnemyTypesConfig");
    }

    root["cannon"] = {
        {"texture", sConfig.texture},
        {"patrolSpeed", sConfig.patrolSpeed},
        {"ledgeCheckForward", sConfig.ledgeCheckForward},
        {"ledgeDropThreshold", sConfig.ledgeDropThreshold},
        {"detectRadius", sConfig.detectRadius},
        {"telegraphDuration", sConfig.telegraphDuration},
        {"recoilDuration", sConfig.recoilDuration},
        {"fireCooldown", sConfig.fireCooldown},
        {"initialCooldown", sConfig.initialCooldown},
        {"ledgeTurnCooldown", sConfig.ledgeTurnCooldown},
        {"bulletSpeed", sConfig.bulletSpeed},
        {"muzzleOffset", sConfig.muzzleOffset},
        {"muzzleHeightOffset", sConfig.muzzleHeightOffset},
        {"bulletRadius", sConfig.bulletRadius},
        {"bulletLifeTimer", sConfig.bulletLifeTimer},
        {"shakePosAmplitude", sConfig.shakePosAmplitude},
        {"shakeFrequency", sConfig.shakeFrequency},
        {"dropAmmo", sConfig.dropAmmo}
    };

    jsonMgr->Save(filePath, root);
}

CannonEnemy::CannonEnemy() = default;
CannonEnemy::~CannonEnemy() = default;

void CannonEnemy::Initialize() {
    static bool s_loaded = false;
    if (!s_loaded) {
        LoadGlobalConfig();
        s_loaded = true;
    }

    Enemy::Initialize();

    SetTexture(sConfig.texture);
    SetMoveSpeed(sConfig.patrolSpeed);
    ChangeBehavior(std::make_unique<EnemyBehaviorCannon>());
    SetRobot(std::make_unique<TestRobot>());

    InitializeTurretParts();
}

void CannonEnemy::InitializeTurretParts() {
    auto* modelMgr = ModelManager::GetInstance();
    modelMgr->CreateBoxModel(kCannonTurretBoxModel);

    auto createPart = [this](const Vector3& scale, const Vector4& color) {
        auto part = std::make_unique<Object3d>();
        part->Initialize();
        part->SetModel(kCannonTurretBoxModel);
        part->SetTexture("resources/textures/common/white.png");
        part->SetEnableLighting(true);
        part->SetScale(scale);
        part->SetModelColor(color);
        if (Camera* cam = GetCamera()) {
            part->SetCamera(cam);
        }
        return part;
    };

    // 樽の上に乗る台座（ガンメタル）
    turretMount_ = createPart({ 0.56f, 0.24f, 0.56f }, { 0.26f, 0.28f, 0.32f, 1.0f });
    // 前方に突き出す砲身（ダークメタル）
    turretBarrel_ = createPart({ 0.26f, 0.26f, 0.72f }, { 0.16f, 0.18f, 0.22f, 1.0f });
    // 砲口リング（通常は濃い鉄色、予兆時にオレンジ〜赤に発光）
    turretMuzzle_ = createPart({ 0.34f, 0.34f, 0.14f }, { 0.18f, 0.18f, 0.22f, 1.0f });
}

void CannonEnemy::Update() {
    Enemy::Update();

    if (!IsKnockback() && !IsDead()) {
        if (auto* cannonBehavior = dynamic_cast<EnemyBehaviorCannon*>(GetBehavior())) {
            if (auto* obj = GetObject3d()) {
                const Vector3& baseScale = GetConfig().transform.scale;
                const Vector3& scaleFactor = cannonBehavior->GetVisualScaleFactor();
                obj->SetScale({
                    baseScale.x * scaleFactor.x,
                    baseScale.y * scaleFactor.y,
                    baseScale.z * scaleFactor.z
                });
                obj->SetTranslate(Add(obj->GetTranslate(), cannonBehavior->GetVisualPosOffset()));
                Enemy::UpdateMatrix();
            }
        }
    }

    UpdateTurretParts();
}

void CannonEnemy::UpdateMatrix() {
    Enemy::UpdateMatrix();
    UpdateTurretParts();
}

void CannonEnemy::UpdateTurretParts() {
    if (IsDeathFinished()) {
        return;
    }

    Camera* cam = GetCamera();
    Vector3 basePos = GetWorldPosition();
    Vector3 forwardDir = GetHorizontalForwardDir(this);
    float yaw = std::atan2(forwardDir.x, forwardDir.z);

    float barrelRecoil = 0.0f;
    Vector4 muzzleColor = { 0.18f, 0.18f, 0.22f, 1.0f };
    if (!IsKnockback() && !IsDead()) {
        if (auto* cannonBehavior = dynamic_cast<EnemyBehaviorCannon*>(GetBehavior())) {
            barrelRecoil = cannonBehavior->GetBarrelRecoilOffset();
            muzzleColor = cannonBehavior->GetMuzzleColor();
        }
    }

    const float mountY = 0.50f;
    const float barrelY = sConfig.muzzleHeightOffset;

    if (turretMount_) {
        if (cam) turretMount_->SetCamera(cam);
        turretMount_->SetTranslate({ basePos.x, basePos.y + mountY, basePos.z });
        turretMount_->SetRotate({ 0.0f, yaw, 0.0f });
        turretMount_->Update();
    }

    if (turretBarrel_) {
        if (cam) turretBarrel_->SetCamera(cam);
        Vector3 barrelPos = Add({ basePos.x, basePos.y + barrelY, basePos.z },
                                Multiply(0.42f - barrelRecoil, forwardDir));
        turretBarrel_->SetTranslate(barrelPos);
        turretBarrel_->SetRotate({ 0.0f, yaw, 0.0f });
        turretBarrel_->Update();
    }

    if (turretMuzzle_) {
        if (cam) turretMuzzle_->SetCamera(cam);
        Vector3 muzzlePos = Add({ basePos.x, basePos.y + barrelY, basePos.z },
                                Multiply(0.76f - barrelRecoil, forwardDir));
        turretMuzzle_->SetTranslate(muzzlePos);
        turretMuzzle_->SetRotate({ 0.0f, yaw, 0.0f });
        turretMuzzle_->SetModelColor(muzzleColor);
        turretMuzzle_->Update();
    }
}

void CannonEnemy::Draw() {
    Enemy::Draw();

    if (IsDeathFinished()) {
        return;
    }

    if (turretMount_) {
        turretMount_->Draw();
    }
    if (turretBarrel_) {
        turretBarrel_->Draw();
    }
    if (turretMuzzle_) {
        turretMuzzle_->Draw();
    }
}

bool CannonEnemy::GetWeaponDropInfo(PlayerDisposableWeaponType& outType, int& outAmmo) const {
    outType = PlayerDisposableWeaponType::RocketPunchMissile;
    outAmmo = sConfig.dropAmmo;
    return true;
}

// =========================================================================
// EnemyBehaviorCannon
// =========================================================================

void EnemyBehaviorCannon::Initialize(Enemy* enemy) {
    phase_ = CannonPhase::Patrol;
    phaseTimer_ = 0.0f;
    cooldownTimer_ = CannonEnemy::GetGlobalConfig().initialCooldown;
    ledgeTurnCooldown_ = 0.0f;
    shakeTime_ = 0.0f;
    visualPosOffset_ = { 0.0f, 0.0f, 0.0f };
    visualScaleFactor_ = { 1.0f, 1.0f, 1.0f };
    barrelRecoilOffset_ = 0.0f;
    muzzleColor_ = { 0.18f, 0.18f, 0.22f, 1.0f };

    if (enemy) {
        enemy->SetMoveSpeed(CannonEnemy::GetGlobalConfig().patrolSpeed);
    }
}

void EnemyBehaviorCannon::FaceToPlayer(Enemy* enemy, Player* player) {
    if (!enemy || !player) {
        return;
    }
    float enemyDist = enemy->GetCurrentDistance();
    float playerDist = player->GetCurrentDistance();
    if (playerDist > enemyDist + 0.05f) {
        enemy->SetMoveDirection(1.0f);
    } else if (playerDist < enemyDist - 0.05f) {
        enemy->SetMoveDirection(-1.0f);
    }
}

bool EnemyBehaviorCannon::IsLedgeAhead(Enemy* enemy) const {
    if (!enemy || !enemy->IsGround() || !enemy->GetScene()) {
        return false;
    }

    // 非ループのレール端に近い場合も反転対象にする
    if (const RailMover* mover = enemy->GetRailMover()) {
        if (const RailPath* path = mover->GetRailPath()) {
            if (!path->IsLoop()) {
                float prog = mover->GetProgress();
                float maxT = path->GetMaxT();
                if (enemy->GetMoveDirection() < 0.0f && prog <= 0.01f) {
                    return true;
                }
                if (enemy->GetMoveDirection() > 0.0f && maxT > 0.0f && prog >= maxT - 0.01f) {
                    return true;
                }
            }
        }
    }

    const auto& triangles = enemy->GetScene()->GetTriangle();
    if (triangles.empty()) {
        return false;
    }

    const auto& cfg = CannonEnemy::GetGlobalConfig();
    Vector3 forwardDir = GetHorizontalForwardDir(enemy);
    Vector3 pos = enemy->GetWorldPosition();

    // 進行方向の少し前方の上空から下向きレイを飛ばして床の有無・段差深さを判定
    Vector3 probeOrigin = Add(pos, Multiply(cfg.ledgeCheckForward, forwardDir));
    probeOrigin.y += 0.5f;

    float rayLen = cfg.ledgeDropThreshold + 1.5f;
    Ray ledgeRay;
    ledgeRay.origin = probeOrigin;
    ledgeRay.diff = { 0.0f, -rayLen, 0.0f };

    bool hitFloor = false;
    float highestFloorY = -FLT_MAX;

    for (const auto& tri : triangles) {
        Vector3 tmpHit = {};
        float dist = 0.0f;
        RayTriangleCollisionResult result;
        if (CheckRayTriangle(ledgeRay, tri, &dist, &tmpHit, &result)) {
            if (result == RayTriangleCollisionResult::FrontFace ||
                result == RayTriangleCollisionResult::BackFace) {
                Vector3 v01 = Subtract(tri.vertices[1], tri.vertices[0]);
                Vector3 v12 = Subtract(tri.vertices[2], tri.vertices[1]);
                Vector3 normal = Cross(v01, v12);
                float nLen = Length(normal);
                if (nLen > 0.0001f) {
                    normal = Normalize(normal);
                    if (result == RayTriangleCollisionResult::BackFace) {
                        normal = Multiply(-1.0f, normal);
                    }
                    if (normal.y < 0.2f) {
                        continue; // 壁や天井は床とみなさない
                    }
                }

                if (tmpHit.y > highestFloorY) {
                    highestFloorY = tmpHit.y;
                    hitFloor = true;
                }
            }
        }
    }

    float currentFootY = enemy->IsRayHit()
                             ? enemy->GetGroundY()
                             : (pos.y - enemy->GetConfig().movement.heightOffset);

    bool isLedge = (!hitFloor) || ((currentFootY - highestFloorY) > cfg.ledgeDropThreshold);

    // デバッグ表示：崖検知レイ（崖なら赤、床ありならシアン）
    PrimitiveDrawer::GetInstance()->DrawLine(
        ledgeRay.origin, Add(ledgeRay.origin, ledgeRay.diff),
        isLedge ? Vector4{ 1.0f, 0.2f, 0.2f, 1.0f } : Vector4{ 0.1f, 0.85f, 1.0f, 1.0f });

    return isLedge;
}

void EnemyBehaviorCannon::FireHorizontalBullet(Enemy* enemy) {
    if (!enemy || !enemy->GetScene()) {
        return;
    }
    auto* gameScene = dynamic_cast<GameScene*>(enemy->GetScene());
    if (!gameScene) {
        return;
    }

    const auto& cfg = CannonEnemy::GetGlobalConfig();
    float dirX = enemy->GetMoveDirection();

    float startProgress = 0.0f;
    if (const RailMover* mover = enemy->GetRailMover()) {
        startProgress = mover->GetProgress();
        if (const RailPath* rail = mover->GetRailPath()) {
            float muzzleDist = mover->GetCurrentDistance() + dirX * cfg.muzzleOffset;
            startProgress = rail->GetTFromDistance(muzzleDist);
        }
    }

    Projectile::ProjectileSpawnParam param;
    param.position = { startProgress, enemy->GetWorldPosition().y + cfg.muzzleHeightOffset };
    param.direction = { dirX, 0.0f }; // 水平直線
    param.speed = cfg.bulletSpeed;
    param.useCustomParams = true;
    param.scale = { 0.30f, 0.30f, 0.42f };
    param.radius = cfg.bulletRadius;
    param.lifeTimer = cfg.bulletLifeTimer;
    param.gravity = 0.0f; // 重力なし（真っ直ぐ飛ぶ）
    param.drag = 1.0f;    // 減速なし
    param.color = { 1.0f, 0.28f, 0.08f, 1.0f };

    gameScene->AddProjectile(param, Projectile::ProjectileOwner::Enemy);
}

void EnemyBehaviorCannon::Update(Enemy* enemy) {
    if (!enemy) {
        return;
    }

    const float dt = enemy->GetDeltaTime();
    const auto& cfg = CannonEnemy::GetGlobalConfig();

    visualPosOffset_ = { 0.0f, 0.0f, 0.0f };
    visualScaleFactor_ = { 1.0f, 1.0f, 1.0f };
    barrelRecoilOffset_ = 0.0f;
    muzzleColor_ = { 0.18f, 0.18f, 0.22f, 1.0f };

    if (cooldownTimer_ > 0.0f) {
        cooldownTimer_ = (std::max)(0.0f, cooldownTimer_ - dt);
    }
    if (ledgeTurnCooldown_ > 0.0f) {
        ledgeTurnCooldown_ = (std::max)(0.0f, ledgeTurnCooldown_ - dt);
    }

    if (enemy->IsKnockback()) {
        phase_ = CannonPhase::Patrol;
        enemy->SetMoveSpeed(cfg.patrolSpeed);
        return;
    }

    Player* player = enemy->GetScene() ? enemy->GetScene()->GetPlayer() : nullptr;

    switch (phase_) {
    case CannonPhase::Patrol:
    {
        // 崖・段差検知：足場の端なら落ちずに反転（赤ノコノコ挙動）
        if (ledgeTurnCooldown_ <= 0.0f && IsLedgeAhead(enemy)) {
            enemy->Turn();
            ledgeTurnCooldown_ = cfg.ledgeTurnCooldown;
        }

        enemy->SetMoveSpeed(cfg.patrolSpeed);
        enemy->Move(1.0f);

        // クールダウン完了＆プレイヤーが検知範囲内なら予兆フェーズへ
        if (cooldownTimer_ <= 0.0f && player && player->IsAlive() && enemy->IsGround()) {
            float dist = Length(Subtract(player->GetWorldPosition(), enemy->GetWorldPosition()));
            if (dist <= cfg.detectRadius) {
                phase_ = CannonPhase::Telegraph;
                phaseTimer_ = cfg.telegraphDuration;
                shakeTime_ = 0.0f;
                FaceToPlayer(enemy, player);
            }
        }
        break;
    }

    case CannonPhase::Telegraph:
    {
        phaseTimer_ -= dt;
        shakeTime_ += dt;

        FaceToPlayer(enemy, player);

        float duration = (std::max)(cfg.telegraphDuration, 0.001f);
        float progress = std::clamp(1.0f - (phaseTimer_ / duration), 0.0f, 1.0f);
        float wave = std::sin(shakeTime_ * cfg.shakeFrequency);

        Vector3 forwardDir = GetHorizontalForwardDir(enemy);
        visualPosOffset_ = Multiply(wave * cfg.shakePosAmplitude * (0.4f + 0.6f * progress), forwardDir);

        // 発射前の溜め：わずかに縮んで砲身を少し引く
        float squash = 1.0f - 0.12f * progress;
        float stretch = 1.0f + 0.08f * progress;
        visualScaleFactor_ = { stretch, squash, stretch };
        barrelRecoilOffset_ = 0.10f * progress;

        // 砲口をオレンジ〜赤に点滅発光させて発射予兆を明確化
        float pulse = 0.5f + 0.5f * std::sin(shakeTime_ * 28.0f);
        muzzleColor_ = {
            0.9f + 0.1f * pulse,
            0.25f + 0.45f * (1.0f - progress),
            0.05f,
            1.0f
        };

        if (phaseTimer_ <= 0.0f) {
            FireHorizontalBullet(enemy);
            phase_ = CannonPhase::Recoil;
            phaseTimer_ = cfg.recoilDuration;
        }
        break;
    }

    case CannonPhase::Recoil:
    {
        phaseTimer_ -= dt;

        float duration = (std::max)(cfg.recoilDuration, 0.001f);
        float progress = std::clamp(1.0f - (phaseTimer_ / duration), 0.0f, 1.0f);
        float recoilEase = 1.0f - progress;

        // 発射反動で砲身が後ろへ大きく下がってから戻る
        barrelRecoilOffset_ = 0.28f * recoilEase;
        muzzleColor_ = {
            0.18f + 0.82f * recoilEase,
            0.18f + 0.30f * recoilEase,
            0.22f * (1.0f - recoilEase),
            1.0f
        };

        if (phaseTimer_ <= 0.0f) {
            phase_ = CannonPhase::Patrol;
            cooldownTimer_ = cfg.fireCooldown;
        }
        break;
    }
    }

    enemy->UpdateGravity();
}

void EnemyBehaviorCannon::Finalize(Enemy* enemy) {
    (void)enemy;
}
