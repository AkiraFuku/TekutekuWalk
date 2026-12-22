#include "EnemyState.h"
#include "Enemy.h"
#include "EnemyBehavior.h"
#include "GameScene.h"
#include "ScoreUI.h"

using namespace F9Engine;

// --- StateEnemyNormal ---
void StateEnemyNormal::Initialize(Enemy* enemy) {
    // 通常状態の初期化処理
}

void StateEnemyNormal::Update(Enemy* enemy) {
    if (enemy->GetBehavior())
    {
        enemy->GetBehavior()->Update(enemy); // 現在の行動状態の更新を呼び出す

    }
    //   enemy->UpdateGravity(); // 重力の更新を行う
       // 通常状態の毎フレーム処理
}

void StateEnemyNormal::Finalize(Enemy* enemy) {
    // 通常状態の終了処理
}

// --- StateEnemyStan ---
void StateEnemyStan::Initialize(Enemy* enemy) {
    timer_ = 0.0f;
    // スタン状態開始時の処理（例：移動停止）
}

void StateEnemyStan::Update(Enemy* enemy) {
    const float dt = enemy ? enemy->GetDeltaTime() : (1.0f / 60.0f);
    const float stanDuration = enemy ? enemy->GetConfig().hitFeedback.stanDuration : 3.0f;
    timer_ += dt;

    if (timer_ >= stanDuration) {
        // スタン時間終了後、通常状態へ復帰
        // 注：このメソッド内ではChangeStateを呼ばない
        // 呼び出し側でEnemyの状態遷移を管理すること
    }
}

void StateEnemyStan::Finalize(Enemy* enemy) {
    // スタン状態の終了処理
}

// --- StateEnemyDead ---
void StateEnemyDead::Initialize(Enemy* enemy) {


    if (auto scene = dynamic_cast<GameScene*>(enemy->GetScene()))
    {
        if (auto score = scene->GetScore())
        {
            score->AddScore();

        }
    }
}

void StateEnemyDead::Update(Enemy* enemy) {
    // 死亡演出中のノックバック放物線更新（安全策）
    if (enemy && enemy->IsKnockback()) {
        enemy->HandleKnockback();
    }
}

void StateEnemyDead::Finalize(Enemy* enemy) {
    // 死亡状態の終了処理
}
