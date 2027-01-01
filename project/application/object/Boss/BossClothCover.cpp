#include "BossClothCover.h"
#include "Camera.h"
#include <algorithm>

using namespace F9Engine;

void BossClothCover::Initialize(Camera* camera, float bodyRadius, float weakOffsetZ, float weakRadius) {
    cloth_ = std::make_unique<PbdCloth>();

    // ボス本体中心を原点とするローカル空間で、本体前面上部から下へ垂れ下がる布を生成
    // 初期位置を弱点先端よりわずかに前方へ配置し、初期化直後から突き抜けないようにする
    const float halfWidth = 2.35f;
    const float topY = 2.35f;
    const float bottomY = -2.05f;
    const float frontZ = (std::max)(bodyRadius + 0.35f, weakOffsetZ + weakRadius + 0.25f);

    Vector3 startPos = { -halfWidth, topY,    frontZ };
    Vector3 endPos   = {  halfWidth, bottomY, frontZ };
    cloth_->Initialize(
        startPos,
        endPos,
        11,     // 横格子数（曲面に滑らかに沿わせる）
        9,      // 縦格子数
        0.24f,  // 剛性 k
        1.0f / 60.0f,
        0.05f,  // 減衰
        { 0.0f, -15.0f, 0.0f }
    );

    // 上端をピン留めしてカーテン状に垂らす
    cloth_->PinTopEdge(true);

    // 本体球＋弱点球のコライダーをローカル空間で登録し、突き抜けを防止しつつ体に沿わせる
    cloth_->ClearSphereColliders();
    Sphere bodySphere{};
    bodySphere.center = { 0.0f, 0.0f, 0.0f };
    bodySphere.radius = bodyRadius + 0.22f;
    cloth_->AddSphereCollider(bodySphere);

    Sphere weakSphere{};
    weakSphere.center = { 0.0f, 0.0f, weakOffsetZ };
    weakSphere.radius = weakRadius + 0.22f;
    cloth_->AddSphereCollider(weakSphere);

    cloth_->SetTexture("resources/textures/common/white.png");
    cloth_->SetColor(closedColor_);
    cloth_->SetEnableLighting(true);
    cloth_->SetCamera(camera);
    cloth_->SetWind({ 0.0f, 0.0f, -4.5f }, 0.35f);

    // 初期状態から本体・弱点の曲面に沿った状態へ落ち着かせるため数ステップ事前シミュレーション
    for (int i = 0; i < 20; ++i) {
        cloth_->Update();
    }

    isOpen_ = false;
}

void BossClothCover::SetCamera(Camera* camera) {
    if (cloth_) {
        cloth_->SetCamera(camera);
    }
}

void BossClothCover::SetOpen(bool open) {
    isOpen_ = open;
}

void BossClothCover::SetVisible(bool visible) {
    if (cloth_) {
        cloth_->SetVisible(visible);
    }
}

void BossClothCover::Update(const Vector3& bodyCenterPos, float bodyYaw, float dt) {
    (void)dt;
    if (!cloth_) {
        return;
    }

    if (isOpen_) {
        // 手のスタン中：上方向＋前面方向への強い風で布をバサッとめくり上げて弱点を露出
        cloth_->SetGravity({ 0.0f, 6.0f, 0.0f });
        cloth_->SetWind({ 0.0f, 38.0f, 28.0f }, 3.0f);
        cloth_->SetColor(openColor_);
    } else {
        // 通常時：下向き重力＋本体方向への風で、ボス本体と弱点の曲面に沿ってピタッと覆う
        cloth_->SetGravity({ 0.0f, -15.0f, 0.0f });
        cloth_->SetWind({ 0.0f, 0.0f, -4.5f }, 0.35f);
        cloth_->SetColor(closedColor_);
    }

    cloth_->SetTranslate(bodyCenterPos);
    cloth_->SetRotate({ 0.0f, bodyYaw, 0.0f });
    cloth_->Update();
}

void BossClothCover::Draw() {
    if (cloth_) {
        cloth_->Draw();
    }
}
