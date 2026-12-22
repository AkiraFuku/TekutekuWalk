#pragma once
#include "Vector2.h"
#include "Vector4.h"
#include <array>
#include <vector>
#include <string>
#include <memory>
#include <cstdint>
#include <stack>

using namespace F9Engine;

class GameScene;
namespace F9Engine { class Sprite; }

class PauseMenu
{
public:
    // メニュー階層ID
    enum class MenuId {
        PauseMain,  // メインポーズメニュー
        Options,    // 設定メニュー
        Sound       // サウンド設定
    };

    // 画面状態（ID + カーソル位置）
    struct MenuState {
        MenuId menuId;
        int selectedIndex = 0;
    };

    // トップメニュー項目
    enum class MainAction {
        Resume = 0,
        Options,
        Retry,
        Title,
        Count
    };

    // 設定メニュー項目
    enum class OptionAction {
        Sound = 0,
        Back,
        Count
    };

    // サウンド設定項目
    enum class SoundAction {
        BgmVolume = 0,
        SeVolume,
        Back,
        Count
    };

    void Initialize(GameScene* gameScene);
    void Update();
    void Draw();

    bool IsPaused() const { return isPaused_; }
    void SetPaused(bool paused);

private:
    struct PauseMenuConfig {
        // Audio
        float initialBgmVolume = 0.8f;
        float initialSeVolume = 1.0f;
        float volumeStep = 0.1f;
        float selectSEVolume = 0.4f;
        float decideSEVolume = 0.6f;
        float cancelSEVolume = 0.5f;

        // Input
        float stickThreshold = 0.55f;

        // Layout
        Vector2 boardPos = { 640.0f, 360.0f };
        Vector2 boardOuterSize = { 580.0f, 470.0f };
        Vector2 boardInnerSize = { 564.0f, 454.0f };
        Vector2 headerPos = { 640.0f, 180.0f };
        Vector2 headerSize = { 430.0f, 58.0f };
        Vector2 titleSize = { 420.0f, 90.0f };
        Vector2 mainBtnSize = { 340.0f, 70.0f };
        std::array<Vector2, 4> mainBtnPositions = {{
            { 640.0f, 255.0f },
            { 640.0f, 320.0f },
            { 640.0f, 385.0f },
            { 640.0f, 450.0f }
        }};
        std::array<Vector2, 2> optionsBtnPositions = {{
            { 640.0f, 290.0f },
            { 640.0f, 390.0f }
        }};
        Vector2 soundBtnSize = { 300.0f, 65.0f };
        Vector2 soundBackBtnSize = { 320.0f, 65.0f };
        std::array<Vector2, 3> soundBtnPositions = {{
            { 515.0f, 275.0f },
            { 515.0f, 350.0f },
            { 640.0f, 435.0f }
        }};
        Vector2 volumeBarSize = { 140.0f, 16.0f };
        float volumeBarFillMaxWidth = 150.0f;
        Vector2 bgmBarPos = { 680.0f, 275.0f };
        Vector2 seBarPos = { 680.0f, 350.0f };

        // Colors
        Vector4 backdropColor = { 0.0f, 0.0f, 0.0f, 0.65f };
        Vector4 boardOuterColor = { 0.35f, 0.22f, 0.10f, 0.98f };
        Vector4 boardInnerColor = { 0.13f, 0.10f, 0.08f, 0.96f };
        Vector4 headerPlateColor = { 0.78f, 0.58f, 0.26f, 0.98f };
        Vector4 volumeBarBgColor = { 0.25f, 0.20f, 0.15f, 0.95f };
        Vector4 volumeBarFillColor = { 0.96f, 0.82f, 0.25f, 1.0f };
        Vector4 selectedItemColor = { 1.0f, 0.95f, 0.45f, 1.0f };
        Vector4 unselectedItemColor = { 0.70f, 0.70f, 0.70f, 0.80f };

        // Animation
        float itemPulseAmp = 0.05f;
        float itemPulseSpeed = 6.0f;
        float selectedScale = 1.08f;
        float unselectedScale = 0.95f;
        float starSize = 38.0f;
        float starPulseAmp = 0.12f;
        float starPulseSpeed = 8.0f;
        float starRotateSpeed = 3.0f;
        float mainCursorOffsetX = 175.0f;
        float soundCursorLeftOffsetX = 160.0f;
        float soundCursorRightOffsetX = 330.0f;
        float soundBackCursorOffsetX = 170.0f;
    };

    void LoadConfig(const std::string& filePath = "resources/config/pause_menu.json");

    PauseMenuConfig config_;
    GameScene* gameScene_ = nullptr;
    bool isPaused_ = false;

    // 履歴管理用スタック
    std::stack<MenuState> menuStack_;

    // アニメーションタイマー
    float animTimer_ = 0.0f;

    // 音量パラメータ (0.0f ~ 1.0f)
    float bgmVolume_ = 0.8f;
    float seVolume_ = 1.0f;

    uint32_t selectSE_ = 0;
    uint32_t decideSE_ = 0;
    uint32_t cancelSE_ = 0;

    // ─── スプライト ───
    std::unique_ptr<Sprite> backdropSprite_;    // 全画面暗幕
    std::unique_ptr<Sprite> boardBackSprite_;   // 外枠ボード（木目調）
    std::unique_ptr<Sprite> boardInnerSprite_;  // 内側パネル
    std::unique_ptr<Sprite> headerPlateSprite_; // タイトル背景プレート

    // タイトル
    std::unique_ptr<Sprite> pauseTitleSprite_;
    std::unique_ptr<Sprite> optionsTitleSprite_;
    std::unique_ptr<Sprite> soundTitleSprite_;

    // メインメニュー項目
    std::unique_ptr<Sprite> resumeSprite_;
    std::unique_ptr<Sprite> optionsSprite_;
    std::unique_ptr<Sprite> retrySprite_;
    std::unique_ptr<Sprite> titleSprite_;

    // オプションメニュー項目
    std::unique_ptr<Sprite> soundSettingSprite_;
    std::unique_ptr<Sprite> optionBackSprite_;

    // サウンドメニュー項目
    std::unique_ptr<Sprite> bgmVolumeSprite_;
    std::unique_ptr<Sprite> seVolumeSprite_;
    std::unique_ptr<Sprite> soundBackSprite_;

    // 音量バー
    std::unique_ptr<Sprite> bgmBarBg_;
    std::unique_ptr<Sprite> bgmBarFill_;
    std::unique_ptr<Sprite> seBarBg_;
    std::unique_ptr<Sprite> seBarFill_;

    // カーソル（星）
    std::unique_ptr<Sprite> cursorLeft_;
    std::unique_ptr<Sprite> cursorRight_;

    // ヘルパー
    void SetupItemSprite(Sprite* sprite, const Vector2& centerPos, bool isSelected, const Vector2& baseSize);
    void PopMenu();
    void ClearMenu();

    void UpdateMainMenu();
    void UpdateOptionsMenu();
    void UpdateSoundMenu();
    void UpdateStickInput();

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
