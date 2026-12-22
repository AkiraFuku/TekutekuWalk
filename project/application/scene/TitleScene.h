#pragma once
#include"MathFunction.h"
#include "Sprite.h"
#include"Object3D.h"
#include "Model.h"
#include "Camera.h"
#include "ParticleEmitter.h"
#include "Audio.h"
#include "TextureManager.h"

#include "Scene.h"
#include <memory>
#include "Audio.h"

#include "SkyBox.h"

#include "Animation.h"
#include "Terrain.h"
#include "StageBackground.h"

using namespace F9Engine;

class Phase;
namespace F9Engine { class PbdCloth2D; }



class TitleScene :public Scene
{
public:
    TitleScene();
    ~TitleScene();

    void Initialize()override;
    void Finalize()override;
    void Update()override;
    void Draw()override;
    const char* GetSceneName() const override { return "TitleScene"; }
    bool SaveSceneConfig() override;
    bool LoadSceneConfig() override;


private:
    std::unique_ptr<Camera> camera_;

    std::unique_ptr<Sprite> sprite_;
    std::unique_ptr<Object3d> object3d_;
    std::unique_ptr<Animation> animation_;

    // 平原テライン・背景シリンダ
    std::unique_ptr<Terrain> terrain_;
    std::unique_ptr<StageBackground> stageBackground_;
    float walkAnimTimer_ = 0.0f;
    Vector2 terrainUvOffset_ = { 0.0f, 0.0f };
    float terrainScrollSpeed_ = 0.55f;

    // シネマティック・カメラワーク用パラメータ
    float cameraSwingTimer_ = 0.0f;       // スイング用経過時間
    float cameraBaseYaw_ = 0.52f;         // 基準方位角（斜め前方）
    float cameraSwingRange_ = 0.38f;      // 左右スイング振幅（ラジアン）
    float cameraSwingSpeed_ = 0.35f;      // スイング速度
    float cameraOrbitRadius_ = 5.8f;      // キャラクターからの距離
    float cameraHeight_ = 2.15f;          // カメラの高さ（少し俯瞰）
    float cameraTargetHeight_ = 0.90f;    // 注視点の高さオフセット（キャラを画面下寄りへ）
    Vector3 characterPos_ = { 0.0f, 0.50f, 0.0f }; // キャラクター座標

    // タイトルロゴスプライト（画面上部中央）
    std::unique_ptr<Sprite> titleLogoSprite_;
    Vector2 titleLogoPos_ = { 640.0f, 155.0f };
    Vector2 titleLogoBaseSize_ = { 560.0f, 180.0f };
    float logoAnimTimer_ = 0.0f;

    // 2D PBDクロス（互換用、非表示）
    std::unique_ptr<PbdCloth2D> cloth2D_;
    Vector2 cloth2DPos_ = { 640.0f, 200.0f };    // 画面中央
    Vector2 cloth2DSize_ = { 1280.0f, 720.0f };  // 画面全体サイズ
    Vector2 cloth2DAnchor_ = { 0.5f, 0.5f };     // 中央基準
    float cloth2DRotation_ = 0.0f;
    bool cloth2DWindEnabled_ = true;
    float cloth2DWindStrength_ = 180.0f;         // 2D風の強さ
    int cloth2DPinMode_ = 2;                     // 0: 左右2点, 1: 上辺全体, 2: 四隅固定
    float cloth2DK_ = 0.15f;                     // バネ剛性
    Vector2 cloth2DGravity_ = { 0.0f, 150.0f };  // 四隅固定用の適度な重力

    bool isDebugCamera_ = false;
    std::unique_ptr<SkyBox> skyBox;

    Audio::SoundHandle  handle_ = 0;
    float fadeInDuration_ = 5.0f;
    float bgmVolume_ = 0.5f;
};

