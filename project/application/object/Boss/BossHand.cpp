#include "BossHand.h"
#include "Boss.h"
#include "Collider.h"
#include "DamagePopupManager.h"
#include "ModelManager.h"
#include "Player.h"
#include "Projectile.h"
#include "Scene.h"
#include <algorithm>
#include <cmath>

using namespace F9Engine;

BossHand::BossHand() = default;
BossHand::~BossHand() = default;

void BossHand::InitializeHand(Boss* owner, HandSide side, const Vector3& worldPos, float radius) {
    Enemy::Initialize();

    owner_ = owner;
    side_ = side;
    anchorPosition_ = worldPos;
    isStunned_ = false;
    hitFlashTimer_ = 0.0f;

    // 仮モデル（球体）を共有生成して手パーツとして設定
    ModelManager::GetInstance()->CreateSphereModel("BossHand");

    baseColor_ = (side_ == HandSide::Left)
        ? Vector4{ 0.90f, 0.30f, 0.25f, 1.0f }
        : Vector4{ 0.28f, 0.55f, 0.92f, 1.0f };

    if (Object3d* obj = GetObject3d()) {
        obj->SetCamera(GetCamera());
        obj->SetModel("BossHand");
        obj->SetTexture("resources/white.png");
        obj->SetEnableLighting(true);
        obj->SetModelColor(baseColor_);
        obj->SetScale({ radius, radius, radius });
        obj->SetRotate({ 0.0f, 0.0f, 0.0f });
        obj->SetTranslate(anchorPosition_);
        obj->Update();
    }

    // フェーズ1は静止配置（移動・落下なし）＋当たり判定コライダー設定
    SetStationary(true);
    SetGravityScale(0.0f);
    SetRadius(radius);
    ApplyColliderConfig();
}

void BossHand::Update() {
    const float dt = GetDeltaTime();

    if (hitFlashTimer_ > 0.0f) {
        hitFlashTimer_ = (std::max)(0.0f, hitFlashTimer_ - dt);
    }

    if (Object3d* obj = GetObject3d()) {
        // 被弾時の赤白点滅フィードバック
        if (hitFlashTimer_ > 0.0f) {
            bool flashOn = (static_cast<int>(hitFlashTimer_ / 0.04f) % 2) == 0;
            obj->SetModelColor(flashOn ? Vector4{ 1.0f, 0.95f, 0.85f, 1.0f } : baseColor_);
        } else {
            obj->SetModelColor(baseColor_);
        }

        // フェーズ1は初期位置に静止
        obj->SetTranslate(anchorPosition_);
        obj->Update();
    }

    if (Collider* col = GetCollider()) {
        col->Update();
    }
}

void BossHand::Draw() {
    if (Object3d* obj = GetObject3d()) {
        obj->Draw();
    }
    if (Collider* col = GetCollider()) {
        col->Draw();
    }
}

void BossHand::TriggerHitFeedback(int popupValue) {
    hitFlashTimer_ = 0.24f;

    DamagePopupManager::GetInstance()->AddDamagePopupFromWorld(
        popupValue,
        GetWorldPosition() + Vector3{ 0.0f, GetRadius() + 0.6f, 0.0f },
        GetCamera());
}

void BossHand::OnCollision(GameObject* other) {
    if (!other || IsDead()) {
        return;
    }

    // 1. プレイヤーの攻撃・接触判定
    if (other->GetCategory() == CollisionCategory::kPlayer ||
        other->GetCategory() == CollisionCategory::kPlayerAttack) {
        Player* player = dynamic_cast<Player*>(other);
        if (!player) {
            return;
        }

        // 攻撃ヒット判定
        bool isHitByAttack =
            player->IsAttackHitboxActive() &&
            player->GetAttackCollider() &&
            GetCollider() &&
            player->GetAttackCollider()->Intersects(*GetCollider());

        // 手とプレイヤー本体コライダーのめり込み防止（無敵中・攻撃中も含めて押し戻す）
        Vector3 handPos = GetWorldPosition();
        Vector3 playerPos = player->GetWorldPosition();
        Vector3 diff = { playerPos.x - handPos.x, playerPos.y - handPos.y, playerPos.z - handPos.z };
        float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
        float playerRadius = player->GetCollider() ? player->GetCollider()->GetRadius() : 0.5f;
        float minDist = GetRadius() + playerRadius;

        Vector3 railDir = player->GetDirection();
        float dotRail = diff.x * railDir.x + diff.z * railDir.z;
        int pushDir = (dotRail >= 0.0f) ? 1 : -1;

        // プレイヤーが無敵状態のときは押し戻さずすり抜ける
        if (!player->IsInvincible() && distSq < minDist * minDist) {
            float dist = std::sqrt(distSq);
            float penetration = (minDist - dist) + 0.02f;
            player->PushOutAlongRail(static_cast<float>(pushDir) * penetration);
        }

        if (isHitByAttack) {
            if (!player->TryConsumeMeleeHit(this)) {
                return;
            }
            if (Scene* sc = GetScene()) {
                sc->TriggerHitStop(GetConfig().hitFeedback.meleeHitStop);
                sc->RequestCameraShake(GetConfig().hitFeedback.meleeShakeDuration,
                                       GetConfig().hitFeedback.meleeShakeIntensity);
            }
            player->OnAttackHit(this);
            TriggerHitFeedback(GetConfig().hitFeedback.meleeDamagePopup);
            return;
        }

        // 攻撃中でない通常接触は、プレイヤーが無敵でないときのみノックバック＆ダメージを発生
        if (other->GetCategory() == CollisionCategory::kPlayer && CanDamagePlayer()) {
            player->TryReceiveEnemyAttack(pushDir);
        }
        return;
    }

    // 2. プレイヤー弾・ロケットパンチ命中判定
    if (other->GetCategory() == CollisionCategory::kPlayerProjectile) {
        if (auto* proj = dynamic_cast<Projectile*>(other)) {
            if (proj->GetOwner() == Projectile::ProjectileOwner::Player) {
                if (Scene* sc = GetScene()) {
                    if (proj->IsRocketPunch()) {
                        sc->TriggerHitStop(GetConfig().hitFeedback.rocketPunchHitStop);
                        sc->RequestCameraShake(GetConfig().hitFeedback.rocketPunchShakeDuration,
                                               GetConfig().hitFeedback.rocketPunchShakeIntensity);
                    }
                }
                TriggerHitFeedback(proj->GetDamagePopupValue());
            }
        }
    }
}
