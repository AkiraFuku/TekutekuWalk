#pragma once
#include "GameObject.h"
#include "Object3d.h"
#include "Vector3.h"
#include "Vector4.h"
#include <memory>

class BossHand;
class GameScene;
namespace F9Engine { class Camera; }

/// <summary>
/// ステージ2 円形ステージ中央に配置されるボスの統括・本体クラス
/// フェーズ1ではステージ中央への静止配置・本体コライダー・左右の手の生成のみを行う
/// </summary>
class Boss : public GameObject {
public:
    Boss();
    ~Boss() override;

    void Initialize(GameScene* gameScene, F9Engine::Camera* camera);
    void Update(float deltaTime);
    void Draw();

    void SetCamera(F9Engine::Camera* camera);

    // GameObject インターフェース
    void OnCollision(GameObject* other) override;
    F9Engine::Vector3 GetWorldPosition() const override { return position_; }
    CollisionCategory GetCategory() const override { return CollisionCategory::kCollisionObject; }

    // 状態・パーツ参照
    BossHand* GetLeftHand() const { return leftHand_; }
    BossHand* GetRightHand() const { return rightHand_; }
    bool IsDefeatFinished() const { return isDefeatFinished_; }
    int GetHP() const { return hp_; }
    int GetMaxHP() const { return maxHP_; }

private:
    BossHand* SpawnHand(int sideIndex, float railRatio);

    GameScene* gameScene_ = nullptr;
    F9Engine::Camera* camera_ = nullptr;

    std::unique_ptr<F9Engine::Object3d> bodyObject_;
    F9Engine::Vector3 centerPosition_ = { 0.0f, 3.2f, 0.0f };
    F9Engine::Vector3 position_ = { 0.0f, 3.2f, 0.0f };
    F9Engine::Vector3 bodyScale_ = { 3.2f, 3.6f, 3.2f };
    F9Engine::Vector4 bodyColor_ = { 0.42f, 0.18f, 0.52f, 1.0f };
    float bodyRadius_ = 3.2f;

    // 手の配置設定（フェーズ1：静止配置＋当たり判定、1段ジャンプで飛び越え可能なサイズ・高さ）
    float handHeightY_ = 0.95f;
    float handRadius_ = 0.90f;
    float leftHandRailRatio_ = 0.12f;
    float rightHandRailRatio_ = 0.88f;

    // GameScene::enemies_ が所有する手パーツへの非所有ポインタ
    BossHand* leftHand_ = nullptr;
    BossHand* rightHand_ = nullptr;

    int maxHP_ = 3;
    int hp_ = 3;
    bool isDefeatFinished_ = false;
};
