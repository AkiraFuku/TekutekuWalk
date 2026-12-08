#pragma once
#include "Audio.h"
#include "Camera.h"
#include "Object3d.h"
#include "Sprite.h"
#include "Vector3.h"
#include <memory>
#include <string>
#include <vector>

using namespace F9Engine;

class Player;

/// <summary>
/// チュートリアルステージの指示プレート配置＆操作達成判定マネージャー
/// </summary>
class TutorialManager {
public:
    enum class StepType {
        Move = 0,
        Jump,
        Shoot,
        Dodge,
        LockOnMelee,
        DisposableWeapon,
    };

    struct TutorialPlate {
        StepType type = StepType::Move;
        std::unique_ptr<Object3d> plateObj;
        std::unique_ptr<Object3d> poleObj;
        Vector3 worldPos = { 0.0f, 0.0f, 0.0f };
        Vector3 baseScale = { 1.0f, 1.0f, 1.0f };
        bool isCompleted = false;
        float clearAnimTimer = 0.0f;
    };

    void Initialize(Camera* camera);
    void Update(Player* player, Camera* camera, float dt);
    void Draw();
    void DrawUI();

    bool IsAllCompleted() const;
    int GetCompletedCount() const;
    int GetTotalCount() const { return static_cast<int>(plates_.size()); }

private:
    bool CheckStepCondition(StepType type, Player* player);

    std::vector<TutorialPlate> plates_;
    std::unique_ptr<Sprite> goNextSprite_;
    float goNextTimer_ = 0.0f;
    float goNextAnimTimer_ = 0.0f;
    int lastCompletedIndex_ = -1;
    bool hasGrantedDisposable_ = false;
    int grantedDisposableAmmo_ = 0;
    Audio::SoundHandle clearSE_ = 0;
    float initialPlayerDist_ = 0.0f;
    bool hasRecordedStartDist_ = false;
    int lastMeleeHitCount_ = 0;
};
