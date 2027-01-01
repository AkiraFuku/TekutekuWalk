#include "PauseMenu.h"
#include "GameScene.h"
#include "Input.h"
#include "Audio.h"
#include "JsonConfigHelper.h"
#include "SceneManager.h"
#include "Sprite.h"
#include "WinApp.h"
#include <algorithm>
#include <cmath>

using namespace F9Engine;

namespace {

void ReadVec2(const JsonManager::json& obj, const char* key, Vector2& out) {
    if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 2) {
        out.x = obj[key][0].get<float>();
        out.y = obj[key][1].get<float>();
    }
}

void ReadVec4(const JsonManager::json& obj, const char* key, Vector4& out) {
    if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 4) {
        out.x = obj[key][0].get<float>();
        out.y = obj[key][1].get<float>();
        out.z = obj[key][2].get<float>();
        out.w = obj[key][3].get<float>();
    }
}

template <size_t N>
void ReadVec2Array(const JsonManager::json& obj, const char* key, std::array<Vector2, N>& out) {
    if (obj.contains(key) && obj[key].is_array()) {
        size_t count = (std::min)(N, obj[key].size());
        for (size_t i = 0; i < count; ++i) {
            if (obj[key][i].is_array() && obj[key][i].size() >= 2) {
                out[i] = { obj[key][i][0].get<float>(), obj[key][i][1].get<float>() };
            }
        }
    }
}

} // namespace

void PauseMenu::LoadConfig(const std::string& filePath)
{
    JsonConfigHelper::LoadConfig("PauseMenuConfig", filePath, "PauseMenu", [this](const JsonManager::json& root) {
        JsonConfigHelper::ReadSection(root, "audio", [this](const JsonManager::json& s) {
            JsonConfigHelper::ReadValue(s, "initialBgmVolume", config_.initialBgmVolume);
            JsonConfigHelper::ReadValue(s, "initialSeVolume", config_.initialSeVolume);
            JsonConfigHelper::ReadValue(s, "volumeStep", config_.volumeStep);
            JsonConfigHelper::ReadValue(s, "selectSEVolume", config_.selectSEVolume);
            JsonConfigHelper::ReadValue(s, "decideSEVolume", config_.decideSEVolume);
            JsonConfigHelper::ReadValue(s, "cancelSEVolume", config_.cancelSEVolume);
        });
        JsonConfigHelper::ReadSection(root, "input", [this](const JsonManager::json& s) {
            JsonConfigHelper::ReadValue(s, "stickThreshold", config_.stickThreshold);
        });
        JsonConfigHelper::ReadSection(root, "layout", [this](const JsonManager::json& s) {
            ReadVec2(s, "boardPos", config_.boardPos);
            ReadVec2(s, "boardOuterSize", config_.boardOuterSize);
            ReadVec2(s, "boardInnerSize", config_.boardInnerSize);
            ReadVec2(s, "headerPos", config_.headerPos);
            ReadVec2(s, "headerSize", config_.headerSize);
            ReadVec2(s, "titleSize", config_.titleSize);
            ReadVec2(s, "mainBtnSize", config_.mainBtnSize);
            ReadVec2Array(s, "mainBtnPositions", config_.mainBtnPositions);
            ReadVec2Array(s, "optionsBtnPositions", config_.optionsBtnPositions);
            ReadVec2(s, "soundBtnSize", config_.soundBtnSize);
            ReadVec2(s, "soundBackBtnSize", config_.soundBackBtnSize);
            ReadVec2Array(s, "soundBtnPositions", config_.soundBtnPositions);
            ReadVec2(s, "volumeBarSize", config_.volumeBarSize);
            JsonConfigHelper::ReadValue(s, "volumeBarFillMaxWidth", config_.volumeBarFillMaxWidth);
            ReadVec2(s, "bgmBarPos", config_.bgmBarPos);
            ReadVec2(s, "seBarPos", config_.seBarPos);
        });
        JsonConfigHelper::ReadSection(root, "colors", [this](const JsonManager::json& s) {
            ReadVec4(s, "backdrop", config_.backdropColor);
            ReadVec4(s, "boardOuter", config_.boardOuterColor);
            ReadVec4(s, "boardInner", config_.boardInnerColor);
            ReadVec4(s, "headerPlate", config_.headerPlateColor);
            ReadVec4(s, "volumeBarBg", config_.volumeBarBgColor);
            ReadVec4(s, "volumeBarFill", config_.volumeBarFillColor);
            ReadVec4(s, "selectedItem", config_.selectedItemColor);
            ReadVec4(s, "unselectedItem", config_.unselectedItemColor);
        });
        JsonConfigHelper::ReadSection(root, "animation", [this](const JsonManager::json& s) {
            JsonConfigHelper::ReadValue(s, "itemPulseAmp", config_.itemPulseAmp);
            JsonConfigHelper::ReadValue(s, "itemPulseSpeed", config_.itemPulseSpeed);
            JsonConfigHelper::ReadValue(s, "selectedScale", config_.selectedScale);
            JsonConfigHelper::ReadValue(s, "unselectedScale", config_.unselectedScale);
            JsonConfigHelper::ReadValue(s, "starSize", config_.starSize);
            JsonConfigHelper::ReadValue(s, "starPulseAmp", config_.starPulseAmp);
            JsonConfigHelper::ReadValue(s, "starPulseSpeed", config_.starPulseSpeed);
            JsonConfigHelper::ReadValue(s, "starRotateSpeed", config_.starRotateSpeed);
            JsonConfigHelper::ReadValue(s, "mainCursorOffsetX", config_.mainCursorOffsetX);
            JsonConfigHelper::ReadValue(s, "soundCursorLeftOffsetX", config_.soundCursorLeftOffsetX);
            JsonConfigHelper::ReadValue(s, "soundCursorRightOffsetX", config_.soundCursorRightOffsetX);
            JsonConfigHelper::ReadValue(s, "soundBackCursorOffsetX", config_.soundBackCursorOffsetX);
        });
    });
}

