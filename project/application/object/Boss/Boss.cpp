#include "Boss.h"
#include "Camera.h"
#include "Collider.h"
#include "EditorManager.h"
#include "GameScene.h"
#include "GpuParticleManager.h"
#include "JsonManager.h"
#include "ModelManager.h"
#include "Player.h"
#include "RailPath.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#ifdef USE_IMGUI
#include "imgui.h"
#endif

using namespace F9Engine;

namespace {
float WrapAngleDiff(float diff) {
    const float twoPi = 2.0f * std::numbers::pi_v<float>;
    diff = std::fmod(diff, twoPi);
    if (diff > std::numbers::pi_v<float>) {
        diff -= twoPi;
    } else if (diff < -std::numbers::pi_v<float>) {
        diff += twoPi;
    }
    return diff;
}

float LerpAngle(float current, float target, float t) {
    return current + WrapAngleDiff(target - current) * std::clamp(t, 0.0f, 1.0f);
}

float EaseInOutCubic(float t) {
    float x = std::clamp(t, 0.0f, 1.0f);
    return (x < 0.5f)
        ? (4.0f * x * x * x)
        : (1.0f - std::pow(-2.0f * x + 2.0f, 3.0f) * 0.5f);
}
} // namespace

Boss::Boss() = default;
Boss::~Boss() = default;

void Boss::InitPhaseTable() {
    // Phase 1 (HP 3/3): 導入 - ゆっくり周回・CannonEnemy中心
    phaseTable_[0].handOrbitSpeed = 4.2f;
    phaseTable_[0].handStunHP = 4;
    phaseTable_[0].stunDuration = 8.0f;
    phaseTable_[0].spawnInterval = 6.5f;
    phaseTable_[0].maxMinions = 2;
    phaseTable_[0].spawnPool = { Enemy::EnemyType::Cannon };

    // Phase 2 (HP 2/3): 激化 - 速度アップ・妨害敵追加
    phaseTable_[1].handOrbitSpeed = 5.8f;
    phaseTable_[1].handStunHP = 6;
    phaseTable_[1].stunDuration = 6.5f;
    phaseTable_[1].spawnInterval = 5.2f;
    phaseTable_[1].maxMinions = 3;
    phaseTable_[1].spawnPool = {
        Enemy::EnemyType::Cannon,
        Enemy::EnemyType::Bound,
        Enemy::EnemyType::Melee
    };

    // Phase 3 (HP 1/3): 最終 - 高速周回・スポーン短縮
    phaseTable_[2].handOrbitSpeed = 7.0f;
    phaseTable_[2].handStunHP = 8;
    phaseTable_[2].stunDuration = 5.5f;
    phaseTable_[2].spawnInterval = 4.2f;
    phaseTable_[2].maxMinions = 4;
    phaseTable_[2].spawnPool = {
        Enemy::EnemyType::Cannon,
        Enemy::EnemyType::Chase,
        Enemy::EnemyType::Hover,
        Enemy::EnemyType::Melee
    };
}

