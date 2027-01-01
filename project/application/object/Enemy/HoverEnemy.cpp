#include "HoverEnemy.h"
#include "HoverRobot.h"
#include "DXCommon.h"
#include "JsonConfigHelper.h"
#include "Logger.h"
#include <cmath>

#ifdef USE_IMGUI
#include "imgui.h"
#endif

using namespace F9Engine;


namespace {
void BindHoverConfig(JsonConfigHelper::JsonBinder& b, HoverEnemy::HoverConfig& cfg) {
    b.Field("texture", cfg.texture);
    b.Field("baseHeight", cfg.baseHeight);
    b.Field("patrolSwitchInterval", cfg.patrolSwitchInterval);
    b.Field("patrolSpeed", cfg.patrolSpeed);
    b.Field("hoverAmplitude", cfg.hoverAmplitude);
    b.Field("hoverFrequency", cfg.hoverFrequency);
}
} // namespace

void HoverEnemy::LoadGlobalConfig(const std::string& filePath) {
    JsonConfigHelper::LoadSectionWithBinder("EnemyTypesConfig", filePath, "hover", [](auto& b) {
        BindHoverConfig(b, sConfig);
    });
}

void HoverEnemy::SaveGlobalConfig(const std::string& filePath) {
    JsonConfigHelper::SaveSectionWithBinder("EnemyTypesConfig", filePath, "hover", [](auto& b) {
        BindHoverConfig(b, sConfig);
    });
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
