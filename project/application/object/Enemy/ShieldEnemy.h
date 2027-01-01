#pragma once
#include "Enemy.h"
#include "EnemyBehavior.h"
#include "EnemyAction.h"

class ShieldRobot;
class Player;

class ShieldEnemy : public Enemy {
public:
    struct ShieldConfig {
        std::string texture = "resources/models/enemy/taru.png";
        float guardInvincibilityDuration = 0.35f;
    };

    static void LoadGlobalConfig(const std::string& filePath = "resources/config/enemy_types.json");
    static ShieldConfig& GetGlobalConfig() { return sConfig; }

    ShieldEnemy();
    ~ShieldEnemy() override;

    void Initialize() override;
    void Update() override;
    void Draw() override;
    void OnCollision(GameObject* other) override;

private:
    int facingDir_ = -1; // プレイヤーの方向 (-1: 左/後方, 1: 右/前方)
    static inline ShieldConfig sConfig;
};
