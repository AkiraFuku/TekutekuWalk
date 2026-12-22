#include "TestEnemy.h"
#include "TestRobot.h"
#include "Robot.h"
#include "Player.h"
#include "PlayerState.h"
#include "EnemyState.h"
#include "JsonManager.h"

using namespace F9Engine;


TestEnemy::TestEnemy() {
}

TestEnemy::~TestEnemy() = default;

void TestEnemy::Initialize() {
    Enemy::Initialize();

    // 基底クラスのメソッドを使ってロボットを登録するだけ
    SetRobot(std::make_unique<TestRobot>());

    // テストエネミーの移動速度を enemy_types.json の "test" から読み込み
    float testMoveSpeed = GetMoveSpeed();
    auto* jsonMgr = JsonManager::GetInstance();
    if (jsonMgr->Load("EnemyTypesConfig", "resources/config/enemy_types.json")) {
        const auto& root = jsonMgr->Get("EnemyTypesConfig");
        if (root.contains("test")) {
            testMoveSpeed = root["test"].value("moveSpeed", testMoveSpeed);
        }
    }
    SetMoveSpeed(testMoveSpeed);
}

void TestEnemy::Update() {
    Enemy::Update();

    // ロボット自体は更新が必要ないため、スキップ
}

void TestEnemy::Draw() {
    Enemy::Draw();

    // ロボット自体は描画が必要ないため、スキップ
}

void TestEnemy::OnStun() {
    // スタン状態になったときの処理
    // 必要に応じてオーバーライド可能
}

