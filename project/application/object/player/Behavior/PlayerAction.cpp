#include "PlayerAction.h"
#include "Player.h"
#include "PlayerCustomizeManager.h"
#include "Projectile.h"
#include "RailPath.h"
#include "Scene.h"
#include "GameScene.h"
#include "MathFunction.h"
#include "EffectManager.h"
#include <cmath>

using namespace F9Engine;


void NormalMoveAction::Execute(Player* player) {
    // Player.cpp にあった移動ロジックをここに移譲
    player->Move(speed_);
}

void NormalJumpAction::Execute(Player* player) {
    player->Jump();
}

void NormalAttackAction::Execute(Player* player) {
    // 近接打撃開始時の重厚なブラー＆伸縮演出・SE
    EffectManager::GetInstance()->TriggerEffect(
        PostEffectFlag::RadialBlur, 0.25f,
        EffectManager::CreateRadialBlurFunctional(0.02f, 0.0f));
    player->TriggerSquashStretch(-0.18f, 0.15f); // 踏み込み時の低い姿勢（沈み込み）
    player->PlayHitSE();
}

void RapidFireAction::Execute(Player* player) {
    if (!player || !player->CanShoot()) return;

    Scene* scene = player->GetScene();
    GameScene* gameScene = dynamic_cast<GameScene*>(scene);
    if (!gameScene) return;

    // 装備中の右手メイン武器スペックを参照
    const MainWeaponSpec& wSpec = PlayerCustomizeManager::GetInstance()->GetCurrentMainWeapon();

    // クールダウンタイマー＆射撃姿勢タイマーをセット
    player->ResetShootCooldown();
    player->PlayHitSE();

    // 発射反動の微小な伸縮演出（機関砲の振動感、着地怯み演出中は上書きしない）
    if (!player->IsLandingStaggered()) {
        player->TriggerSquashStretch(-0.04f, 0.05f);
    }

    // アームキャノン先端の正方形面中心から発射
    Vector3 muzzleWorldPos = player->GetMainWeaponMuzzleWorldPosition();
    float startProgress = player->GetRailProgress();
    if (const RailPath* rail = player->GetRailPath()) {
        float muzzleDist = player->GetCurrentDistance() + static_cast<float>(player->GetMoveDirection()) * (0.35f + wSpec.scale.z * 0.5f);
        startProgress = rail->GetTFromDistance(muzzleDist);
    }

    shotCount_++;
    const int pellets = (std::max)(1, wSpec.pelletCount);
    for (int i = 0; i < pellets; ++i) {
        float spreadAngle = 0.0f;
        if (pellets > 1) {
            // 散弾：拡散角内で均等に扇状拡散
            float t = static_cast<float>(i) / static_cast<float>(pellets - 1) - 0.5f;
            spreadAngle = t * wSpec.spreadAngleRad + 0.01f;
        } else {
            // 単発：銃口の微小な上下バラつき＋重力落下を見越したわずかな仰角
            spreadAngle = std::sin(static_cast<float>(shotCount_) * 2.7f) * wSpec.spreadAngleRad + 0.015f;
        }

        Vector2 finalDir = { static_cast<float>(player->GetMoveDirection()), std::tan(spreadAngle) };
        finalDir = Normalize(finalDir);

        Projectile::ProjectileSpawnParam param;
        param.position = { startProgress, muzzleWorldPos.y };
        param.direction = finalDir;
        param.speed = wSpec.bulletSpeed;

        gameScene->AddProjectile(param, Projectile::ProjectileOwner::Player);
    }
}
