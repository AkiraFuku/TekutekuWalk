#include "BossHand.h"
#include "Boss.h"
#include "Collider.h"
#include "DamagePopupManager.h"
#include "ModelManager.h"
#include "Player.h"
#include "Projectile.h"
#include "RailMover.h"
#include "RailPath.h"
#include "Scene.h"
#include <algorithm>
#include <cmath>

using namespace F9Engine;

BossHand::BossHand() = default;
BossHand::~BossHand() = default;

void BossHand::InitializeHand(Boss* owner, HandSide side, RailPath* rail, float initRailRatio, float heightY, float radius) {
    Enemy::Initialize();
    if (rail) {
        SetRail(rail);
    }

    owner_ = owner;
    side_ = side;
    handState_ = HandState::Orbiting;
    baseHeightY_ = heightY;
    currentHeightY_ = heightY;
    hitFlashTimer_ = 0.0f;
    damageCooldownTimer_ = 0.0f;
    bobbingTimer_ = (side_ == HandSide::Left) ? 0.0f : 3.14159f;

    // 初期レール距離を計算
    if (RailMover* mover = GetRailMover()) {
        if (const RailPath* path = mover->GetRailPath()) {
            float totalLen = path->GetTotalLength();
            if (totalLen > 0.001f) {
                orbitDistance_ = std::fmod(totalLen * initRailRatio, totalLen);
                if (orbitDistance_ < 0.0f) {
                    orbitDistance_ += totalLen;
                }
            }
        }
    }

    // 右手・左手で初回スポーンタイミングをずらして同時湧きを防ぐ
    spawnTimer_ = (side_ == HandSide::Left) ? 2.2f : 5.2f;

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
    }

    SetStationary(false);
    SetGravityScale(0.0f);
    SetRadius(radius);
    ApplyColliderConfig();

    UpdatePositionFromOrbit(0.0f);
    if (Collider* col = GetCollider()) {
        col->Update();
    }
}

void BossHand::ApplyPhaseParams(const BossPhaseParams& params, bool resetState) {
    orbitSpeed_ = params.handOrbitSpeed;
    maxHandHP_ = params.handStunHP;
    stunDuration_ = params.stunDuration;
    spawnInterval_ = params.spawnInterval;

    if (resetState) {
        handHP_ = maxHandHP_;
        handState_ = HandState::Orbiting;
        stunTimer_ = 0.0f;
        recoverTimer_ = 0.0f;
        spawnAnimTimer_ = 0.0f;
        hasSpawnedThisCycle_ = false;
        spawnTimer_ = (side_ == HandSide::Left) ? 2.0f : (spawnInterval_ * 0.55f);
    }
}

void BossHand::ForceRecover() {
    handHP_ = maxHandHP_;
    stunTimer_ = 0.0f;
    if (handState_ == HandState::Stunned) {
        handState_ = HandState::Recovering;
        recoverTimer_ = recoverDuration_;
    } else {
        handState_ = HandState::Orbiting;
    }
}

void BossHand::UpdatePositionFromOrbit(float yOffset) {
    RailMover* mover = GetRailMover();
    if (mover) {
        if (const RailPath* path = mover->GetRailPath()) {
            float totalLen = path->GetTotalLength();
            if (totalLen > 0.001f) {
                orbitDistance_ = std::fmod(orbitDistance_, totalLen);
                if (orbitDistance_ < 0.0f) {
                    orbitDistance_ += totalLen;
                }
                float t = path->GetTFromDistance(orbitDistance_);
                mover->SetProgress(t);
                Vector3 railPos = path->GetPosition(t);
                currentPosition_ = { railPos.x, currentHeightY_ + yOffset, railPos.z };
            }
        }
    }

    if (Object3d* obj = GetObject3d()) {
        obj->SetTranslate(currentPosition_);
        obj->Update();
    }
}