void Boss::Initialize(GameScene* gameScene, Camera* camera) {
    gameScene_ = gameScene;
    camera_ = camera;
    position_ = centerPosition_;
    currentYaw_ = 0.0f;
    approachYaw_ = 0.0f;
    approachRatio_ = 0.0f;
    wasExposed_ = false;
    hp_ = maxHP_;
    battlePhase_ = BattlePhase::Phase1;
    phaseTransitionTimer_ = 0.0f;
    isDefeating_ = false;
    isDefeatFinished_ = false;
    defeatTimer_ = 0.0f;
    defeatExplosionTimer_ = 0.0f;
    defeatExplosionCount_ = 0;
    pendingSpawns_.clear();
    spawnPoolCursor_ = 0;

    InitPhaseTable();
    LoadConfig();
    hp_ = maxHP_;
    position_ = centerPosition_;

    // ステージレールから円形リングの半径を自動取得（ring_island=16m, stage2=20m 等に対応）
    railRadius_ = 16.0f;
    if (gameScene_) {
        if (RailPath* stageRail = gameScene_->GetStageRaill()) {
            if (stageRail->GetPointCount() >= 2) {
                Vector3 p0 = stageRail->GetPosition(0.0f);
                float dx = p0.x - centerPosition_.x;
                float dz = p0.z - centerPosition_.z;
                float r = std::sqrt(dx * dx + dz * dz);
                if (r > 5.0f) {
                    railRadius_ = r;
                }
            }
        }
    }

    // 初期向きをプレイヤー方向へ合わせる
    if (gameScene_ && gameScene_->GetPlayer()) {
        Vector3 toPlayer = gameScene_->GetPlayer()->GetWorldPosition() - centerPosition_;
        if (std::abs(toPlayer.x) > 0.001f || std::abs(toPlayer.z) > 0.001f) {
            currentYaw_ = std::atan2(toPlayer.x, toPlayer.z);
            approachYaw_ = currentYaw_;
        }
    }

    // 本体用の仮モデル（球体）を生成
    ModelManager::GetInstance()->CreateSphereModel("BossBody");

    bodyObject_ = std::make_unique<Object3d>();
    bodyObject_->Initialize();
    bodyObject_->SetModel("BossBody");
    bodyObject_->SetTexture("resources/textures/common/white.png");
    bodyObject_->SetEnableLighting(true);
    bodyObject_->SetModelColor(bodyColor_);
    bodyObject_->SetScale(bodyScale_);
    bodyObject_->SetRotate({ 0.0f, currentYaw_, 0.0f });
    bodyObject_->SetTranslate(position_);
    bodyObject_->SetCamera(camera_);
    bodyObject_->Update();

    // 本体コライダーを設定
    auto collider = std::make_unique<Collider>();
    collider->Initialize(this, bodyRadius_);
    SetCollider(std::move(collider));

    // 弱点パーツを生成（カバーが閉じている間はロックオン不可）
    weakPoint_ = SpawnWeakPoint();

    // 弱点前面を覆う PBD 布カバーを生成（本体中心基準で本体球＋弱点球に沿わせる）
    clothCover_ = std::make_unique<BossClothCover>();
    clothCover_->Initialize(camera_, (std::max)(bodyScale_.x, bodyScale_.y), weakOffsetDist_, weakRadius_);
    clothCover_->Update(position_, currentYaw_, 1.0f / 60.0f);

    // 円形ステージ上に左手・右手を180度対向で配置
    leftHand_ = SpawnHand(BossHand::HandSide::Left, leftHandRailRatio_);
    rightHand_ = SpawnHand(BossHand::HandSide::Right, rightHandRailRatio_);

    const BossPhaseParams& p1 = phaseTable_[static_cast<size_t>(battlePhase_)];
    if (leftHand_) {
        leftHand_->ApplyPhaseParams(p1, true);
    }
    if (rightHand_) {
        rightHand_->ApplyPhaseParams(p1, true);
    }
}

BossHand* Boss::SpawnHand(BossHand::HandSide side, float railRatio) {
    if (!gameScene_) {
        return nullptr;
    }

    RailPath* stageRail = gameScene_->GetStageRaill();

    auto hand = std::make_unique<BossHand>();
    hand->SetScene(gameScene_);
    hand->SetCamera(camera_);

    hand->InitializeHand(this, side, stageRail, railRatio, handHeightY_, handRadius_);

    BossHand* rawPtr = hand.get();
    gameScene_->AddCustomEnemy(std::move(hand));
    return rawPtr;
}

BossWeakPoint* Boss::SpawnWeakPoint() {
    if (!gameScene_) {
        return nullptr;
    }

    Vector3 frontDir = { std::sin(currentYaw_), 0.0f, std::cos(currentYaw_) };
    Vector3 weakPos = {
        position_.x + frontDir.x * weakOffsetDist_,
        position_.y,
        position_.z + frontDir.z * weakOffsetDist_
    };

    auto wp = std::make_unique<BossWeakPoint>();
    wp->SetScene(gameScene_);
    wp->SetCamera(camera_);
    wp->InitializeWeakPoint(this, weakPos, weakRadius_);

    BossWeakPoint* rawPtr = wp.get();
    gameScene_->AddCustomEnemy(std::move(wp));
    return rawPtr;
}

int Boss::CountAliveMinions(int* outCannonCount) const {
    if (outCannonCount) {
        *outCannonCount = 0;
    }
    if (!gameScene_) {
        return 0;
    }

    int count = 0;
    for (const auto& enemyPtr : gameScene_->GetEnemies()) {
        const Enemy* enemy = enemyPtr.get();
        if (!enemy || enemy->IsDead() || enemy->IsDeathFinished()) {
            continue;
        }
        // ボス自身のパーツ（手・弱点）は雑魚カウントから除外
        if (enemy == leftHand_ || enemy == rightHand_ || enemy == weakPoint_) {
            continue;
        }
        ++count;
        if (outCannonCount && enemy->GetEnemyType() == Enemy::EnemyType::Cannon) {
            ++(*outCannonCount);
        }
    }
    return count;
}

bool Boss::CanSpawnMoreMinions() const {
    if (isDefeating_ || isDefeatFinished_) {
        return false;
    }
    const BossPhaseParams& params = phaseTable_[static_cast<size_t>(battlePhase_)];
    int aliveMinions = CountAliveMinions();
    int totalPlanned = aliveMinions + static_cast<int>(pendingSpawns_.size());
    return totalPlanned < params.maxMinions;
}