void PauseMenu::Initialize(GameScene* gameScene)
{
    gameScene_ = gameScene;
    isPaused_ = false;
    animTimer_ = 0.0f;
    LoadConfig();
    bgmVolume_ = config_.initialBgmVolume;
    seVolume_ = config_.initialSeVolume;
    ClearMenu();

    // 効果音のロード
    selectSE_ = Audio::GetInstance()->LoadAudio("resources/audio/SE/Hit.mp3");
    decideSE_ = Audio::GetInstance()->LoadAudio("resources/audio/SE/Hit.mp3");
    cancelSE_ = Audio::GetInstance()->LoadAudio("resources/audio/SE/Hit.mp3");

    // 1. 背景・枠スプライト
    backdropSprite_ = std::make_unique<Sprite>();
    backdropSprite_->Initialize("resources/textures/common/white.png");
    backdropSprite_->SetPosition({ static_cast<float>(WinApp::kClientWidth) * 0.5f, static_cast<float>(WinApp::kClientHeight) * 0.5f });
    backdropSprite_->SetSize({ static_cast<float>(WinApp::kClientWidth), static_cast<float>(WinApp::kClientHeight) });
    backdropSprite_->SetColor(config_.backdropColor);
    backdropSprite_->SetAnchorPoint(Anchor::Center);

    boardBackSprite_ = std::make_unique<Sprite>();
    boardBackSprite_->Initialize("resources/textures/common/white.png");
    boardBackSprite_->SetPosition(config_.boardPos);
    boardBackSprite_->SetSize(config_.boardOuterSize);
    boardBackSprite_->SetColor(config_.boardOuterColor); // 木枠の外枠
    boardBackSprite_->SetAnchorPoint(Anchor::Center);

    boardInnerSprite_ = std::make_unique<Sprite>();
    boardInnerSprite_->Initialize("resources/textures/common/white.png");
    boardInnerSprite_->SetPosition(config_.boardPos);
    boardInnerSprite_->SetSize(config_.boardInnerSize);
    boardInnerSprite_->SetColor(config_.boardInnerColor); // 内側ダークプレート
    boardInnerSprite_->SetAnchorPoint(Anchor::Center);

    headerPlateSprite_ = std::make_unique<Sprite>();
    headerPlateSprite_->Initialize("resources/textures/common/white.png");
    headerPlateSprite_->SetPosition(config_.headerPos);
    headerPlateSprite_->SetSize(config_.headerSize);
    headerPlateSprite_->SetColor(config_.headerPlateColor); // カービィ64風 木目調ゴールド
    headerPlateSprite_->SetAnchorPoint(Anchor::Center);

    // 2. タイトルスプライト
    pauseTitleSprite_ = std::make_unique<Sprite>();
    pauseTitleSprite_->Initialize("resources/ui/pause/PauseTitle.png");
    pauseTitleSprite_->SetPosition(config_.headerPos);
    pauseTitleSprite_->SetSize(config_.titleSize);
    pauseTitleSprite_->SetAnchorPoint(Anchor::Center);

    optionsTitleSprite_ = std::make_unique<Sprite>();
    optionsTitleSprite_->Initialize("resources/ui/pause/OptionsTitle.png");
    optionsTitleSprite_->SetPosition(config_.headerPos);
    optionsTitleSprite_->SetSize(config_.titleSize);
    optionsTitleSprite_->SetAnchorPoint(Anchor::Center);

    soundTitleSprite_ = std::make_unique<Sprite>();
    soundTitleSprite_->Initialize("resources/ui/pause/SoundTitle.png");
    soundTitleSprite_->SetPosition(config_.headerPos);
    soundTitleSprite_->SetSize(config_.titleSize);
    soundTitleSprite_->SetAnchorPoint(Anchor::Center);

    // 3. メインメニュー項目
    resumeSprite_ = std::make_unique<Sprite>();
    resumeSprite_->Initialize("resources/ui/pause/BtnResume.png");
    resumeSprite_->SetAnchorPoint(Anchor::Center);

    optionsSprite_ = std::make_unique<Sprite>();
    optionsSprite_->Initialize("resources/ui/pause/BtnOptions.png");
    optionsSprite_->SetAnchorPoint(Anchor::Center);

    retrySprite_ = std::make_unique<Sprite>();
    retrySprite_->Initialize("resources/ui/pause/BtnRetry.png");
    retrySprite_->SetAnchorPoint(Anchor::Center);

    titleSprite_ = std::make_unique<Sprite>();
    titleSprite_->Initialize("resources/ui/pause/BtnTitle.png");
    titleSprite_->SetAnchorPoint(Anchor::Center);

    // 4. オプションメニュー項目
    soundSettingSprite_ = std::make_unique<Sprite>();
    soundSettingSprite_->Initialize("resources/ui/pause/BtnSound.png");
    soundSettingSprite_->SetAnchorPoint(Anchor::Center);

    optionBackSprite_ = std::make_unique<Sprite>();
    optionBackSprite_->Initialize("resources/ui/pause/BtnBack.png");
    optionBackSprite_->SetAnchorPoint(Anchor::Center);

    // 5. サウンドメニュー項目
    bgmVolumeSprite_ = std::make_unique<Sprite>();
    bgmVolumeSprite_->Initialize("resources/ui/pause/BtnBgm.png");
    bgmVolumeSprite_->SetAnchorPoint(Anchor::Center);

    seVolumeSprite_ = std::make_unique<Sprite>();
    seVolumeSprite_->Initialize("resources/ui/pause/BtnSe.png");
    seVolumeSprite_->SetAnchorPoint(Anchor::Center);

    soundBackSprite_ = std::make_unique<Sprite>();
    soundBackSprite_->Initialize("resources/ui/pause/BtnBack.png");
    soundBackSprite_->SetAnchorPoint(Anchor::Center);

    // 音量バー背景・充填
    bgmBarBg_ = std::make_unique<Sprite>();
    bgmBarBg_->Initialize("resources/textures/common/white.png");
    bgmBarBg_->SetAnchorPoint(Anchor::CenterLeft);
    bgmBarBg_->SetSize(config_.volumeBarSize);
    bgmBarBg_->SetColor(config_.volumeBarBgColor);

    bgmBarFill_ = std::make_unique<Sprite>();
    bgmBarFill_->Initialize("resources/textures/common/white.png");
    bgmBarFill_->SetAnchorPoint(Anchor::CenterLeft);
    bgmBarFill_->SetSize({ config_.volumeBarSize.x * bgmVolume_, config_.volumeBarSize.y });
    bgmBarFill_->SetColor(config_.volumeBarFillColor);

    seBarBg_ = std::make_unique<Sprite>();
    seBarBg_->Initialize("resources/textures/common/white.png");
    seBarBg_->SetAnchorPoint(Anchor::CenterLeft);
    seBarBg_->SetSize(config_.volumeBarSize);
    seBarBg_->SetColor(config_.volumeBarBgColor);

    seBarFill_ = std::make_unique<Sprite>();
    seBarFill_->Initialize("resources/textures/common/white.png");
    seBarFill_->SetAnchorPoint(Anchor::CenterLeft);
    seBarFill_->SetSize({ config_.volumeBarSize.x * seVolume_, config_.volumeBarSize.y });
    seBarFill_->SetColor(config_.volumeBarFillColor);

    // 6. カーソル（星）
    cursorLeft_ = std::make_unique<Sprite>();
    cursorLeft_->Initialize("resources/ui/pause/CursorStar.png");
    cursorLeft_->SetAnchorPoint(Anchor::Center);

    cursorRight_ = std::make_unique<Sprite>();
    cursorRight_->Initialize("resources/ui/pause/CursorStar.png");
    cursorRight_->SetAnchorPoint(Anchor::Center);
}