void BossHand::Update() {
    const float dt = GetDeltaTime();

    if (hitFlashTimer_ > 0.0f) {
        hitFlashTimer_ = (std::max)(0.0f, hitFlashTimer_ - dt);
    }
    if (damageCooldownTimer_ > 0.0f) {
        damageCooldownTimer_ = (std::max)(0.0f, damageCooldownTimer_ - dt);
    }

    bobbingTimer_ += dt * 3.5f;
    float yOffset = 0.0f;

    switch (handState_) {
    case HandState::Orbiting: {
        // 円形レール上を周回移動
        orbitDistance_ += orbitDirection_ * orbitSpeed_ * dt;
        currentHeightY_ = baseHeightY_;
        yOffset = std::sin(bobbingTimer_) * 0.08f;

        // 敵スポーンタイマー更新
        spawnTimer_ -= dt;
        if (spawnTimer_ <= 0.0f) {
            if (owner_ && owner_->CanSpawnMoreMinions()) {
                handState_ = HandState::Spawning;
                spawnAnimTimer_ = 0.0f;
                hasSpawnedThisCycle_ = false;
            } else {
                // 上限に達している場合は少し待ってから再チェック
                spawnTimer_ = 1.0f;
            }
        }
        break;
    }

    case HandState::Spawning: {
        // 減速しながら溜め演出→中盤で敵をスポーン要求
        orbitDistance_ += orbitDirection_ * (orbitSpeed_ * 0.25f) * dt;
        spawnAnimTimer_ += dt;
        float progress = std::clamp(spawnAnimTimer_ / (std::max)(0.01f, spawnAnimDuration_), 0.0f, 1.0f);
        yOffset = std::sin(progress * 3.14159f) * 0.35f;

        if (!hasSpawnedThisCycle_ && progress >= 0.55f) {
            hasSpawnedThisCycle_ = true;
            if (owner_) {
                float currentT = 0.0f;
                if (RailMover* mover = GetRailMover()) {
                    if (const RailPath* path = mover->GetRailPath()) {
                        currentT = path->GetTFromDistance(orbitDistance_);
                    }
                }
                owner_->RequestMinionSpawn(currentT, baseHeightY_);
            }
        }

        if (spawnAnimTimer_ >= spawnAnimDuration_) {
            spawnTimer_ = spawnInterval_;
            handState_ = HandState::Orbiting;
        }
        break;
    }

    case HandState::Stunned: {
        // スタン中：移動停止・地面寄りに沈んで小刻みに振動
        float targetStunY = (std::max)(0.55f, baseHeightY_ - 0.35f);
        currentHeightY_ += (targetStunY - currentHeightY_) * (std::min)(1.0f, dt * 10.0f);
        yOffset = std::sin(stunTimer_ * 32.0f) * 0.03f;

        stunTimer_ -= dt;
        if (stunTimer_ <= 0.0f) {
            handHP_ = maxHandHP_;
            handState_ = HandState::Recovering;
            recoverTimer_ = recoverDuration_;
        }
        break;
    }

    case HandState::Recovering: {
        // スタン復帰：元の高さへ戻って周回再開
        recoverTimer_ -= dt;
        float t = 1.0f - std::clamp(recoverTimer_ / (std::max)(0.01f, recoverDuration_), 0.0f, 1.0f);
        float stunY = (std::max)(0.55f, baseHeightY_ - 0.35f);
        currentHeightY_ = stunY + (baseHeightY_ - stunY) * t;

        if (recoverTimer_ <= 0.0f) {
            currentHeightY_ = baseHeightY_;
            handState_ = HandState::Orbiting;
            if (owner_) {
                owner_->OnHandRecovered(side_);
            }
        }
        break;
    }
    }

    UpdatePositionFromOrbit(yOffset);
    UpdateVisual(dt);

    if (Collider* col = GetCollider()) {
        col->Update();
    }
}

