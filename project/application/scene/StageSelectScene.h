#pragma once
#include "Scene.h"
#include "Camera.h"
#include "SkyBox.h"
#include "Object3d.h"
#include "Animation.h"
#include "Terrain.h"
#include "StageBackground.h"
#include "PlayerCustomizeManager.h"
#include "Sprite.h"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

using namespace F9Engine;

/// <summary>
/// ステージセレクトシーン
/// </summary>
class StageSelectScene : public Scene
{
public:
    StageSelectScene();
    ~StageSelectScene() override;

    void Initialize() override;
    void Finalize() override;
    void Update() override;
    void Draw() override;
    const char* GetSceneName() const override { return "StageSelectScene"; }
    bool SaveSceneConfig() override;
    bool LoadSceneConfig() override;

private:
    enum class ItemType {
        Stage,
        Customize,
        BackToTitle
    };

    struct SelectItem {
        ItemType type;
        std::string name;        // 表示名 (例: "Stage 1", "タイトルに戻る")
        std::string filePath;    // JSONファイルパス (ステージの場合)
        std::string description; // 説明
        std::string iconPath;    // ステージアイコン画像パス (例: "resources/ui/stage_select/Stage1.png")
        bool isSelectable = true; // 選択可能かどうかのフラグ
        std::string telopPath = ""; // キューブ下に表示するテロップ画像パス (空なら非表示)
    };

    /// <summary>
    /// ステージリストJSONを読み込み、有効なステージ項目＋システム項目を構築する
    /// </summary>
    void LoadStageList(const std::string& listPath = "resources/config/stage_list.json");

    /// <summary>
    /// 指定方向(+1 / -1)にある次の選択可能な項目へ移動する
    /// </summary>
    void MoveSelection(int direction);

    /// <summary>
    /// ステージ項目（JSON・参照モデル・必須オブジェクト）を自動検証し、
    /// nullptr や欠損がある項目を選択不可（isSelectable = false）にする
    /// </summary>
    bool ValidateStageItem(const SelectItem& item, std::string& outReason) const;
    void ValidateSelectableItems();
    bool CanSelectItem(int index) const;
    void RegisterDebugUI();

    // 選択項目リスト
    std::vector<SelectItem> itemList_;
    int selectedIndex_ = 0;

    // 3Dキューブオブジェクト
    std::vector<std::unique_ptr<Object3d>> cubeObjects_;
    // 換装項目選択時に地面から生えてくる小屋ガレージモデル
    std::unique_ptr<Object3d> garageObject_;
    int customizeItemIndex_ = -1;
    Vector3 garageBasePos_ = { 0.0f, 0.0f, 5.95f }; // 画面中央・道(z=0.5～4.5)の奥側の縁に沿う基準位置
    float garageScale_ = 2.85f;                     // ガレージの基本スケール
    float garageRotateY_ = 0.0f;                    // 道に平行配置（シャッター正面が道側=-Zを向く）
    float garageBuriedDepth_ = 3.4f;                // 地中に隠れているときの沈み込み深さ
    float garagePopSpeed_ = 2.8f;                   // 生えてくる・引っ込む速度 (/秒)
    float garagePopProgress_ = 0.0f;                // 現在の出現進行度 (0.0: 地中 ～ 1.0: 出現完了)
    // ステージ名テロップ用スプライト (telopTextureName -> Sprite)
    std::unordered_map<std::string, std::unique_ptr<Sprite>> telopSprites_;
    // 画面右下の換装ショートカット案内スプライト
    std::unique_ptr<Sprite> customizeShortcutSprite_;

    // カルーセル回転用変数・パラメータ
    float currentAngle_ = 0.0f; // 現在の回転角度（ラジアン）
    float targetAngle_ = 0.0f;  // 目標回転角度（ラジアン）
    Vector3 ringCenter_ = { 0.0f, 2.2f, 1.0f }; // 画面上部リング中心
    float ringRadius_ = 2.6f;                   // リング半径
    float cubeSelectedScale_ = 0.42f;           // 選択中キューブのスケール
    float cubeNormalScale_ = 0.25f;             // 非選択キューブのスケール

    // 決定時演出用変数
    bool isDecided_ = false;
    float decisionBlinkTimer_ = 0.0f;

    // プレイヤー退場演出用変数
    enum class ExitDirection {
        None,
        Right,      // ステージ決定時（右へ退場）
        Left,       // タイトル戻り時（左へ振り返って退場）
        IntoGarage  // 換装決定時（奥のガレージ小屋へ駆け込んで入る）
    };
    ExitDirection exitDirection_ = ExitDirection::None;
    float exitTimer_ = 0.0f;
    bool isFadeStarted_ = false;
    bool isPlayerEnteredGarage_ = false; // ガレージ内へ入った後にプレイヤーを非表示にするフラグ
    float garageZoomOffsetZ_ = 0.0f;     // ガレージ突入時のカメラ軽ズーム量
    float playerBaseRotateY_ = 1.5707963f; // 通常時の向き (右向き)

    // プレイヤーオブジェクト＆アニメーション (カメラから離し、右側面がカメラ側を向く設定)
    std::unique_ptr<Object3d> playerObject_;
    std::unique_ptr<Animation> playerAnimation_;
    PlayerEquipmentVisual equipmentVisual_;
    Vector3 playerPos_ = { 0.0f, 0.232f, 2.5f };
    Vector3 playerRotate_ = { 0.0f, 1.5707963f, 0.0f }; // 右側がカメラに向く角度 (+90度)

    // 平原テライン・背景シリンダ
    std::unique_ptr<Terrain> terrain_;
    std::unique_ptr<StageBackground> stageBackground_;
    float playerAnimTimer_ = 0.0f;

    std::unique_ptr<Camera> camera_;
    Vector3 cameraPos_ = { 0.0f, 1.75f, -5.3f };    // セレクト画面カメラ位置
    std::unique_ptr<SkyBox> skyBox_;

    bool isTransitioning_ = false;
    std::string nextSceneName_ = "";
    float fadeInDuration_ = 0.5f;
    float fadeOutDuration_ = 0.5f;
};
