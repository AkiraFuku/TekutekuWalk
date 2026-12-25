#pragma once
#include "Scene.h"
#include "Camera.h"
#include "SkyBox.h"
#include "Object3d.h"
#include "Terrain.h"
#include "StageBackground.h"
#include "PlayerCustomizeManager.h"
#include "Sprite.h"
#include "Vector2.h"
#include "Vector3.h"
#include "Vector4.h"
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace F9Engine;

/// <summary>
/// プレイヤー換装（カスタマイズ）シーン
/// 右手メイン武器・足パーツを3Dプレビュー付きでリアルタイムに換装・保存する
/// </summary>
class CustomizeScene : public Scene
{
public:
    CustomizeScene();
    ~CustomizeScene() override;

    void Initialize() override;
    void Finalize() override;
    void Update() override;
    void Draw() override;
    const char* GetSceneName() const override { return "CustomizeScene"; }
    bool SaveSceneConfig() override;
    bool LoadSceneConfig() override;

private:
    enum class Category {
        MainWeapon = 0,
        LegPart = 1,
        Count
    };

    static constexpr int kStatBarCount = 5;

    void InitializeUI();
    void UpdateStickInput();
    void ApplySelectionToManager();
    void ComputeTargetStatBars(std::array<float, kStatBarCount>& outValues) const;
    void UpdateUI();
    void StartExitTransition(bool saveChanges);

    // キャンセル復元用の初期装備
    MainWeaponType initialWeapon_ = MainWeaponType::AssaultRifle;
    LegPartType initialLeg_ = LegPartType::StandardLeg;

    // 選択状態
    Category activeCategory_ = Category::MainWeapon;
    int selectedWeaponIndex_ = 0;
    int selectedLegIndex_ = 0;

    // 3Dプレビュー用オブジェクト
    std::unique_ptr<Camera> camera_;
    std::unique_ptr<SkyBox> skyBox_;
    std::unique_ptr<Terrain> terrain_;
    std::unique_ptr<StageBackground> stageBackground_;
    std::unique_ptr<Object3d> playerObject_;
    PlayerEquipmentVisual equipmentVisual_;

    // カメラ・プレビュー配置パラメータ
    Vector3 cameraPos_ = { 0.0f, 1.30f, -3.4f };
    Vector3 cameraTarget_ = { 0.0f, 0.95f, 1.2f };
    Vector3 playerPos_ = { -1.90f, 0.60f, 1.2f };
    float playerScale_ = 1.65f;      // プレイヤープレビュー拡大倍率
    float previewYaw_ = 2.65f;       // 斜め前を向く初期角度
    float autoRotateSpeed_ = 0.35f;  // 自動回転速度 (rad/s)
    float manualRotateSpeed_ = 2.4f; // 手動回転速度 (rad/s)
    float playerAnimTimer_ = 0.0f;

    // 2DスプライトUI
    std::unique_ptr<Sprite> panelOuterBg_;
    std::unique_ptr<Sprite> panelInnerBg_;
    std::unique_ptr<Sprite> headerSprite_;
    std::unique_ptr<Sprite> tabWeaponSprite_;
    std::unique_ptr<Sprite> tabLegSprite_;
    std::unique_ptr<Sprite> selectionFrameSprite_;
    std::vector<std::unique_ptr<Sprite>> weaponCardSprites_;
    std::vector<std::unique_ptr<Sprite>> legCardSprites_;
    std::unique_ptr<Sprite> statBgSprite_;
    std::unique_ptr<Sprite> statLabelWeaponSprite_;
    std::unique_ptr<Sprite> statLabelLegSprite_;
    std::array<std::unique_ptr<Sprite>, kStatBarCount> statBarBgSprites_;
    std::array<std::unique_ptr<Sprite>, kStatBarCount> statBarFillSprites_;
    std::unique_ptr<Sprite> guideFooterSprite_;

    // ステータスバーのスムーズ補間用現在値 (0.0 ~ 1.0)
    std::array<float, kStatBarCount> currentStatValues_ = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    float uiAnimTimer_ = 0.0f;

    // UIレイアウト調整用パラメータ
    Vector2 panelCenter_ = { 925.0f, 348.0f };
    Vector2 panelSize_ = { 580.0f, 560.0f };

    // SEハンドル
    uint32_t selectSE_ = 0;
    uint32_t decideSE_ = 0;
    uint32_t cancelSE_ = 0;

    // 遷移管理
    bool isTransitioning_ = false;
    float fadeInDuration_ = 0.4f;
    float fadeOutDuration_ = 0.4f;

    // コントローラー左スティックのエッジ入力判定用
    bool prevStickUp_ = false;
    bool prevStickDown_ = false;
    bool prevStickLeft_ = false;
    bool prevStickRight_ = false;
    bool stickTrigUp_ = false;
    bool stickTrigDown_ = false;
    bool stickTrigLeft_ = false;
    bool stickTrigRight_ = false;
};