void BossHand::UpdateVisual(float dt) {
    (void)dt;
    Object3d* obj = GetObject3d();
    if (!obj) {
        return;
    }

    const float r = GetRadius();
    Vector3 scale = { r, r, r };
    Vector4 color = baseColor_;

    if (handState_ == HandState::Spawning) {
        float p = std::clamp(spawnAnimTimer_ / (std::max)(0.01f, spawnAnimDuration_), 0.0f, 1.0f);
        float pulse = 1.0f + 0.22f * std::sin(p * 3.14159f);
        scale = { r * pulse, r * (2.0f - pulse), r * pulse };
        color = { 1.0f, 0.78f, 0.22f, 1.0f }; // スポーン予兆のオレンジ発光
    } else if (handState_ == HandState::Stunned) {
        // スタン中：少し潰れて黄〜灰の点滅（終了直前は速く点滅して復帰予兆）
        scale = { r * 1.12f, r * 0.76f, r * 1.12f };
        float blinkFreq = (stunTimer_ < 2.0f) ? 16.0f : 6.0f;
        bool blink = (static_cast<int>(stunTimer_ * blinkFreq) % 2) == 0;
        color = blink
            ? Vector4{ 0.95f, 0.88f, 0.25f, 1.0f }
            : Vector4{ 0.45f, 0.45f, 0.50f, 1.0f };
    }

    // 被弾フラッシュは最優先
    if (hitFlashTimer_ > 0.0f) {
        bool flashOn = (static_cast<int>(hitFlashTimer_ / 0.04f) % 2) == 0;
        if (flashOn) {
            color = { 1.0f, 0.96f, 0.88f, 1.0f };
        }
    }

    obj->SetScale(scale);
    obj->SetModelColor(color);
    obj->Update();
}

void BossHand::Draw() {
    if (Object3d* obj = GetObject3d()) {
        obj->Draw();
    }
    if (Collider* col = GetCollider()) {
        col->Draw();
    }
}

void BossHand::EnterStun() {
    handState_ = HandState::Stunned;
    stunTimer_ = stunDuration_;
    handHP_ = 0;

    if (Scene* sc = GetScene()) {
        sc->TriggerHitStop(0.12f);
        sc->RequestCameraShake(0.14f, 3.5f);
    }

    if (owner_) {
        owner_->OnHandStunned(side_);
    }
}

void BossHand::ApplyHandDamage(int damage, int popupValue) {
    hitFlashTimer_ = 0.24f;

    DamagePopupManager::GetInstance()->AddDamagePopupFromWorld(
        popupValue,
        GetWorldPosition() + Vector3{ 0.0f, GetRadius() + 0.6f, 0.0f },
        GetCamera());

    if (handState_ == HandState::Stunned || handState_ == HandState::Recovering) {
        return;
    }

    handHP_ = (std::max)(0, handHP_ - damage);
    if (handHP_ <= 0) {
        EnterStun();
    }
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

        // 手とプレイヤー本体コライダーのめり込み防止（無敵状態のときはすり抜ける）
        Vector3 handPos = GetWorldPosition();
        Vector3 playerPos = player->GetWorldPosition();
        Vector3 diff = { playerPos.x - handPos.x, playerPos.y - handPos.y, playerPos.z - handPos.z };
        float distSq = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
        float playerRadius = player->GetCollider() ? player->GetCollider()->GetRadius() : 0.5f;
        float minDist = GetRadius() + playerRadius;

        Vector3 railDir = player->GetDirection();
        float dotRail = diff.x * railDir.x + diff.z * railDir.z;
        int pushDir = (dotRail >= 0.0f) ? 1 : -1;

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
            // 近接攻撃はスタン値2ダメージ
            ApplyHandDamage(2, GetConfig().hitFeedback.meleeDamagePopup);
            return;
        }

        // スタン中・復帰中は接触ダメージを与えない
        if (handState_ == HandState::Stunned || handState_ == HandState::Recovering) {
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
                int dmg = proj->IsRocketPunch() ? maxHandHP_ : (std::max)(1, proj->GetDamage());
                ApplyHandDamage(dmg, proj->GetDamagePopupValue());
            }
        }
    }
}