Enemy::EnemyType Boss::ChooseNextMinionType() const {
    const BossPhaseParams& params = phaseTable_[static_cast<size_t>(battlePhase_)];
    int cannonCount = 0;
    CountAliveMinions(&cannonCount);

    // ロケットパンチ供給用の CannonEnemy が1体もいなければ優先的に生成
    if (cannonCount == 0) {
        return Enemy::EnemyType::Cannon;
    }

    if (params.spawnPool.empty()) {
        return Enemy::EnemyType::Cannon;
    }

    Enemy::EnemyType type = params.spawnPool[spawnPoolCursor_ % params.spawnPool.size()];
    ++spawnPoolCursor_;
    return type;
}

void Boss::RequestMinionSpawn(float railT, float worldY) {
    if (!CanSpawnMoreMinions()) {
        return;
    }
    pendingSpawns_.push_back({ railT, worldY });
}

void Boss::ProcessPendingMinionSpawns() {
    if (!gameScene_ || pendingSpawns_.empty() || isDefeating_ || isDefeatFinished_) {
        pendingSpawns_.clear();
        return;
    }

    // PlayPhaseのenemies_ループ完了後に安全なタイミングでAddEnemyを実行
    for (const auto& req : pendingSpawns_) {
        const BossPhaseParams& params = phaseTable_[static_cast<size_t>(battlePhase_)];
        if (CountAliveMinions() >= params.maxMinions) {
            break;
        }
        Enemy::EnemyType spawnType = ChooseNextMinionType();
        gameScene_->AddEnemy({ req.railT, req.worldY }, spawnType);
    }
    pendingSpawns_.clear();
}

void Boss::OnHandStunned(BossHand::HandSide side) {
    (void)side;
    if (isDefeating_ || isDefeatFinished_) {
        return;
    }
    if (clothCover_) {
        clothCover_->SetOpen(true);
    }
    if (weakPoint_) {
        weakPoint_->SetExposed(true);
    }
}

void Boss::OnHandRecovered(BossHand::HandSide side) {
    (void)side;
    bool stillExposed = IsAnyHandStunned();
    if (clothCover_) {
        clothCover_->SetOpen(stillExposed);
    }
    if (weakPoint_) {
        weakPoint_->SetExposed(stillExposed);
    }
}

void Boss::OnWeakPointHit(int damage) {
    if (isDefeating_ || isDefeatFinished_) {
        return;
    }

    hp_ = (std::max)(0, hp_ - damage);

    if (hp_ <= 0) {
        StartDefeatSequence();
        return;
    }

    // 残HPに応じて次の戦闘フェーズへ移行 (HP 2 -> Phase2, HP 1 -> Phase3)
    BattlePhase nextPhase = (hp_ == 2) ? BattlePhase::Phase2 : BattlePhase::Phase3;
    EnterBattlePhase(nextPhase);
}

void Boss::EnterBattlePhase(BattlePhase nextPhase) {
    battlePhase_ = nextPhase;
    phaseTransitionTimer_ = 0.85f;

    const BossPhaseParams& params = phaseTable_[static_cast<size_t>(battlePhase_)];

    // カバーを閉じ・弱点を保護し・両手に新フェーズパラメータを適用して復帰
    if (clothCover_) {
        clothCover_->SetOpen(false);
    }
    if (weakPoint_) {
        weakPoint_->SetExposed(false);
    }
    if (leftHand_) {
        leftHand_->ApplyPhaseParams(params, false);
        leftHand_->ForceRecover();
    }
    if (rightHand_) {
        rightHand_->ApplyPhaseParams(params, false);
        rightHand_->ForceRecover();
    }

    // フェーズ移行の怒り演出（強カメラシェイク＋パーティクル）
    if (gameScene_) {
        gameScene_->RequestCameraShake(0.32f, 5.0f);
    }
    GpuParticleManager::GetInstance()->Emit("EnemyDefeat", position_);
}

void Boss::ClearAllMinions() {
    if (!gameScene_) {
        return;
    }
    for (const auto& enemyPtr : gameScene_->GetEnemies()) {
        Enemy* enemy = enemyPtr.get();
        if (!enemy || enemy->IsDead() || enemy->IsDeathFinished()) {
            continue;
        }
        if (enemy == leftHand_ || enemy == rightHand_ || enemy == weakPoint_) {
            continue;
        }
        enemy->TakeDamage(1.0f, true);
    }
}

