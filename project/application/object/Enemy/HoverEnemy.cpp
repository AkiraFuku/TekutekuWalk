#include "HoverEnemy.h"
#include "HoverRobot.h"
#include "DXCommon.h"
#include "JsonManager.h"
#include "Logger.h"
#include <cmath>

#ifdef USE_IMGUI
#include "imgui.h"
#endif

using namespace F9Engine;


void HoverEnemy::LoadGlobalConfig(const std::string& filePath) {
    auto jsonMgr = JsonManager::GetInstance();
    if (!jsonMgr->Load("EnemyTypesConfig", filePath)) {
        return;
    }
    const auto& root = jsonMgr->Get("EnemyTypesConfig");
    if (!root.contains("hover")) return;

    const auto& j = root["hover"];
    sConfig.texture = j.value("texture", sConfig.texture);
    sConfig.baseHeight = j.value("baseHeight", sConfig.baseHeight);
    sConfig.patrolSwitchInterval = j.value("patrolSwitchInterval", sConfig.patrolSwitchInterval);
    sConfig.patrolSpeed = j.value("patrolSpeed", sConfig.patrolSpeed);
    sConfig.hoverAmplitude = j.value("hoverAmplitude", sConfig.hoverAmplitude);
    sConfig.hoverFrequency = j.value("hoverFrequency", sConfig.hoverFrequency);
}

void HoverEnemy::SaveGlobalConfig(const std::string& filePath) {
    auto jsonMgr = JsonManager::GetInstance();
    nlohmann::json root;
    if (jsonMgr->Load("EnemyTypesConfig", filePath)) {
        root = jsonMgr->Get("EnemyTypesConfig");
    }

    root["hover"] = {
        {"texture", sConfig.texture},
        {"baseHeight", sConfig.baseHeight},
        {"patrolSwitchInterval", sConfig.patrolSwitchInterval},
        {"patrolSpeed", sConfig.patrolSpeed},
        {"hoverAmplitude", sConfig.hoverAmplitude},
        {"hoverFrequency", sConfig.hoverFrequency}
    };

    jsonMgr->Save(filePath, root);
}

HoverEnemy::HoverEnemy() {}

HoverEnemy::~HoverEnemy() = default;

void HoverEnemy::Initialize() {
    static bool s_loaded = false;
    if (!s_loaded) {
        LoadGlobalConfig();
        s_loaded = true;
    }

    Enemy::Initialize();

    patrolSpeed_ = sConfig.patrolSpeed;
    patrolSwitchInterval_ = sConfig.patrolSwitchInterval;
    hoverAmplitude_ = sConfig.hoverAmplitude;
    hoverFrequency_ = sConfig.hoverFrequency;

    SetTexture(sConfig.texture);

    baseWorldY_ = GetWorldPosition().y;
    // 地面近くにスポーンした場合は浮遊高度を確保
    if (baseWorldY_ < 1.8f) {
        baseWorldY_ = sConfig.baseHeight;
    }

    // ホバーロボットを登録
    SetRobot(std::make_unique<HoverRobot>());
}

void HoverEnemy::Update() {
    float dt = DXCommon::kDeltaTime;
    hoverTimer_ += dt;
    patrolTimer_ += dt;

    // 一定時間ごとに左右反転
    if (patrolTimer_ >= patrolSwitchInterval_) {
        patrolTimer_ = 0.0f;
        patrolDir_ = -patrolDir_;
    }

    // レールに沿って左右パトロール移動
    Move(float(patrolDir_) * patrolSpeed_ * dt);

    // 空中でふわふわ浮遊する上下サイン波運動
    Vector3 pos = GetWorldPosition();
    pos.y = baseWorldY_ + std::sin(hoverTimer_ * hoverFrequency_) * hoverAmplitude_;
    SetPosition(pos);

    UpdateFootAnimation();
    UpdateTransform();
}

void HoverEnemy::Draw() {
    Enemy::Draw();
}