void PauseMenu::ClearMenu()
{
    while (!menuStack_.empty()) {
        menuStack_.pop();
    }
}

void PauseMenu::PopMenu()
{
    if (menuStack_.empty()) return;

    if (cancelSE_ != 0) {
        Audio::GetInstance()->PlayAudio(cancelSE_, false, config_.cancelSEVolume, "SE");
    }

    menuStack_.pop();

    if (menuStack_.empty()) {
        SetPaused(false);
    }
}

void PauseMenu::SetPaused(bool paused)
{
    if (isPaused_ == paused) return;
    isPaused_ = paused;

    ClearMenu();

    if (isPaused_) {
        menuStack_.push({ MenuId::PauseMain, 0 });
        if (gameScene_) {
            Audio::GetInstance()->PauseAudio(gameScene_->GetBGMPlayHundle());
        }
    } else {
        if (gameScene_) {
            Audio::GetInstance()->ResumeAudio(gameScene_->GetBGMPlayHundle());
        }
    }
}

void PauseMenu::SetupItemSprite(Sprite* sprite, const Vector2& centerPos, bool isSelected, const Vector2& baseSize)
{
    if (!sprite) return;
    float pulse = 1.0f + config_.itemPulseAmp * std::sin(animTimer_ * config_.itemPulseSpeed);
    float scale = isSelected ? (config_.selectedScale * pulse) : config_.unselectedScale;
    sprite->SetPosition(centerPos);
    sprite->SetSize({ baseSize.x * scale, baseSize.y * scale });
    sprite->SetColor(isSelected ? config_.selectedItemColor : config_.unselectedItemColor);
    sprite->Update();
}

