#include "Boss.h"
#include "BossHand.h"
#include "Camera.h"
#include "Collider.h"
#include "GameScene.h"
#include "ModelManager.h"
#include "RailPath.h"

using namespace F9Engine;

Boss::Boss() = default;
Boss::~Boss() = default;

void Boss::Initialize(GameScene* gameScene, Camera* camera) {
    gameScene_ = gameScene;
    camera_ = camera;
    position_ = centerPosition_;
    hp_ = maxHP_;
    isDefeatFinished_ = false;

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

    // 円形ステージ上に左手・右手を静止配置（当たり判定付き）
    leftHand_ = SpawnHand(0, leftHandRailRatio_);
    rightHand_ = SpawnHand(1, rightHandRailRatio_);
}

BossHand* Boss::SpawnHand(int sideIndex, float railRatio) {
    if (!gameScene_) {
        return nullptr;
    }

    Vector3 handPos = { (sideIndex == 0) ? -14.0f : 14.0f, handHeightY_, 14.0f };
    RailPath* stageRail = gameScene_->GetStageRaill();
    if (stageRail && stageRail->GetPointCount() >= 2) {
        float targetT = stageRail->GetMaxT() * railRatio;
        Vector3 railPos = stageRail->GetPosition(targetT);
        handPos = { railPos.x, handHeightY_, railPos.z };
    }

    auto hand = std::make_unique<BossHand>();
    hand->SetScene(gameScene_);
    hand->SetCamera(camera_);
    if (stageRail) {
        hand->SetRail(stageRail);
    }

    BossHand::HandSide side = (sideIndex == 0)
        ? BossHand::HandSide::Left
        : BossHand::HandSide::Right;
    hand->InitializeHand(this, side, handPos, handRadius_);

    BossHand* rawPtr = hand.get();
    gameScene_->AddCustomEnemy(std::move(hand));
    return rawPtr;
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

    if (bodyObject_) {
        bodyObject_->SetTranslate(position_);
        bodyObject_->Update();
    }
    if (Collider* col = GetCollider()) {
        col->Update();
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