void Boss::StartDefeatSequence() {
    isDefeating_ = true;
    isDefeatFinished_ = false;
    defeatTimer_ = 0.0f;
    defeatExplosionTimer_ = 0.0f;
    defeatExplosionCount_ = 0;
    defeatStartPos_ = position_;
    pendingSpawns_.clear();

    // 弱点・布・両手を撃破演出モードへ移行（ロックオン・攻撃判定を停止）
    if (weakPoint_) {
        weakPoint_->SetExposed(false);
    }
    if (clothCover_) {
        clothCover_->SetOpen(true);
    }
    if (leftHand_) {
        leftHand_->SetDefeatedMode(true);
    }
    if (rightHand_) {
        rightHand_->SetDefeatedMode(true);
    }

    // 残っている雑魚敵を一掃
    ClearAllMinions();

    // 撃破直後は攻撃ヒット時のシェイクが収まるのを待つため、追加のシェイクや爆発は入れず「間（タメ）」を作る
}

void Boss::UpdateDefeatSequence(float dt) {
    defeatTimer_ += dt;

    // ── ステップ1：撃破直後の「間（タメ）」（攻撃ヒット時のシェイクと重ならないように静止・静かに点滅） ──
    if (defeatTimer_ < defeatPreDelay_) {
        if (bodyObject_) {
            bool flash = (static_cast<int>(defeatTimer_ / 0.14f) % 2) == 0;
            bodyObject_->SetModelColor(flash
                ? Vector4{ 1.0f, 0.94f, 0.88f, 1.0f }
                : Vector4{ 0.78f, 0.16f, 0.22f, 1.0f });
            bodyObject_->SetScale(bodyScale_);
            bodyObject_->SetRotate({ 0.0f, currentYaw_, 0.0f });
            bodyObject_->SetTranslate(defeatStartPos_);
            bodyObject_->Update();
        }
        if (clothCover_) {
            clothCover_->Update(defeatStartPos_, currentYaw_, dt);
        }
        return;
    }

    // ── ステップ2：タメ終了後、連続爆発＆沈み込み消滅演出 ──
    const float animElapsed = defeatTimer_ - defeatPreDelay_;
    float progress = std::clamp(animElapsed / (std::max)(0.01f, defeatDuration_), 0.0f, 1.0f);

    // 振動＋後半にかけて沈み込み＆縮小
    float shakeAmp = 0.18f + 0.32f * progress;
    float shakeX = std::sin(animElapsed * 48.0f) * shakeAmp;
    float shakeZ = std::cos(animElapsed * 43.0f) * shakeAmp;
    float sinkY = -progress * progress * 3.5f;
    position_ = {
        defeatStartPos_.x + shakeX,
        defeatStartPos_.y + sinkY,
        defeatStartPos_.z + shakeZ
    };

    float shrink = (progress < 0.65f)
        ? (1.0f + 0.06f * std::sin(animElapsed * 24.0f))
        : (std::max)(0.05f, 1.0f - (progress - 0.65f) / 0.35f);

    if (bodyObject_) {
        bool flash = (static_cast<int>(animElapsed / 0.07f) % 2) == 0;
        bodyObject_->SetModelColor(flash
            ? Vector4{ 1.0f, 0.96f, 0.88f, 1.0f }
            : Vector4{ 0.95f, 0.22f, 0.14f, 1.0f });
        bodyObject_->SetScale({
            bodyScale_.x * shrink,
            bodyScale_.y * shrink,
            bodyScale_.z * shrink
        });
        bodyObject_->SetRotate({ progress * 0.4f, currentYaw_ + animElapsed * 2.2f, 0.0f });
        bodyObject_->SetTranslate(position_);
        bodyObject_->Update();
    }

    if (clothCover_) {
        clothCover_->Update(position_, currentYaw_, dt);
    }

    // 連続爆発パーティクル＋見やすい強さのカメラシェイク
    defeatExplosionTimer_ -= dt;
    if (defeatExplosionTimer_ <= 0.0f) {
        defeatExplosionTimer_ = 0.28f;
        float angle = static_cast<float>(defeatExplosionCount_) * 1.7f;
        Vector3 offset = {
            std::cos(angle) * 2.2f,
            std::sin(angle * 1.3f) * 1.8f,
            std::sin(angle) * 2.2f
        };
        GpuParticleManager::GetInstance()->Emit("EnemyDefeat", position_ + offset);
        if (gameScene_) {
            gameScene_->RequestCameraShake(0.10f, 2.0f);
        }
        ++defeatExplosionCount_;
    }

    // 演出完了：最後の大爆発を出して全パーツを非表示にし、GameSceneへクリア遷移を通知
    if (animElapsed >= defeatDuration_) {
        for (int i = 0; i < 6; ++i) {
            float a = static_cast<float>(i) * (std::numbers::pi_v<float> / 3.0f);
            Vector3 burstPos = position_ + Vector3{ std::cos(a) * 2.6f, 0.8f, std::sin(a) * 2.6f };
            GpuParticleManager::GetInstance()->Emit("EnemyDefeat", burstPos);
        }
        if (gameScene_) {
            gameScene_->RequestCameraShake(0.22f, 3.8f);
        }

        if (bodyObject_) {
            bodyObject_->SetVisible(false);
        }
        if (clothCover_) {
            clothCover_->SetVisible(false);
        }
        if (leftHand_) {
            leftHand_->SetVisible(false);
        }
        if (rightHand_) {
            rightHand_->SetVisible(false);
        }
        if (weakPoint_) {
            weakPoint_->SetVisible(false);
        }

        isDefeatFinished_ = true;
    }
}