void PauseMenu::Update()
{
    Input* input = Input::GetInstance();

    // ポーズ切り替え（ESC / P / START）
    if (input->TriggerKeyDown(DIK_P) || input->TriggerPadDown(0, XINPUT_GAMEPAD_START)) {
        SetPaused(!isPaused_);
        return;
    }

    if (!isPaused_ || menuStack_.empty()) return;

    UpdateStickInput();
    animTimer_ += 1.0f / 60.0f;

    // キャンセルボタン（ESCキー / パッドBボタン）で直前へ戻る (pop)
    if (input->TriggerKeyDown(DIK_ESCAPE) || input->TriggerPadDown(0, XINPUT_GAMEPAD_B)) {
        PopMenu();
        return;
    }

    // 共通スプライト更新
    if (backdropSprite_) backdropSprite_->Update();
    if (boardBackSprite_) boardBackSprite_->Update();
    if (boardInnerSprite_) boardInnerSprite_->Update();
    if (headerPlateSprite_) headerPlateSprite_->Update();

    // 画面状態に応じた処理
    MenuState& current = menuStack_.top();
    switch (current.menuId) {
    case MenuId::PauseMain:
        UpdateMainMenu();
        break;
    case MenuId::Options:
        UpdateOptionsMenu();
        break;
    case MenuId::Sound:
        UpdateSoundMenu();
        break;
    }
}

