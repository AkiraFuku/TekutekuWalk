#pragma once
#include "PbdCloth.h"
#include "Vector3.h"
#include "Vector4.h"
#include <memory>

namespace F9Engine { class Camera; }

/// <summary>
/// ボス本体の弱点を隠す PBD 布カバー
/// 通常時は重力で垂れ下がって弱点を隠し、手のスタン時は強い上向き風で物理的にめくれ上がる
/// </summary>
class BossClothCover {
public:
    BossClothCover() = default;
    ~BossClothCover() = default;

    void Initialize(F9Engine::Camera* camera, float bodyRadius, float weakOffsetZ, float weakRadius);
    void SetCamera(F9Engine::Camera* camera);
    void SetOpen(bool open);
    bool IsOpen() const { return isOpen_; }

    /// <summary>
    /// ボス本体の中心ワールド位置・向きに合わせて布と球体コライダーを更新
    /// </summary>
    void Update(const F9Engine::Vector3& bodyCenterPos, float bodyYaw, float dt);
    void Draw();

    void SetVisible(bool visible);

private:
    std::unique_ptr<F9Engine::PbdCloth> cloth_;
    bool isOpen_ = false;
    F9Engine::Vector4 closedColor_ = { 0.82f, 0.78f, 0.68f, 1.0f };
    F9Engine::Vector4 openColor_ = { 0.96f, 0.90f, 0.76f, 1.0f };
};