Vector4 Boss::GetCurrentPhaseBodyColor(bool isExposed) const {
    if (phaseTransitionTimer_ > 0.0f) {
        bool flash = (static_cast<int>(phaseTransitionTimer_ / 0.05f) % 2) == 0;
        if (flash) {
            return { 1.0f, 0.55f, 0.20f, 1.0f };
        }
    }
    if (isExposed) {
        return exposedBodyColor_;
    }
    switch (battlePhase_) {
    case BattlePhase::Phase2:
        return { 0.58f, 0.16f, 0.36f, 1.0f }; // 第2フェーズ：やや赤黒い激昂色
    case BattlePhase::Phase3:
        return { 0.72f, 0.12f, 0.18f, 1.0f }; // 第3フェーズ：深紅の最終形態色
    default:
        return bodyColor_;
    }
}

float Boss::ResolveNonOverlappingApproachYaw(float desiredYaw) const {
    const float minSep = 0.55f; // 約31度（円周上で約8.8m以上離して本体と手の重複を防止）
    float yaw = desiredYaw;
    for (int iter = 0; iter < 4; ++iter) {
        bool adjusted = false;
        const BossHand* hands[2] = { leftHand_, rightHand_ };
        for (const BossHand* hand : hands) {
            if (!hand) continue;
            Vector3 hp = hand->GetWorldPosition() - centerPosition_;
            if (std::abs(hp.x) < 0.001f && std::abs(hp.z) < 0.001f) continue;
            float handYaw = std::atan2(hp.x, hp.z);
            float diff = WrapAngleDiff(yaw - handYaw);
            if (std::abs(diff) < minSep) {
                yaw = handYaw + ((diff >= 0.0f) ? minSep : -minSep);
                adjusted = true;
            }
        }
        if (!adjusted) {
            break;
        }
    }
    return yaw;
}

bool Boss::IsAngleInsideApproachZone(const Vector3& worldPos) const {
    Vector3 rel = worldPos - centerPosition_;
    if (std::abs(rel.x) < 0.001f && std::abs(rel.z) < 0.001f) {
        return false;
    }
    float posYaw = std::atan2(rel.x, rel.z);
    float diff = std::abs(WrapAngleDiff(posYaw - approachYaw_));
    return diff < 0.50f;
}

bool Boss::IsAnyHandStunned() const {
    return (leftHand_ && leftHand_->IsStunned()) ||
           (rightHand_ && rightHand_->IsStunned());
}

void Boss::SetCamera(Camera* camera) {
    camera_ = camera;
    if (bodyObject_) {
        bodyObject_->SetCamera(camera);
    }
    if (clothCover_) {
        clothCover_->SetCamera(camera);
    }
    if (leftHand_) {
        leftHand_->SetCamera(camera);
    }
    if (rightHand_) {
        rightHand_->SetCamera(camera);
    }
    if (weakPoint_) {
        weakPoint_->SetCamera(camera);
    }
}