void PauseMenu::UpdateStickInput()
{
    Input* input = Input::GetInstance();
    bool curUp = false;
    bool curDown = false;
    bool curLeft = false;
    bool curRight = false;

    XINPUT_STATE state{};
    if (input->GetJoyStick(0, state)) {
        float lx = static_cast<float>(state.Gamepad.sThumbLX) / 32767.0f;
        float ly = static_cast<float>(state.Gamepad.sThumbLY) / 32767.0f;
        const float threshold = config_.stickThreshold;
        curUp    = (ly >  threshold);
        curDown  = (ly < -threshold);
        curLeft  = (lx < -threshold);
        curRight = (lx >  threshold);
    }

    stickTrigUp_    = curUp    && !prevStickUp_;
    stickTrigDown_  = curDown  && !prevStickDown_;
    stickTrigLeft_  = curLeft  && !prevStickLeft_;
    stickTrigRight_ = curRight && !prevStickRight_;

    prevStickUp_    = curUp;
    prevStickDown_  = curDown;
    prevStickLeft_  = curLeft;
    prevStickRight_ = curRight;
}

void PauseMenu::UpdateMainMenu()
{
    Input* input = Input::GetInstance();
    MenuState& current = menuStack_.top();
    int count = static_cast<int>(MainAction::Count);

    bool moved = false;
    if (input->TriggerKeyDown(DIK_UP) || input->TriggerKeyDown(DIK_W) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_UP) || stickTrigUp_) {
        current.selectedIndex = (current.selectedIndex - 1 + count) % count;
        moved = true;
    }
    if (input->TriggerKeyDown(DIK_DOWN) || input->TriggerKeyDown(DIK_S) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_DOWN) || stickTrigDown_) {
        current.selectedIndex = (current.selectedIndex + 1) % count;
        moved = true;
    }

    if (moved && selectSE_ != 0) {
        Audio::GetInstance()->PlayAudio(selectSE_, false, config_.selectSEVolume, "SE");
    }

    // 決定
    if (input->TriggerKeyDown(DIK_SPACE) || input->TriggerKeyDown(DIK_RETURN) || input->TriggerPadDown(0, XINPUT_GAMEPAD_A)) {
        if (decideSE_ != 0) {
            Audio::GetInstance()->PlayAudio(decideSE_, false, config_.decideSEVolume, "SE");
        }

        switch (static_cast<MainAction>(current.selectedIndex)) {
        case MainAction::Resume:
            SetPaused(false);
            break;
        case MainAction::Options:
            menuStack_.push({ MenuId::Options, 0 });
            break;
        case MainAction::Retry:
            SetPaused(false);
            SceneManager::GetInstance()->ChangeScene("GameScene");
            break;
        case MainAction::Title:
            SetPaused(false);
            SceneManager::GetInstance()->ChangeScene("TitleScene");
            break;
        default:
            break;
        }
        return;
    }

    // スプライト配置＆アニメーション
    if (pauseTitleSprite_) pauseTitleSprite_->Update();

    const Vector2& baseBtnSize = config_.mainBtnSize;
    const auto& positions = config_.mainBtnPositions;

    SetupItemSprite(resumeSprite_.get(), positions[0], current.selectedIndex == 0, baseBtnSize);
    SetupItemSprite(optionsSprite_.get(), positions[1], current.selectedIndex == 1, baseBtnSize);
    SetupItemSprite(retrySprite_.get(), positions[2], current.selectedIndex == 2, baseBtnSize);
    SetupItemSprite(titleSprite_.get(), positions[3], current.selectedIndex == 3, baseBtnSize);

    // カーソル配置
    Vector2 selPos = positions[current.selectedIndex];
    float starPulse = 1.0f + config_.starPulseAmp * std::sin(animTimer_ * config_.starPulseSpeed);
    Vector2 starSize = { config_.starSize * starPulse, config_.starSize * starPulse };

    cursorLeft_->SetPosition({ selPos.x - config_.mainCursorOffsetX, selPos.y });
    cursorLeft_->SetSize(starSize);
    cursorLeft_->SetRotation(animTimer_ * config_.starRotateSpeed);
    cursorLeft_->Update();

    cursorRight_->SetPosition({ selPos.x + config_.mainCursorOffsetX, selPos.y });
    cursorRight_->SetSize(starSize);
    cursorRight_->SetRotation(-animTimer_ * config_.starRotateSpeed);
    cursorRight_->Update();
}

