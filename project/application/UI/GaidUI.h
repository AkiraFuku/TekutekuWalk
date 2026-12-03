#pragma once
#include "Vector2.h"
#include <memory>
#include <string>

class Player;
namespace F9Engine { class Sprite; }

class GaidUI
{
public:
    GaidUI() = default;
    ~GaidUI() = default;

    void Initialize(Player* player);
    void Update();
    void Draw();

    // プレイヤー設定
    void SetPlayer(Player* player) { player_ = player; }

    // ガイドUI全体の基準位置・サイズ設定
    void SetBasePosition(const F9Engine::Vector2& position) { basePosition_ = position; }
    void SetGuideSize(const F9Engine::Vector2& size) { guideSize_ = size; }
    void SetSpacing(float spacing) { spacing_ = spacing; }

    const F9Engine::Vector2& GetBasePosition() const { return basePosition_; }

private:
    Player* player_ = nullptr;

    // 各操作ガイド用スプライト
    std::unique_ptr<F9Engine::Sprite> moveSprite_ = nullptr;
    std::unique_ptr<F9Engine::Sprite> attackSprite_ = nullptr;
    std::unique_ptr<F9Engine::Sprite> jumpSprite_ = nullptr;
    std::unique_ptr<F9Engine::Sprite> shootSprite_ = nullptr;
    std::unique_ptr<F9Engine::Sprite> aimSprite_ = nullptr;

    // 表示フラグ
    bool isAimMode_ = false;

    // 配置・サイズ設定（画面右下付近を想定）
    F9Engine::Vector2 basePosition_ = { 0.0f, 620.0f }; // 基準座標
    F9Engine::Vector2 guideSize_ = { 256.0f, 96.0f };       // 各スプライトのサイズ
    float spacing_ = 320.0f;                      // アイコン同士の間隔
};
