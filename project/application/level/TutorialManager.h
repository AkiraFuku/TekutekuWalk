#pragma once
#include "Audio.h"
#include "Camera.h"
#include "Object3d.h"
#include "Sprite.h"
#include "Vector2.h"
#include "Vector3.h"
#include "Vector4.h"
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

    struct PlateDefConfig {
        StepType type = StepType::Move;
        float zPos = 0.0f;
        std::string keyTexPath;
        std::string padTexPath;
    };

    struct TutorialConfig {
        // プレート・支柱
        float plateHalfWidth = 1.9f;
        float plateHalfHeight = 0.95f;
        float platePosX = -2.8f;
        float platePosY = 2.15f;
        Vector3 plateBaseScale = { 1.0f, 1.0f, 1.0f };
        float poleOffsetX = -0.12f;
        float polePosY = 0.9f;
        Vector3 poleScale = { 0.16f, 2.4f, 0.16f };
        Vector4 poleColor = { 0.35f, 0.38f, 0.44f, 1.0f };
        Vector4 clearPlateColor = { 0.45f, 1.0f, 0.55f, 1.0f };
        Vector4 clearPoleColor = { 0.35f, 0.90f, 0.45f, 1.0f };
        float clearPopAmplitude = 0.22f;
        float clearPopDecay = 5.0f;

        // 判定・付与ルール
        float zoneHalfLength = 14.0f;
        float moveRequiredDistance = 2.5f;
        int disposableAmmo = 20;
        std::string clearSEPath = "resources/audio/SE/Hit.mp3";
        float clearSEVolume = 0.9f;
        float grantSEVolume = 0.8f;

        // 進行促進UI
        std::string goNextTexture = "resources/ui/tutorial/go_next.png";
        Vector2 goNextSize = { 320.0f, 92.0f };
        float goNextOffsetFromRight = 210.0f;
        float goNextPosY = 230.0f;
        float goNextDisplayDuration = 3.5f;
        float goNextFadeOutDuration = 0.5f;
        float goNextEarlyFadeDuration = 0.25f;
        float goNextEarlyFadeBeforeNextZ = 6.0f;
        float goNextBounceSpeed = 8.0f;
        float goNextBounceAmplitude = 14.0f;

        // 各ステップ看板の定義
        std::vector<PlateDefConfig> plates;
    };

    struct TutorialPlate {
        StepType type = StepType::Move;
        std::unique_ptr<Object3d> plateObj;
        std::unique_ptr<Object3d> poleObj;
        std::string keyTexPath;
        std::string padTexPath;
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
    void LoadConfig(const std::string& filePath);
    bool CheckStepCondition(StepType type, Player* player);
    void ApplyInputDeviceTextures(bool useGamepad);

    TutorialConfig config_;
    std::vector<TutorialPlate> plates_;
    std::unique_ptr<Sprite> goNextSprite_;
    bool isUsingGamepad_ = false;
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