void PauseMenu::UpdateOptionsMenu()
{
    Input* input = Input::GetInstance();
    MenuState& current = menuStack_.top();
    int count = static_cast<int>(OptionAction::Count);

    bool moved = false;
    if (input->TriggerKeyDown(DIK_UP) || input->TriggerKeyDown(DIK_W) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_UP) || stickTrigUp_) {
        current.selectedIndex = (current.selectedIndex - 1 + count) % count;
        moved = true;
    }
    if (input->TriggerKeyDown(DIK_DOWN) || input->TriggerKeyDown(DIK_S) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_DOWN) || stickTrigDown_) {
        current.selectedIndex = (current.selectedIndex + 1) % count;
        moved = true;
    }

    if (moved && selectSE_ != 0) {
        Audio::GetInstance()->PlayAudio(selectSE_, false, config_.selectSEVolume, "SE");
    }

    // 決定
    if (input->TriggerKeyDown(DIK_SPACE) || input->TriggerKeyDown(DIK_RETURN) || input->TriggerPadDown(0, XINPUT_GAMEPAD_A)) {
        if (decideSE_ != 0) {
            Audio::GetInstance()->PlayAudio(decideSE_, false, config_.decideSEVolume, "SE");
        }

        switch (static_cast<OptionAction>(current.selectedIndex)) {
        case OptionAction::Sound:
            menuStack_.push({ MenuId::Sound, 0 });
            break;
        case OptionAction::Back:
            PopMenu();
            break;
        default:
            break;
        }
        return;
    }

    if (optionsTitleSprite_) optionsTitleSprite_->Update();

    const Vector2& baseBtnSize = config_.mainBtnSize;
    const auto& positions = config_.optionsBtnPositions;

    SetupItemSprite(soundSettingSprite_.get(), positions[0], current.selectedIndex == 0, baseBtnSize);
    SetupItemSprite(optionBackSprite_.get(), positions[1], current.selectedIndex == 1, baseBtnSize);

    Vector2 selPos = positions[current.selectedIndex];
    float starPulse = 1.0f + config_.starPulseAmp * std::sin(animTimer_ * config_.starPulseSpeed);
    Vector2 starSize = { config_.starSize * starPulse, config_.starSize * starPulse };

    cursorLeft_->SetPosition({ selPos.x - config_.mainCursorOffsetX, selPos.y });
    cursorLeft_->SetSize(starSize);
    cursorLeft_->SetRotation(animTimer_ * config_.starRotateSpeed);
    cursorLeft_->Update();

    cursorRight_->SetPosition({ selPos.x + config_.mainCursorOffsetX, selPos.y });
    cursorRight_->SetSize(starSize);
    cursorRight_->SetRotation(-animTimer_ * config_.starRotateSpeed);
    cursorRight_->Update();
}