void Boss::Update(float deltaTime) {
    // 撃破演出中は専用シーケンスのみ実行
    if (isDefeating_) {
        if (!isDefeatFinished_) {
            UpdateDefeatSequence(deltaTime);
        }
        return;
    }

    if (phaseTransitionTimer_ > 0.0f) {
        phaseTransitionTimer_ = (std::max)(0.0f, phaseTransitionTimer_ - deltaTime);
    }

    // 手からの敵スポーン要求を安全に処理
    ProcessPendingMinionSpawns();

    const bool shouldExpose = IsAnyHandStunned();

    // 弱点露出開始の瞬間に、プレイヤーの進行方向側へ少し離れたレール位置を接近目標にセット
    if (shouldExpose && !wasExposed_) {
        if (gameScene_ && gameScene_->GetPlayer()) {
            Player* player = gameScene_->GetPlayer();
            Vector3 toPlayer = player->GetWorldPosition() - centerPosition_;
            if (std::abs(toPlayer.x) > 0.001f || std::abs(toPlayer.z) > 0.001f) {
                float playerYaw = std::atan2(toPlayer.x, toPlayer.z);
                // 円周接線方向（playerYaw増加方向 = (cos, 0, -sin)）とプレイヤー進行方向を比較
                Vector3 yawPlusTangent = { std::cos(playerYaw), 0.0f, -std::sin(playerYaw) };
                Vector3 playerFacing = player->GetDirection() * static_cast<float>(player->GetMoveDirection());
                float dot = yawPlusTangent.x * playerFacing.x + yawPlusTangent.z * playerFacing.z;
                float sign = (dot >= 0.0f) ? 1.0f : -1.0f;
                float offsetAngle = (approachOffsetDist_ / (std::max)(railRadius_, 1.0f)) * sign;
                approachYaw_ = ResolveNonOverlappingApproachYaw(playerYaw + offsetAngle);
            }
        }
    }
    wasExposed_ = shouldExpose;

    // 1. 向き＆接近補間（通常時：中央でプレイヤー方向を向く / 露出時：プレイヤーから少し離れたレール上へゆっくり前進）
    if (shouldExpose) {
        currentYaw_ = LerpAngle(currentYaw_, approachYaw_, turnSpeed_ * 0.9f * deltaTime);
        approachRatio_ = (std::min)(1.0f, approachRatio_ + approachSpeed_ * deltaTime);
    } else {
        if (gameScene_ && gameScene_->GetPlayer()) {
            Vector3 toPlayer = gameScene_->GetPlayer()->GetWorldPosition() - centerPosition_;
            if (std::abs(toPlayer.x) > 0.001f || std::abs(toPlayer.z) > 0.001f) {
                float targetYaw = std::atan2(toPlayer.x, toPlayer.z);
                currentYaw_ = LerpAngle(currentYaw_, targetYaw, turnSpeed_ * deltaTime);
            }
        }
        approachRatio_ = (std::max)(0.0f, approachRatio_ - retreatSpeed_ * deltaTime);
    }

    const float eased = EaseInOutCubic(approachRatio_);
    const Vector3 frontDir = { std::sin(currentYaw_), 0.0f, std::cos(currentYaw_) };

    // 弱点が円形レール上（半径 railRadius_）に突き出すように本体位置を前進補間
    const float maxForwardDist = (std::max)(0.0f, railRadius_ - weakOffsetDist_);
    const float forwardDist = maxForwardDist * eased;
    const float currentBodyY = centerPosition_.y + (railBodyY_ - centerPosition_.y) * eased;

    Vector3 phaseShake = { 0.0f, 0.0f, 0.0f };
    if (phaseTransitionTimer_ > 0.0f) {
        float amp = 0.22f * (phaseTransitionTimer_ / 0.85f);
        phaseShake.x = std::sin(phaseTransitionTimer_ * 65.0f) * amp;
        phaseShake.z = std::cos(phaseTransitionTimer_ * 58.0f) * amp;
    }

    position_ = {
        centerPosition_.x + frontDir.x * forwardDist + phaseShake.x,
        currentBodyY,
        centerPosition_.z + frontDir.z * forwardDist + phaseShake.z
    };

    if (bodyObject_) {
        bodyObject_->SetModelColor(GetCurrentPhaseBodyColor(shouldExpose));
        bodyObject_->SetScale(bodyScale_);
        bodyObject_->SetRotate({ 0.0f, currentYaw_, 0.0f });
        bodyObject_->SetTranslate(position_);
        bodyObject_->Update();
    }
    if (Collider* col = GetCollider()) {
        col->Update();
    }

    // 2. 弱点の位置・露出状態を同期（露出完了時は円形レール上・近接攻撃が届く高さに配置）
    if (weakPoint_) {
        float weakY = centerPosition_.y + (railWeakY_ - centerPosition_.y) * eased;
        Vector3 weakPos = {
            position_.x + frontDir.x * weakOffsetDist_,
            weakY,
            position_.z + frontDir.z * weakOffsetDist_
        };
        weakPoint_->SetAnchorPosition(weakPos);
        weakPoint_->SetExposed(shouldExpose);
    }

    // 3. PBD布カバーの位置・向き・開閉状態を更新（本体中心基準で体に沿う）
    if (clothCover_) {
        const bool clothOpen = clothCoverOverrideEnabled_ ? clothCoverOverrideOpen_ : shouldExpose;
        clothCover_->SetOpen(clothOpen);
        clothCover_->Update(position_, currentYaw_, deltaTime);
    }
}

