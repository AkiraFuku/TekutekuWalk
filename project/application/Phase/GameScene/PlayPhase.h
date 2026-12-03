#pragma once
#include "Phase.h"

class GameScene; // 前方宣言

class PlayPhase : public Phase
{
public:
    ~PlayPhase() override = default;
    void Initialize(F9Engine::Scene* scene) override;
    void Update(F9Engine::Scene* scene) override;
    void Draw(F9Engine::Scene* scene) override;
    void Finalize(F9Engine::Scene* scene) override;
};