void PauseMenu::UpdateSoundMenu()
{
    Input* input = Input::GetInstance();
    MenuState& current = menuStack_.top();
    int count = static_cast<int>(SoundAction::Count);

    bool moved = false;
    if (input->TriggerKeyDown(DIK_UP) || input->TriggerKeyDown(DIK_W) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_UP) || stickTrigUp_) {
        current.selectedIndex = (current.selectedIndex - 1 + count) % count;
        moved = true;
    }
    if (input->TriggerKeyDown(DIK_DOWN) || input->TriggerKeyDown(DIK_S) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_DOWN) || stickTrigDown_) {
        current.selectedIndex = (current.selectedIndex + 1) % count;
        moved = true;
    }

    if (moved && selectSE_ != 0) {
        Audio::GetInstance()->PlayAudio(selectSE_, false, config_.selectSEVolume, "SE");
    }

    // 左右キーで音量変更
    if (current.selectedIndex == static_cast<int>(SoundAction::BgmVolume)) {
        if (input->TriggerKeyDown(DIK_LEFT) || input->TriggerKeyDown(DIK_A) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_LEFT) || stickTrigLeft_) {
            bgmVolume_ = (std::max)(0.0f, bgmVolume_ - config_.volumeStep);
            Audio::GetInstance()->SetCategoryVolume("BGM", bgmVolume_);
            if (selectSE_ != 0) Audio::GetInstance()->PlayAudio(selectSE_, false, config_.selectSEVolume, "SE");
        }
        if (input->TriggerKeyDown(DIK_RIGHT) || input->TriggerKeyDown(DIK_D) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_RIGHT) || stickTrigRight_) {
            bgmVolume_ = (std::min)(1.0f, bgmVolume_ + config_.volumeStep);
            Audio::GetInstance()->SetCategoryVolume("BGM", bgmVolume_);
            if (selectSE_ != 0) Audio::GetInstance()->PlayAudio(selectSE_, false, config_.selectSEVolume, "SE");
        }
    } else if (current.selectedIndex == static_cast<int>(SoundAction::SeVolume)) {
        if (input->TriggerKeyDown(DIK_LEFT) || input->TriggerKeyDown(DIK_A) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_LEFT) || stickTrigLeft_) {
            seVolume_ = (std::max)(0.0f, seVolume_ - config_.volumeStep);
            Audio::GetInstance()->SetCategoryVolume("SE", seVolume_);
            if (selectSE_ != 0) Audio::GetInstance()->PlayAudio(selectSE_, false, config_.selectSEVolume, "SE");
        }
        if (input->TriggerKeyDown(DIK_RIGHT) || input->TriggerKeyDown(DIK_D) || input->TriggerPadDown(0, XINPUT_GAMEPAD_DPAD_RIGHT) || stickTrigRight_) {
            seVolume_ = (std::min)(1.0f, seVolume_ + config_.volumeStep);
            Audio::GetInstance()->SetCategoryVolume("SE", seVolume_);
            if (selectSE_ != 0) Audio::GetInstance()->PlayAudio(selectSE_, false, config_.selectSEVolume, "SE");
        }
    }

    // 決定
    if (input->TriggerKeyDown(DIK_SPACE) || input->TriggerKeyDown(DIK_RETURN) || input->TriggerPadDown(0, XINPUT_GAMEPAD_A)) {
        if (current.selectedIndex == static_cast<int>(SoundAction::Back)) {
            PopMenu();
            return;
        }
    }

    if (soundTitleSprite_) soundTitleSprite_->Update();

    const Vector2& baseBtnSize = config_.soundBtnSize;
    const auto& positions = config_.soundBtnPositions;

    SetupItemSprite(bgmVolumeSprite_.get(), positions[0], current.selectedIndex == 0, baseBtnSize);
    SetupItemSprite(seVolumeSprite_.get(), positions[1], current.selectedIndex == 1, baseBtnSize);
    SetupItemSprite(soundBackSprite_.get(), positions[2], current.selectedIndex == 2, config_.soundBackBtnSize);

    // 音量バーの更新
    bgmBarBg_->SetPosition(config_.bgmBarPos);
    bgmBarBg_->Update();

    bgmBarFill_->SetPosition(config_.bgmBarPos);
    bgmBarFill_->SetSize({ (std::max)(1.0f, config_.volumeBarFillMaxWidth * bgmVolume_), config_.volumeBarSize.y });
    bgmBarFill_->Update();

    seBarBg_->SetPosition(config_.seBarPos);
    seBarBg_->Update();

    seBarFill_->SetPosition(config_.seBarPos);
    seBarFill_->SetSize({ (std::max)(1.0f, config_.volumeBarFillMaxWidth * seVolume_), config_.volumeBarSize.y });
    seBarFill_->Update();

    // カーソル位置
    Vector2 selPos = positions[current.selectedIndex];
    float leftOffset = (current.selectedIndex == 2) ? config_.soundBackCursorOffsetX : config_.soundCursorLeftOffsetX;
    float rightOffset = (current.selectedIndex == 2) ? config_.soundBackCursorOffsetX : config_.soundCursorRightOffsetX;

    float starPulse = 1.0f + config_.starPulseAmp * std::sin(animTimer_ * config_.starPulseSpeed);
    Vector2 starSize = { config_.starSize * starPulse, config_.starSize * starPulse };

    cursorLeft_->SetPosition({ selPos.x - leftOffset, selPos.y });
    cursorLeft_->SetSize(starSize);
    cursorLeft_->SetRotation(animTimer_ * config_.starRotateSpeed);
    cursorLeft_->Update();

    cursorRight_->SetPosition({ selPos.x + rightOffset, selPos.y });
    cursorRight_->SetSize(starSize);
    cursorRight_->SetRotation(-animTimer_ * config_.starRotateSpeed);
    cursorRight_->Update();
}