void Boss::SetClothCoverOverride(bool enabled, bool open) {
    clothCoverOverrideEnabled_ = enabled;
    clothCoverOverrideOpen_ = open;
    if (clothCover_ && enabled) {
        clothCover_->SetOpen(open);
    }
    if (weakPoint_) {
        weakPoint_->SetExposed(enabled ? open : IsAnyHandStunned());
    }
}

void Boss::UpdateMatrix() {
    if (bodyObject_) {
        bodyObject_->Update();
    }
}

void Boss::LoadConfig(const std::string& filePath) {
    auto* jsonMgr = JsonManager::GetInstance();
    if (!jsonMgr || !jsonMgr->Load("BossConfig", filePath)) {
        return;
    }
    const auto& root = jsonMgr->Get("BossConfig");

    if (root.contains("body")) {
        const auto& b = root["body"];
        centerPosition_.y = b.value("centerY", centerPosition_.y);
        if (b.contains("scale") && b["scale"].is_array() && b["scale"].size() >= 3) {
            bodyScale_ = { b["scale"][0].get<float>(), b["scale"][1].get<float>(), b["scale"][2].get<float>() };
        }
        bodyRadius_ = b.value("radius", bodyRadius_);
        turnSpeed_ = b.value("turnSpeed", turnSpeed_);
        weakOffsetDist_ = b.value("weakOffsetDist", weakOffsetDist_);
        weakRadius_ = b.value("weakRadius", weakRadius_);
    }
    if (root.contains("approach")) {
        const auto& a = root["approach"];
        approachSpeed_ = a.value("speed", approachSpeed_);
        retreatSpeed_ = a.value("retreatSpeed", retreatSpeed_);
        approachOffsetDist_ = a.value("offsetDist", approachOffsetDist_);
        railBodyY_ = a.value("railBodyY", railBodyY_);
        railWeakY_ = a.value("railWeakY", railWeakY_);
    }
    if (root.contains("hand")) {
        const auto& h = root["hand"];
        handHeightY_ = h.value("heightY", handHeightY_);
        handRadius_ = h.value("radius", handRadius_);
        leftHandRailRatio_ = h.value("leftInitRailRatio", leftHandRailRatio_);
        rightHandRailRatio_ = h.value("rightInitRailRatio", rightHandRailRatio_);
    }
    if (root.contains("defeat")) {
        const auto& d = root["defeat"];
        maxHP_ = (std::max)(1, d.value("maxHP", maxHP_));
        defeatPreDelay_ = d.value("preDelay", defeatPreDelay_);
        defeatDuration_ = d.value("duration", defeatDuration_);
    }
    if (root.contains("phases") && root["phases"].is_array()) {
        const auto& arr = root["phases"];
        for (size_t i = 0; i < phaseTable_.size() && i < arr.size(); ++i) {
            phaseTable_[i].handOrbitSpeed = arr[i].value("handOrbitSpeed", phaseTable_[i].handOrbitSpeed);
            phaseTable_[i].handStunHP = arr[i].value("handStunHP", phaseTable_[i].handStunHP);
            phaseTable_[i].spawnInterval = arr[i].value("spawnInterval", phaseTable_[i].spawnInterval);
            phaseTable_[i].maxMinions = arr[i].value("maxMinions", phaseTable_[i].maxMinions);
        }
    }
}

void Boss::SaveConfig(const std::string& filePath) {
    nlohmann::json root;
    root["body"] = {
        { "centerY", centerPosition_.y },
        { "scale", { bodyScale_.x, bodyScale_.y, bodyScale_.z } },
        { "radius", bodyRadius_ },
        { "turnSpeed", turnSpeed_ },
        { "weakOffsetDist", weakOffsetDist_ },
        { "weakRadius", weakRadius_ }
    };
    root["approach"] = {
        { "speed", approachSpeed_ },
        { "retreatSpeed", retreatSpeed_ },
        { "offsetDist", approachOffsetDist_ },
        { "railBodyY", railBodyY_ },
        { "railWeakY", railWeakY_ }
    };
    root["hand"] = {
        { "heightY", handHeightY_ },
        { "radius", handRadius_ },
        { "leftInitRailRatio", leftHandRailRatio_ },
        { "rightInitRailRatio", rightHandRailRatio_ }
    };
    root["defeat"] = {
        { "maxHP", maxHP_ },
        { "preDelay", defeatPreDelay_ },
        { "duration", defeatDuration_ }
    };
    nlohmann::json phasesJson = nlohmann::json::array();
    for (size_t i = 0; i < phaseTable_.size(); ++i) {
        phasesJson.push_back({
            { "handOrbitSpeed", phaseTable_[i].handOrbitSpeed },
            { "handStunHP", phaseTable_[i].handStunHP },
            { "spawnInterval", phaseTable_[i].spawnInterval },
            { "maxMinions", phaseTable_[i].maxMinions }
        });
    }
    root["phases"] = phasesJson;

    if (auto* jsonMgr = JsonManager::GetInstance()) {
        jsonMgr->Save(filePath, root);
    }
}

