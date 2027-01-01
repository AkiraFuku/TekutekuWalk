#include "BossWeakPoint.h"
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

BossWeakPoint::BossWeakPoint() = default;
BossWeakPoint::~BossWeakPoint() = default;

void BossWeakPoint::InitializeWeakPoint(Boss* owner, const Vector3& initPos, float radius) {
    Enemy::Initialize();

    owner_ = owner;
    anchorPosition_ = initPos;
    isExposed_ = false;
    pulseTimer_ = 0.0f;
    hitFlashTimer_ = 0.0f;
    hitCooldownTimer_ = 0.0f;

    ModelManager::GetInstance()->CreateSphereModel("BossWeakPoint");

    if (Object3d* obj = GetObject3d()) {
        obj->SetCamera(GetCamera());
        obj->SetModel("BossWeakPoint");
        obj->SetTexture("resources/textures/common/white.png");
        obj->SetEnableLighting(true);
        obj->SetModelColor({ 0.55f, 0.12f, 0.18f, 1.0f });
        obj->SetScale({ radius, radius, radius });
        obj->SetRotate({ 0.0f, 0.0f, 0.0f });
        obj->SetTranslate(anchorPosition_);
        obj->Update();
    }

    SetStationary(true);
    SetGravityScale(0.0f);
    SetRadius(radius);
    ApplyColliderConfig();

    if (Collider* col = GetCollider()) {
        col->Update();
    }
}

void BossWeakPoint::SetExposed(bool exposed) {
    isExposed_ = exposed;
}

void BossWeakPoint::SetVisible(bool visible) {
    isVisible_ = visible;
    if (Object3d* obj = GetObject3d()) {
        obj->SetVisible(visible);
    }
}

void BossWeakPoint::Update() {
    const float dt = GetDeltaTime();
    pulseTimer_ += dt;

    if (hitFlashTimer_ > 0.0f) {
        hitFlashTimer_ = (std::max)(0.0f, hitFlashTimer_ - dt);
    }
    if (hitCooldownTimer_ > 0.0f) {
        hitCooldownTimer_ = (std::max)(0.0f, hitCooldownTimer_ - dt);
    }

    if (Object3d* obj = GetObject3d()) {
        const float r = GetRadius();
        float pulse = isExposed_ ? (1.0f + 0.12f * std::sin(pulseTimer_ * 10.0f)) : 0.92f;
        obj->SetScale({ r * pulse, r * pulse, r * pulse });

        Vector4 color = isExposed_
            ? Vector4{ 1.0f, 0.25f + 0.25f * (0.5f + 0.5f * std::sin(pulseTimer_ * 10.0f)), 0.12f, 1.0f }
            : Vector4{ 0.45f, 0.10f, 0.16f, 1.0f };

        if (hitFlashTimer_ > 0.0f) {
            bool flashOn = (static_cast<int>(hitFlashTimer_ / 0.04f) % 2) == 0;
            if (flashOn) {
                color = { 1.0f, 1.0f, 0.92f, 1.0f };
            }
        }

        obj->SetModelColor(color);
        obj->SetTranslate(anchorPosition_);
        obj->Update();
    }

    if (Collider* col = GetCollider()) {
        col->Update();
    }
}

void BossWeakPoint::Draw() {
    if (!isVisible_) {
        return;
    }
    if (Object3d* obj = GetObject3d()) {
        obj->Draw();
    }
    if (Collider* col = GetCollider()) {
        col->Draw();
    }
}

void BossWeakPoint::OnCollision(GameObject* other) {
    if (!other || !isExposed_ || IsDead() || hitCooldownTimer_ > 0.0f) {
        return;
    }

    // 1. ロケットパンチミサイル命中
    if (other->GetCategory() == CollisionCategory::kPlayerProjectile) {
        if (auto* proj = dynamic_cast<Projectile*>(other)) {
            if (proj->GetOwner() == Projectile::ProjectileOwner::Player && proj->IsRocketPunch()) {
                hitFlashTimer_ = 0.35f;
                hitCooldownTimer_ = 0.50f;
                if (Scene* sc = GetScene()) {
                    sc->TriggerHitStop(0.14f);
                    sc->RequestCameraShake(0.18f, 4.5f);
                }
                DamagePopupManager::GetInstance()->AddDamagePopupFromWorld(
                    300,
                    GetWorldPosition() + Vector3{ 0.0f, GetRadius() + 0.8f, 0.0f },
                    GetCamera());
                if (owner_) {
                    owner_->OnWeakPointHit(1);
                }
            }
        }
        return;
    }

    // 2. プレイヤーの近接攻撃命中（フェーズ4での本体接近時にレール上で直接届く）
    if (other->GetCategory() == CollisionCategory::kPlayer ||
        other->GetCategory() == CollisionCategory::kPlayerAttack) {
        Player* player = dynamic_cast<Player*>(other);
        if (!player) {
            return;
        }
        bool isHitByMelee =
            player->IsAttackHitboxActive() &&
            player->GetAttackCollider() &&
            GetCollider() &&
            player->GetAttackCollider()->Intersects(*GetCollider());

        if (isHitByMelee && player->TryConsumeMeleeHit(this)) {
            hitFlashTimer_ = 0.35f;
            hitCooldownTimer_ = 0.50f;
            if (Scene* sc = GetScene()) {
                sc->TriggerHitStop(0.14f);
                sc->RequestCameraShake(0.18f, 4.5f);
            }
            player->OnAttackHit(this);
            DamagePopupManager::GetInstance()->AddDamagePopupFromWorld(
                300,
                GetWorldPosition() + Vector3{ 0.0f, GetRadius() + 0.8f, 0.0f },
                GetCamera());
            if (owner_) {
                owner_->OnWeakPointHit(1);
            }
        }
    }
}
