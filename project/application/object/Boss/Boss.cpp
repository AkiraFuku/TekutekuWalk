#include "Boss.h"
#include "Camera.h"
#include "Collider.h"
#include "GameScene.h"
#include "ModelManager.h"
#include "RailPath.h"

using namespace F9Engine;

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
    hp_ = maxHP_;
    battlePhase_ = BattlePhase::Phase1;
    isDefeatFinished_ = false;
    pendingSpawns_.clear();
    spawnPoolCursor_ = 0;

    InitPhaseTable();

    // 本体用の仮モデル（球体）を生成
    ModelManager::GetInstance()->CreateSphereModel("BossBody");

    bodyObject_ = std::make_unique<Object3d>();
    bodyObject_->Initialize();
    bodyObject_->SetModel("BossBody");
    bodyObject_->SetTexture("resources/white.png");
    bodyObject_->SetEnableLighting(true);
    bodyObject_->SetModelColor(bodyColor_);
    bodyObject_->SetScale(bodyScale_);
    bodyObject_->SetRotate({ 0.0f, 0.0f, 0.0f });
    bodyObject_->SetTranslate(position_);
    bodyObject_->SetCamera(camera_);
    bodyObject_->Update();

    // 本体コライダーを設定
    auto collider = std::make_unique<Collider>();
    collider->Initialize(this, bodyRadius_);
    SetCollider(std::move(collider));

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
        // ボス自身の手パーツは雑魚カウントから除外
        if (enemy == leftHand_ || enemy == rightHand_) {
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
    // フェーズ3で布カバーめくれ＆弱点露出をここへ接続する
}

void Boss::OnHandRecovered(BossHand::HandSide side) {
    (void)side;
    // フェーズ3で両手復帰時のカバー閉じをここへ接続する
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
    if (leftHand_) {
        leftHand_->SetCamera(camera);
    }
    if (rightHand_) {
        rightHand_->SetCamera(camera);
    }
}

void Boss::Update(float deltaTime) {
    (void)deltaTime;

    // 手からの敵スポーン要求を安全に処理
    ProcessPendingMinionSpawns();

    if (bodyObject_) {
        // フェーズ2段階でのスタン連動確認用：片手スタン中は本体色を少し明るく変化
        bodyObject_->SetModelColor(IsAnyHandStunned() ? exposedBodyColor_ : bodyColor_);
        bodyObject_->SetTranslate(position_);
        bodyObject_->Update();
    }
    if (Collider* col = GetCollider()) {
        col->Update();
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
    if (Collider* col = GetCollider()) {
        col->Draw();
    }
}

void Boss::OnCollision(GameObject* other) {
    (void)other;
}