void Boss::ImGuiDrawDebugInfo() {
#ifdef USE_IMGUI
    EditorManager::GetInstance()->RegisterInspectorItem(
        "Boss", "Boss", "Scene Objects",
        [this]() {
            ImGui::Text("HP: %d / %d  (Phase %d)", hp_, maxHP_, static_cast<int>(battlePhase_) + 1);
            ImGui::Text("Exposed: %s  Approach: %.2f", IsAnyHandStunned() ? "Yes" : "No", approachRatio_);
            if (leftHand_) {
                ImGui::Text("LeftHand  HP: %d/%d  Stunned: %s",
                            leftHand_->GetHandHP(), leftHand_->GetMaxHandHP(),
                            leftHand_->IsStunned() ? "Yes" : "No");
            }
            if (rightHand_) {
                ImGui::Text("RightHand HP: %d/%d  Stunned: %s",
                            rightHand_->GetHandHP(), rightHand_->GetMaxHandHP(),
                            rightHand_->IsStunned() ? "Yes" : "No");
            }

            ImGui::Separator();
            if (ImGui::Button("Save boss.json")) {
                SaveConfig();
            }
            ImGui::SameLine();
            if (ImGui::Button("Reload boss.json")) {
                LoadConfig();
                const BossPhaseParams& p = phaseTable_[static_cast<size_t>(battlePhase_)];
                if (leftHand_) leftHand_->ApplyPhaseParams(p, false);
                if (rightHand_) rightHand_->ApplyPhaseParams(p, false);
            }
            ImGui::SameLine();
            if (ImGui::Button("Debug Hit WeakPoint")) {
                OnWeakPointHit(1);
            }

            ImGui::Separator();
            ImGui::Text("--- Approach ---");
            ImGui::SliderFloat("Approach Speed", &approachSpeed_, 0.1f, 3.0f, "%.2f");
            ImGui::SliderFloat("Retreat Speed", &retreatSpeed_, 0.1f, 3.0f, "%.2f");
            ImGui::SliderFloat("Approach Offset Dist", &approachOffsetDist_, 0.0f, 10.0f, "%.1f m");
            ImGui::SliderFloat("Rail Body Y", &railBodyY_, 0.5f, 4.0f, "%.2f");
            ImGui::SliderFloat("Rail Weak Y", &railWeakY_, 0.5f, 3.0f, "%.2f");

            ImGui::Separator();
            ImGui::Text("--- Defeat Sequence ---");
            ImGui::SliderFloat("Defeat PreDelay", &defeatPreDelay_, 0.0f, 2.0f, "%.2f s");
            ImGui::SliderFloat("Defeat Duration", &defeatDuration_, 0.5f, 5.0f, "%.2f s");

            ImGui::Separator();
            ImGui::Text("--- Phase Parameters ---");
            for (int i = 0; i < 3; ++i) {
                ImGui::PushID(i);
                if (ImGui::TreeNode("Phase", "Phase %d", i + 1)) {
                    bool changed = false;
                    changed |= ImGui::SliderFloat("Orbit Speed", &phaseTable_[i].handOrbitSpeed, 1.0f, 15.0f, "%.1f");
                    changed |= ImGui::SliderInt("Hand Stun HP", &phaseTable_[i].handStunHP, 1, 20);
                    changed |= ImGui::SliderFloat("Spawn Interval", &phaseTable_[i].spawnInterval, 1.0f, 15.0f, "%.1f s");
                    changed |= ImGui::SliderInt("Max Minions", &phaseTable_[i].maxMinions, 1, 8);
                    if (changed && static_cast<int>(battlePhase_) == i) {
                        if (leftHand_) leftHand_->ApplyPhaseParams(phaseTable_[i], false);
                        if (rightHand_) rightHand_->ApplyPhaseParams(phaseTable_[i], false);
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
        });
#endif
}

void Boss::Draw() {
    ImGuiDrawDebugInfo();
    if (isDefeatFinished_) {
        return;
    }
    if (bodyObject_) {
        bodyObject_->Draw();
    }
    if (clothCover_) {
        clothCover_->Draw();
    }
    if (Collider* col = GetCollider()) {
        col->Draw();
    }
}

void Boss::OnCollision(GameObject* other) {
    (void)other;
}
