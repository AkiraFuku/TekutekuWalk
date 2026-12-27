#include "Boss.h"
#include "Camera.h"
#include "Collider.h"
#include "GameScene.h"
#include "ModelManager.h"
#include "Player.h"
#include "RailPath.h"
#include <algorithm>
#include <cmath>
#include <numbers>

using namespace F9Engine;

namespace {
float LerpAngle(float current, float target, float t) {
    const float twoPi = 2.0f * std::numbers::pi_v<float>;
    float diff = std::fmod(target - current, twoPi);
    if (diff > std::numbers::pi_v<float>) {
        diff -= twoPi;
    } else if (diff < -std::numbers::pi_v<float>) {
        diff += twoPi;
    }
    return current + diff * std::clamp(t, 0.0f, 1.0f);
}
} // namespace

Boss::Boss() = default;
Boss::~Boss() = default;

void Boss::InitPhaseTable() {
    // Phase 1 (HP 3/3): 導入 - ゆっくり周回・CannonEnemy中心・開放長め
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
    hp_ = maxHP_;
    battlePhase_ = BattlePhase::Phase1;
    isDefeatFinished_ = false;
    pendingSpawns_.clear();
    spawnPoolCursor_ = 0;

    InitPhaseTable();

    // 初期向きをプレイヤー方向へ合わせる
    if (gameScene_ && gameScene_->GetPlayer()) {
        Vector3 toPlayer = gameScene_->GetPlayer()->GetWorldPosition() - centerPosition_;
        if (std::abs(toPlayer.x) > 0.001f || std::abs(toPlayer.z) > 0.001f) {
            currentYaw_ = std::atan2(toPlayer.x, toPlayer.z);
        }
    }

    // 本体用の仮モデル（球体）を生成
    ModelManager::GetInstance()->CreateSphereModel("BossBody");

    bodyObject_ = std::make_unique<Object3d>();
    bodyObject_->Initialize();
    bodyObject_->SetModel("BossBody");
    bodyObject_->SetTexture("resources/white.png");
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
    if (!gameScene_ || pendingSpawns_.empty()) {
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
    // フェーズ3ではHP減少とカバー閉じ・手復帰のフックまで実装（フェーズ4で本体接近・戦闘フェーズ遷移・撃破演出を完成）
    hp_ = (std::max)(0, hp_ - damage);
    if (leftHand_) {
        leftHand_->ForceRecover();
    }
    if (rightHand_) {
        rightHand_->ForceRecover();
    }
    if (clothCover_) {
        clothCover_->SetOpen(false);
    }
    if (weakPoint_) {
        weakPoint_->SetExposed(false);
    }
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
    // 手からの敵スポーン要求を安全に処理
    ProcessPendingMinionSpawns();

    // プレイヤー方向へ緩やかにY軸回転（円形ステージのどこからでも弱点と布カバーが正面を向く）
    if (gameScene_ && gameScene_->GetPlayer()) {
        Vector3 toPlayer = gameScene_->GetPlayer()->GetWorldPosition() - centerPosition_;
        if (std::abs(toPlayer.x) > 0.001f || std::abs(toPlayer.z) > 0.001f) {
            float targetYaw = std::atan2(toPlayer.x, toPlayer.z);
            currentYaw_ = LerpAngle(currentYaw_, targetYaw, turnSpeed_ * deltaTime);
        }
    }

    const bool shouldExpose = IsAnyHandStunned();
    const Vector3 frontDir = { std::sin(currentYaw_), 0.0f, std::cos(currentYaw_) };

    if (bodyObject_) {
        bodyObject_->SetModelColor(shouldExpose ? exposedBodyColor_ : bodyColor_);
        bodyObject_->SetRotate({ 0.0f, currentYaw_, 0.0f });
        bodyObject_->SetTranslate(position_);
        bodyObject_->Update();
    }
    if (Collider* col = GetCollider()) {
        col->Update();
    }

    // 弱点の位置・露出状態を同期
    if (weakPoint_) {
        Vector3 weakPos = {
            position_.x + frontDir.x * weakOffsetDist_,
            position_.y,
            position_.z + frontDir.z * weakOffsetDist_
        };
        weakPoint_->SetAnchorPosition(weakPos);
        weakPoint_->SetExposed(shouldExpose);
    }

    // PBD布カバーの位置・向き・開閉状態を更新（本体中心基準で体に沿う）
    if (clothCover_) {
        clothCover_->SetOpen(shouldExpose);
        clothCover_->Update(position_, currentYaw_, deltaTime);
    }
}

void Boss::UpdateMatrix() {
    if (bodyObject_) {
        bodyObject_->Update();
    }
}

void Boss::Draw() {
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
