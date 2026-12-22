#include "ChaseEnemy.h"
#include "TestRobot.h"
#include "Robot.h"
#include "EnemyBehavior.h"
#include "EnemyState.h"
#include "PrimitiveDrawer.h"
#include "Player.h"
#include "PlayerDisposableWeapon.h"
#include "JsonManager.h"
#include "Logger.h"

#ifdef USE_IMGUI
#include "imgui.h"
#endif

using namespace F9Engine;


void ChaseEnemy::LoadGlobalConfig(const std::string& filePath) {
    auto jsonMgr = JsonManager::GetInstance();
    if (!jsonMgr->Load("EnemyTypesConfig", filePath)) {
        return;
    }
    const auto& root = jsonMgr->Get("EnemyTypesConfig");
    if (!root.contains("chase")) return;

    const auto& j = root["chase"];
    sConfig.texture = j.value("texture", sConfig.texture);
    sConfig.searchRadius = j.value("searchRadius", sConfig.searchRadius);
    sConfig.lostDistance = j.value("lostDistance", sConfig.lostDistance);
    sConfig.chaseSpeed = j.value("chaseSpeed", sConfig.chaseSpeed);
    sConfig.patrolSpeed = j.value("patrolSpeed", sConfig.patrolSpeed);
    sConfig.retreatSpeed = j.value("retreatSpeed", sConfig.retreatSpeed);
    sConfig.retreatDuration = j.value("retreatDuration", sConfig.retreatDuration);
    sConfig.dropAmmo = j.value("dropAmmo", sConfig.dropAmmo);
}

void ChaseEnemy::SaveGlobalConfig(const std::string& filePath) {
    auto jsonMgr = JsonManager::GetInstance();
    nlohmann::json root;
    if (jsonMgr->Load("EnemyTypesConfig", filePath)) {
        root = jsonMgr->Get("EnemyTypesConfig");
    }

    root["chase"] = {
        {"texture", sConfig.texture},
        {"searchRadius", sConfig.searchRadius},
        {"lostDistance", sConfig.lostDistance},
        {"chaseSpeed", sConfig.chaseSpeed},
        {"patrolSpeed", sConfig.patrolSpeed},
        {"retreatSpeed", sConfig.retreatSpeed},
        {"retreatDuration", sConfig.retreatDuration},
        {"dropAmmo", sConfig.dropAmmo}
    };

    jsonMgr->Save(filePath, root);
}

ChaseEnemy::ChaseEnemy() {}
ChaseEnemy::~ChaseEnemy() = default;

void ChaseEnemy::Initialize() {
    static bool s_loaded = false;
    if (!s_loaded) {
        LoadGlobalConfig();
        s_loaded = true;
    }

    Enemy::Initialize();

    searchRadius_ = sConfig.searchRadius;
    lostDistance_ = sConfig.lostDistance;
    chaseSpeed_ = sConfig.chaseSpeed;
    patrolSpeed_ = sConfig.patrolSpeed;
    retreatSpeed_ = sConfig.retreatSpeed;
    retreatDuration_ = sConfig.retreatDuration;

    SetTexture(sConfig.texture);

    // 初期移動速度を巡回速度に設定
    SetMoveSpeed(patrolSpeed_);

    // 追跡専用ビヘイビアを設定
    auto chaseBehavior = std::make_unique<EnemyBehaviorChase>();
    chaseBehavior->SetParams(searchRadius_, lostDistance_, chaseSpeed_, patrolSpeed_, retreatSpeed_, retreatDuration_);
    ChangeBehavior(std::move(chaseBehavior));

    // 撃破時に出現するロボットを設定
    SetRobot(std::make_unique<TestRobot>());
}

void ChaseEnemy::Update() {
    Enemy::Update();
}

void ChaseEnemy::ApplyProperties(const std::unordered_map<std::string, std::string>& properties) {
    auto itRad = properties.find("search_radius");
    if (itRad != properties.end()) {
        try { SetSearchRadius(std::stof(itRad->second)); } catch (...) {}
    }
    auto itLost = properties.find("lost_distance");
    if (itLost != properties.end()) {
        try { SetLostDistance(std::stof(itLost->second)); } catch (...) {}
    }
    auto itSpeed = properties.find("chase_speed");
    if (itSpeed != properties.end()) {
        try { SetChaseSpeed(std::stof(itSpeed->second)); } catch (...) {}
    }
    auto itPatrol = properties.find("patrol_speed");
    if (itPatrol != properties.end()) {
        try {
            SetPatrolSpeed(std::stof(itPatrol->second));
            SetMoveSpeed(patrolSpeed_);
        } catch (...) {}
    }

    if (auto chaseBehavior = dynamic_cast<EnemyBehaviorChase*>(GetBehavior())) {
        chaseBehavior->SetParams(searchRadius_, lostDistance_, chaseSpeed_, patrolSpeed_, retreatSpeed_, retreatDuration_);
    }
}

void ChaseEnemy::OnCollideWithPlayer(Player* player) {
    if (!player) return;
    // すでに被弾・ノックバック・死亡演出中はスキップ
    if (IsDamaged() || IsKnockback() || IsDeathFinished()) return;

    if (auto chaseBehavior = dynamic_cast<EnemyBehaviorChase*>(GetBehavior())) {
        if (chaseBehavior->IsRetreating()) return;
        chaseBehavior->StartRetreat(this, player);
    } else {
        if (isRetreating_) return;
        StartRetreat(player);
    }
}

bool ChaseEnemy::GetWeaponDropInfo(PlayerDisposableWeaponType& outType, int& outAmmo) const {
    outType = PlayerDisposableWeaponType::MachineGun;
    outAmmo = sConfig.dropAmmo;
    return true;
}

void ChaseEnemy::StartRetreat(Player* player) {
    isRetreating_ = true;
    retreatTimer_ = retreatDuration_;

    // プレイヤーから遠ざかる方向へ向きを設定
    if (player) {
        float enemyDist = GetCurrentDistance();
        float playerDist = player->GetCurrentDistance();
        // プレイヤーが前方にいれば後退(-1.0f)、後方にいれば前進(1.0f)
        SetMoveDirection((playerDist >= enemyDist) ? -1.0f : 1.0f);
    }
    SetMoveSpeed(retreatSpeed_);
}

void ChaseEnemy::UpdateRetreatTimer(float deltaTime) {
    if (retreatTimer_ > 0.0f) {
        retreatTimer_ -= deltaTime;
        if (retreatTimer_ <= 0.0f) {
            retreatTimer_ = 0.0f;
            isRetreating_ = false; // 離脱完了、通常の追跡・巡回に復帰
        }
    }
}

void ChaseEnemy::Draw() {
    Enemy::Draw();

#ifdef USE_LINE
    // デバッグ用：検知範囲スフィアの可視化（離脱中は青、追跡中は赤、索敵中は黄色）
    Sphere searchSphere;
    searchSphere.center = GetWorldPosition();
    searchSphere.radius = isChasing_ ? lostDistance_ : searchRadius_;
    Vector4 sphereColor = isRetreating_ ? Vector4{ 0.2f, 0.5f, 1.0f, 0.6f } :
                          (isChasing_ ? Vector4{ 1.0f, 0.2f, 0.2f, 0.6f } : Vector4{ 1.0f, 0.9f, 0.2f, 0.4f });
    PrimitiveDrawer::GetInstance()->DrawSphere(searchSphere, sphereColor);
#endif // USE_LINE
}