void PauseMenu::Draw()
{
    if (!isPaused_ || menuStack_.empty()) return;

    // 共通の背景枠
    if (backdropSprite_) backdropSprite_->Draw();
    if (boardBackSprite_) boardBackSprite_->Draw();
    if (boardInnerSprite_) boardInnerSprite_->Draw();
    if (headerPlateSprite_) headerPlateSprite_->Draw();

    MenuState& current = menuStack_.top();
    switch (current.menuId) {
    case MenuId::PauseMain:
        if (pauseTitleSprite_) pauseTitleSprite_->Draw();
        if (resumeSprite_) resumeSprite_->Draw();
        if (optionsSprite_) optionsSprite_->Draw();
        if (retrySprite_) retrySprite_->Draw();
        if (titleSprite_) titleSprite_->Draw();
        if (cursorLeft_) cursorLeft_->Draw();
        if (cursorRight_) cursorRight_->Draw();
        break;

    case MenuId::Options:
        if (optionsTitleSprite_) optionsTitleSprite_->Draw();
        if (soundSettingSprite_) soundSettingSprite_->Draw();
        if (optionBackSprite_) optionBackSprite_->Draw();
        if (cursorLeft_) cursorLeft_->Draw();
        if (cursorRight_) cursorRight_->Draw();
        break;

    case MenuId::Sound:
        if (soundTitleSprite_) soundTitleSprite_->Draw();
        if (bgmVolumeSprite_) bgmVolumeSprite_->Draw();
        if (bgmBarBg_) bgmBarBg_->Draw();
        if (bgmBarFill_) bgmBarFill_->Draw();
        if (seVolumeSprite_) seVolumeSprite_->Draw();
        if (seBarBg_) seBarBg_->Draw();
        if (seBarFill_) seBarFill_->Draw();
        if (soundBackSprite_) soundBackSprite_->Draw();
        if (cursorLeft_) cursorLeft_->Draw();
        if (cursorRight_) cursorRight_->Draw();
        break;
    }
}
