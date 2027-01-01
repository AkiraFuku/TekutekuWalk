#include "MeleeEnemy.h"
#include "Collider.h"
#include "JsonManager.h"
#include "MathFunction.h"
#include "ModelManager.h"
#include "Player.h"
#include "PrimitiveDrawer.h"
#include "RailMover.h"
#include "RailPath.h"
#include "Scene.h"
#include "TestRobot.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

using namespace F9Engine;

namespace {
constexpr const char* kMeleeFistBoxModel = "MeleeFistBox";
constexpr float kIdleFistForward = 0.25f;
constexpr float kChargeFistForward = -0.55f;
const Vector4 kNormalKnuckleColor = { 0.78f, 0.24f, 0.18f, 1.0f };
const Vector4 kAttackKnuckleColor = { 1.0f, 0.28f, 0.06f, 1.0f };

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

void MeleeEnemy::LoadGlobalConfig(const std::string& filePath) {
    auto jsonMgr = JsonManager::GetInstance();
    if (!jsonMgr->Load("EnemyTypesConfig", filePath)) {
        return;
    }
    const auto& root = jsonMgr->Get("EnemyTypesConfig");
    if (!root.contains("melee")) {
        return;
    }

    const auto& j = root["melee"];
    sConfig.texture = j.value("texture", sConfig.texture);
    sConfig.patrolSpeed = j.value("patrolSpeed", sConfig.patrolSpeed);
    sConfig.ledgeCheckForward = j.value("ledgeCheckForward", sConfig.ledgeCheckForward);
    sConfig.ledgeDropThreshold = j.value("ledgeDropThreshold", sConfig.ledgeDropThreshold);
    sConfig.detectRadius = j.value("detectRadius", sConfig.detectRadius);
    sConfig.telegraphDuration = j.value("telegraphDuration", sConfig.telegraphDuration);
    sConfig.attackDuration = j.value("attackDuration", sConfig.attackDuration);
    sConfig.recoveryDuration = j.value("recoveryDuration", sConfig.recoveryDuration);
    sConfig.attackCooldown = j.value("attackCooldown", sConfig.attackCooldown);
    sConfig.initialCooldown = j.value("initialCooldown", sConfig.initialCooldown);
    sConfig.ledgeTurnCooldown = j.value("ledgeTurnCooldown", sConfig.ledgeTurnCooldown);
    sConfig.lungeSpeed = j.value("lungeSpeed", sConfig.lungeSpeed);
    sConfig.punchReach = j.value("punchReach", sConfig.punchReach);
    sConfig.attackHitOffset = j.value("attackHitOffset", sConfig.attackHitOffset);
    sConfig.attackHitHeightOffset = j.value("attackHitHeightOffset", sConfig.attackHitHeightOffset);
    sConfig.attackHitRadius = j.value("attackHitRadius", sConfig.attackHitRadius);
    sConfig.shakePosAmplitude = j.value("shakePosAmplitude", sConfig.shakePosAmplitude);
    sConfig.shakeFrequency = j.value("shakeFrequency", sConfig.shakeFrequency);
}

void MeleeEnemy::SaveGlobalConfig(const std::string& filePath) {
    auto jsonMgr = JsonManager::GetInstance();
    nlohmann::json root;
    if (jsonMgr->Load("EnemyTypesConfig", filePath)) {
        root = jsonMgr->Get("EnemyTypesConfig");
    }

    root["melee"] = {
        {"texture", sConfig.texture},
        {"patrolSpeed", sConfig.patrolSpeed},
        {"ledgeCheckForward", sConfig.ledgeCheckForward},
        {"ledgeDropThreshold", sConfig.ledgeDropThreshold},
        {"detectRadius", sConfig.detectRadius},
        {"telegraphDuration", sConfig.telegraphDuration},
        {"attackDuration", sConfig.attackDuration},
        {"recoveryDuration", sConfig.recoveryDuration},
        {"attackCooldown", sConfig.attackCooldown},
        {"initialCooldown", sConfig.initialCooldown},
        {"ledgeTurnCooldown", sConfig.ledgeTurnCooldown},
        {"lungeSpeed", sConfig.lungeSpeed},
        {"punchReach", sConfig.punchReach},
        {"attackHitOffset", sConfig.attackHitOffset},
        {"attackHitHeightOffset", sConfig.attackHitHeightOffset},
        {"attackHitRadius", sConfig.attackHitRadius},
        {"shakePosAmplitude", sConfig.shakePosAmplitude},
        {"shakeFrequency", sConfig.shakeFrequency}
    };

    jsonMgr->Save(filePath, root);
}

MeleeEnemy::MeleeEnemy() = default;
MeleeEnemy::~MeleeEnemy() = default;

void MeleeEnemy::Initialize() {
    static bool s_loaded = false;
    if (!s_loaded) {
        LoadGlobalConfig();
        s_loaded = true;
    }

    Enemy::Initialize();

    SetTexture(sConfig.texture);
    SetMoveSpeed(sConfig.patrolSpeed);
    ChangeBehavior(std::make_unique<EnemyBehaviorMelee>());
    SetRobot(std::make_unique<TestRobot>());

    InitializeFistParts();
}

void MeleeEnemy::InitializeFistParts() {
    auto* modelMgr = ModelManager::GetInstance();
    modelMgr->CreateBoxModel(kMeleeFistBoxModel);

    auto createPart = [this](const Vector3& scale, const Vector4& color) {
        auto part = std::make_unique<Object3d>();
        part->Initialize();
        part->SetModel(kMeleeFistBoxModel);
        part->SetTexture("resources/textures/common/white.png");
        part->SetEnableLighting(true);
        part->SetScale(scale);
        part->SetModelColor(color);
        if (Camera* cam = GetCamera()) {
            part->SetCamera(cam);
        }
        return part;
    };

    // 腕・手首（ダークメタル）
    fistArm_ = createPart({ 0.20f, 0.20f, 0.42f }, { 0.22f, 0.24f, 0.28f, 1.0f });
    // 握りこぶし本体（重厚なレッドグローブ風）
    fistCore_ = createPart({ 0.42f, 0.38f, 0.40f }, { 0.82f, 0.22f, 0.16f, 1.0f });
    // ナックル（指関節の打撃面・ため＆攻撃時に発光）
    fistKnuckle_ = createPart({ 0.44f, 0.16f, 0.14f }, kNormalKnuckleColor);
    // 折り畳まれた親指（こぶしの内側・側面）
    fistThumb_ = createPart({ 0.14f, 0.18f, 0.26f }, { 0.72f, 0.18f, 0.14f, 1.0f });
}

void MeleeEnemy::Update() {
    Enemy::Update();

    if (!IsKnockback() && !IsDead()) {
        if (auto* meleeBehavior = dynamic_cast<EnemyBehaviorMelee*>(GetBehavior())) {
            if (auto* obj = GetObject3d()) {
                const Vector3& baseScale = GetConfig().transform.scale;
                const Vector3& scaleFactor = meleeBehavior->GetVisualScaleFactor();
                obj->SetScale({
                    baseScale.x * scaleFactor.x,
                    baseScale.y * scaleFactor.y,
                    baseScale.z * scaleFactor.z
                });
                obj->SetTranslate(Add(obj->GetTranslate(), meleeBehavior->GetVisualPosOffset()));
                Enemy::UpdateMatrix();
            }
        }
    }

    UpdateFistParts();
}

void MeleeEnemy::UpdateMatrix() {
    Enemy::UpdateMatrix();
    UpdateFistParts();
}

void MeleeEnemy::UpdateFistParts() {
    if (IsDeathFinished()) {
        return;
    }

    Camera* cam = GetCamera();
    Vector3 basePos = GetWorldPosition();
    Vector3 forwardDir = GetHorizontalForwardDir(this);
    Vector3 rightDir = Cross({ 0.0f, 1.0f, 0.0f }, forwardDir);
    if (Length(rightDir) > 0.001f) {
        rightDir = Normalize(rightDir);
    } else {
        rightDir = { 1.0f, 0.0f, 0.0f };
    }
    float yaw = std::atan2(forwardDir.x, forwardDir.z);

    float fistForward = kIdleFistForward;
    float fistScale = 1.0f;
    Vector4 knuckleColor = kNormalKnuckleColor;

    if (!IsKnockback() && !IsDead()) {
        if (auto* meleeBehavior = dynamic_cast<EnemyBehaviorMelee*>(GetBehavior())) {
            fistForward = meleeBehavior->GetFistForwardOffset();
            fistScale = meleeBehavior->GetFistScaleFactor();
            knuckleColor = meleeBehavior->GetKnuckleColor();
        }
    }

    // 肩（体側）とこぶし中心のワールド座標を計算
    const float sideOffset = 0.56f;
    const float fistHeight = 0.28f;
    Vector3 shoulderPos = Add({ basePos.x, basePos.y + fistHeight, basePos.z },
                              Multiply(sideOffset, rightDir));
    Vector3 fistCenter = Add(shoulderPos, Multiply(fistForward, forwardDir));

    // 腕パーツ：肩の付け根からこぶしの付け根までを伸縮してつなぐ
    if (fistArm_) {
        if (cam) fistArm_->SetCamera(cam);
        float armStart = -0.05f;
        float armEnd = fistForward - 0.16f * fistScale;
        float armLength = (std::max)(0.18f, std::abs(armEnd - armStart));
        float armMid = 0.5f * (armStart + armEnd);
        Vector3 armPos = Add(shoulderPos, Multiply(armMid, forwardDir));
        fistArm_->SetTranslate(armPos);
        fistArm_->SetRotate({ 0.0f, yaw, 0.0f });
        fistArm_->SetScale({ 0.18f, 0.18f, armLength });
        fistArm_->Update();
    }

    // 握りこぶし本体
    if (fistCore_) {
        if (cam) fistCore_->SetCamera(cam);
        fistCore_->SetTranslate(fistCenter);
        fistCore_->SetRotate({ 0.0f, yaw, 0.0f });
        fistCore_->SetScale({ 0.42f * fistScale, 0.38f * fistScale, 0.40f * fistScale });
        fistCore_->Update();
    }

    // ナックル（指関節の前面パーツ：ため・攻撃時に発光）
    if (fistKnuckle_) {
        if (cam) fistKnuckle_->SetCamera(cam);
        Vector3 knucklePos = Add(fistCenter, Multiply(0.20f * fistScale, forwardDir));
        knucklePos.y += 0.05f * fistScale;
        fistKnuckle_->SetTranslate(knucklePos);
        fistKnuckle_->SetRotate({ 0.0f, yaw, 0.0f });
        fistKnuckle_->SetScale({ 0.44f * fistScale, 0.16f * fistScale, 0.14f * fistScale });
        fistKnuckle_->SetModelColor(knuckleColor);
        fistKnuckle_->Update();
    }

    // 折り畳まれた親指（こぶしの内側・やや下に配置して握りこぶし感を演出）
    if (fistThumb_) {
        if (cam) fistThumb_->SetCamera(cam);
        Vector3 thumbPos = Add(fistCenter, Multiply(-0.22f * fistScale, rightDir));
        thumbPos = Add(thumbPos, Multiply(0.06f * fistScale, forwardDir));
        thumbPos.y -= 0.06f * fistScale;
        fistThumb_->SetTranslate(thumbPos);
        fistThumb_->SetRotate({ 0.0f, yaw, 0.0f });
        fistThumb_->SetScale({ 0.14f * fistScale, 0.18f * fistScale, 0.26f * fistScale });
        fistThumb_->Update();
    }
}

void MeleeEnemy::Draw() {
    Enemy::Draw();

    if (IsDeathFinished()) {
        return;
    }

    if (fistArm_) {
        fistArm_->Draw();
    }
    if (fistCore_) {
        fistCore_->Draw();
    }
    if (fistKnuckle_) {
        fistKnuckle_->Draw();
    }
    if (fistThumb_) {
        fistThumb_->Draw();
    }

#ifdef USE_LINE
    if (auto* meleeBehavior = dynamic_cast<EnemyBehaviorMelee*>(GetBehavior())) {
        if (meleeBehavior->GetPhase() == EnemyBehaviorMelee::MeleePhase::Attack) {
            Vector3 forwardDir = GetHorizontalForwardDir(this);
            Vector3 hitCenter = Add(GetWorldPosition(), Multiply(sConfig.attackHitOffset, forwardDir));
            hitCenter.y += sConfig.attackHitHeightOffset;
            PrimitiveDrawer::GetInstance()->DrawSphere(
                { hitCenter, sConfig.attackHitRadius, {} },
                { 1.0f, 0.2f, 0.1f, 0.7f });
        }
    }
#endif // USE_LINE
}

// =========================================================================
// EnemyBehaviorMelee
// =========================================================================

void EnemyBehaviorMelee::Initialize(Enemy* enemy) {
    phase_ = MeleePhase::Patrol;
    phaseTimer_ = 0.0f;
    cooldownTimer_ = MeleeEnemy::GetGlobalConfig().initialCooldown;
    ledgeTurnCooldown_ = 0.0f;
    shakeTime_ = 0.0f;
    hasHitPlayerThisAttack_ = false;
    visualPosOffset_ = { 0.0f, 0.0f, 0.0f };
    visualScaleFactor_ = { 1.0f, 1.0f, 1.0f };
    fistForwardOffset_ = kIdleFistForward;
    fistScaleFactor_ = 1.0f;
    knuckleColor_ = kNormalKnuckleColor;

    if (enemy) {
        enemy->SetMoveSpeed(MeleeEnemy::GetGlobalConfig().patrolSpeed);
    }
}

void EnemyBehaviorMelee::FaceToPlayer(Enemy* enemy, Player* player) {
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

bool EnemyBehaviorMelee::IsLedgeAhead(Enemy* enemy) const {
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

    const auto& cfg = MeleeEnemy::GetGlobalConfig();
    Vector3 forwardDir = GetHorizontalForwardDir(enemy);
    Vector3 pos = enemy->GetWorldPosition();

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
                        continue;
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

    PrimitiveDrawer::GetInstance()->DrawLine(
        ledgeRay.origin, Add(ledgeRay.origin, ledgeRay.diff),
        isLedge ? Vector4{ 1.0f, 0.2f, 0.2f, 1.0f } : Vector4{ 0.1f, 0.85f, 1.0f, 1.0f });

    return isLedge;
}

void EnemyBehaviorMelee::CheckMeleeHit(Enemy* enemy, Player* player) {
    if (!enemy || !player || !player->IsAlive() || hasHitPlayerThisAttack_) {
        return;
    }

    const auto& cfg = MeleeEnemy::GetGlobalConfig();
    Vector3 forwardDir = GetHorizontalForwardDir(enemy);
    Vector3 hitCenter = Add(enemy->GetWorldPosition(), Multiply(cfg.attackHitOffset, forwardDir));
    hitCenter.y += cfg.attackHitHeightOffset;

    float playerRadius = 0.5f;
    if (Collider* playerCol = player->GetCollider()) {
        playerRadius = playerCol->GetRadius();
    }

    float dist = Length(Subtract(player->GetWorldPosition(), hitCenter));
    if (dist <= cfg.attackHitRadius + playerRadius) {
        float enemyDist = enemy->GetCurrentDistance();
        float playerDist = player->GetCurrentDistance();
        int knockDir = (playerDist >= enemyDist) ? 1 : -1;
        if (playerDist == enemyDist) {
            knockDir = (enemy->GetMoveDirection() >= 0.0f) ? 1 : -1;
        }
        if (player->TryReceiveEnemyAttack(knockDir)) {
            hasHitPlayerThisAttack_ = true;
        }
    }
}

void EnemyBehaviorMelee::Update(Enemy* enemy) {
    if (!enemy) {
        return;
    }

    const float dt = enemy->GetDeltaTime();
    const auto& cfg = MeleeEnemy::GetGlobalConfig();

    visualPosOffset_ = { 0.0f, 0.0f, 0.0f };
    visualScaleFactor_ = { 1.0f, 1.0f, 1.0f };
    fistForwardOffset_ = kIdleFistForward;
    fistScaleFactor_ = 1.0f;
    knuckleColor_ = kNormalKnuckleColor;

    if (cooldownTimer_ > 0.0f) {
        cooldownTimer_ = (std::max)(0.0f, cooldownTimer_ - dt);
    }
    if (ledgeTurnCooldown_ > 0.0f) {
        ledgeTurnCooldown_ = (std::max)(0.0f, ledgeTurnCooldown_ - dt);
    }

    if (enemy->IsKnockback()) {
        phase_ = MeleePhase::Patrol;
        hasHitPlayerThisAttack_ = false;
        enemy->SetMoveSpeed(cfg.patrolSpeed);
        return;
    }

    Player* player = enemy->GetScene() ? enemy->GetScene()->GetPlayer() : nullptr;

    switch (phase_) {
    case MeleePhase::Patrol:
    {
        if (ledgeTurnCooldown_ <= 0.0f && IsLedgeAhead(enemy)) {
            enemy->Turn();
            ledgeTurnCooldown_ = cfg.ledgeTurnCooldown;
        }

        enemy->SetMoveSpeed(cfg.patrolSpeed);
        enemy->Move(1.0f);

        if (cooldownTimer_ <= 0.0f && player && player->IsAlive() && enemy->IsGround()) {
            float dist = Length(Subtract(player->GetWorldPosition(), enemy->GetWorldPosition()));
            if (dist <= cfg.detectRadius) {
                phase_ = MeleePhase::Telegraph;
                phaseTimer_ = cfg.telegraphDuration;
                shakeTime_ = 0.0f;
                FaceToPlayer(enemy, player);
            }
        }
        break;
    }

    case MeleePhase::Telegraph:
    {
        phaseTimer_ -= dt;
        shakeTime_ += dt;

        FaceToPlayer(enemy, player);

        float duration = (std::max)(cfg.telegraphDuration, 0.001f);
        float progress = std::clamp(1.0f - (phaseTimer_ / duration), 0.0f, 1.0f);
        float wave = std::sin(shakeTime_ * cfg.shakeFrequency);

        Vector3 forwardDir = GetHorizontalForwardDir(enemy);
        visualPosOffset_ = Multiply(wave * cfg.shakePosAmplitude * (0.4f + 0.6f * progress), forwardDir);

        // ため動作：本体をわずかに沈み込ませ、握りこぶしを後方へ大きく引く
        float squash = 1.0f - 0.16f * progress;
        float stretch = 1.0f + 0.12f * progress;
        visualScaleFactor_ = { stretch, squash, stretch };

        fistForwardOffset_ = kIdleFistForward + (kChargeFistForward - kIdleFistForward) * progress;
        fistScaleFactor_ = 1.0f + 0.12f * progress;

        // ナックルをオレンジ〜赤に点滅発光させて攻撃予兆を明確化
        float pulse = 0.5f + 0.5f * std::sin(shakeTime_ * 30.0f);
        knuckleColor_ = {
            0.9f + 0.1f * pulse,
            0.25f + 0.45f * (1.0f - progress),
            0.05f,
            1.0f
        };

        if (phaseTimer_ <= 0.0f) {
            phase_ = MeleePhase::Attack;
            phaseTimer_ = cfg.attackDuration;
            hasHitPlayerThisAttack_ = false;
            FaceToPlayer(enemy, player);
        }
        break;
    }

    case MeleePhase::Attack:
    {
        phaseTimer_ -= dt;

        float duration = (std::max)(cfg.attackDuration, 0.001f);
        float progress = std::clamp(1.0f - (phaseTimer_ / duration), 0.0f, 1.0f);
        float inv = 1.0f - progress;
        float punchEase = 1.0f - inv * inv * inv; // EaseOutCubic

        // 崖でなければ前方へ軽く踏み込む
        if (!IsLedgeAhead(enemy)) {
            enemy->SetMoveSpeed(cfg.lungeSpeed * inv);
            enemy->Move(1.0f);
        }

        // 握りこぶしを前方へ一気に突き出す＋インパクト拡大
        fistForwardOffset_ = kChargeFistForward + (cfg.punchReach - kChargeFistForward) * punchEase;
        fistScaleFactor_ = 1.0f + 0.30f * inv;
        knuckleColor_ = kAttackKnuckleColor;

        // 前方近接攻撃ヒット判定
        CheckMeleeHit(enemy, player);

        if (phaseTimer_ <= 0.0f) {
            phase_ = MeleePhase::Recovery;
            phaseTimer_ = cfg.recoveryDuration;
        }
        break;
    }

    case MeleePhase::Recovery:
    {
        phaseTimer_ -= dt;

        float duration = (std::max)(cfg.recoveryDuration, 0.001f);
        float progress = std::clamp(1.0f - (phaseTimer_ / duration), 0.0f, 1.0f);

        // 突き出したこぶしをゆっくり構え位置に戻す
        fistForwardOffset_ = cfg.punchReach + (kIdleFistForward - cfg.punchReach) * progress;
        fistScaleFactor_ = 1.0f;
        knuckleColor_ = {
            kAttackKnuckleColor.x + (kNormalKnuckleColor.x - kAttackKnuckleColor.x) * progress,
            kAttackKnuckleColor.y + (kNormalKnuckleColor.y - kAttackKnuckleColor.y) * progress,
            kAttackKnuckleColor.z + (kNormalKnuckleColor.z - kAttackKnuckleColor.z) * progress,
            1.0f
        };

        if (phaseTimer_ <= 0.0f) {
            phase_ = MeleePhase::Patrol;
            cooldownTimer_ = cfg.attackCooldown;
        }
        break;
    }
    }

    enemy->UpdateGravity();
}

void EnemyBehaviorMelee::Finalize(Enemy* enemy) {
    (void)enemy;
}
