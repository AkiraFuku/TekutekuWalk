#include "Projectile.h"
#include "Enemy.h"
#include "GameScene.h"
#include "RailMover.h"
#include "RailPath.h"
#include "ModelManager.h"
#include "Collider.h"
#include "Scene.h"
#include "DrawFunction.h"
#include "Physics.h"
#include "JsonConfigHelper.h"
#include "JsonManager.h"
#include "Logger.h"
#include "GpuParticleManager.h"
#include <algorithm>
#include <cmath>

#ifdef USE_IMGUI
#include "imgui.h"
#include "EditorManager.h"
#endif

using namespace F9Engine;

namespace {
bool IsTargetStillValid(Scene* scene, Enemy* target) {
    if (!scene || !target) {
        return false;
    }
    auto* gameScene = dynamic_cast<GameScene*>(scene);
    if (!gameScene) {
        return false;
    }
    for (const auto& enemyPtr : gameScene->GetEnemies()) {
        if (enemyPtr.get() == target) {
            return !target->IsDead() && !target->IsDeathFinished();
        }
    }
    return false;
}

Vector3 RotateVectorAroundAxis(const Vector3& v, const Vector3& unitAxis, float angleRad) {
    float c = std::cos(angleRad);
    float s = std::sin(angleRad);
    Vector3 term1 = Multiply(c, v);
    Vector3 term2 = Multiply(s, Cross(unitAxis, v));
    Vector3 term3 = Multiply(Dot(unitAxis, v) * (1.0f - c), unitAxis);
    return Add(Add(term1, term2), term3);
}
} // namespace


void Projectile::LoadGlobalConfig(const std::string& filePath) {
    JsonConfigHelper::LoadConfig("GameObjectsConfig", filePath, "Projectile", [](const nlohmann::json& root) {
        if (!root.contains("projectile")) return;

        const auto& j = root["projectile"];
        sConfig.modelPath = j.value("modelPath", sConfig.modelPath);
        if (j.contains("scale") && j["scale"].is_array() && j["scale"].size() >= 3) {
            sConfig.scale.x = j["scale"][0].get<float>();
            sConfig.scale.y = j["scale"][1].get<float>();
            sConfig.scale.z = j["scale"][2].get<float>();
        }
        sConfig.radius = j.value("radius", sConfig.radius);
        sConfig.lifeTimer = j.value("lifeTimer", sConfig.lifeTimer);
        sConfig.gravity = j.value("gravity", sConfig.gravity);
        sConfig.drag = j.value("drag", sConfig.drag);
    });
}

void Projectile::SaveGlobalConfig(const std::string& filePath) {
    auto jsonMgr = JsonManager::GetInstance();
    nlohmann::json root;
    if (jsonMgr->Load("GameObjectsConfig", filePath)) {
        root = jsonMgr->Get("GameObjectsConfig");
    }

    root["projectile"] = {
        {"modelPath", sConfig.modelPath},
        {"scale", {sConfig.scale.x, sConfig.scale.y, sConfig.scale.z}},
        {"radius", sConfig.radius},
        {"lifeTimer", sConfig.lifeTimer},
        {"gravity", sConfig.gravity},
        {"drag", sConfig.drag}
    };

    jsonMgr->Save(filePath, root);
}

void Projectile::ImGuiDrawDebugInfo() {
#ifdef USE_IMGUI
    EditorManager::GetInstance()->RegisterInspectorItem("ProjectileConfig", "Projectile Config", "Configs", []() {
        ImGui::Text("--- Projectile Global Config ---");

        if (ImGui::Button("Save Projectile Config")) {
            SaveGlobalConfig();
        }
        ImGui::SameLine();
        if (ImGui::Button("Reload")) {
            LoadGlobalConfig();
        }

        ImGui::SliderFloat3("Scale", &sConfig.scale.x, 0.05f, 3.0f);
        ImGui::SliderFloat("Radius", &sConfig.radius, 0.05f, 3.0f);
        ImGui::SliderInt("Life Timer (frames)", &sConfig.lifeTimer, 5, 180);
        ImGui::SliderFloat("Gravity (Bullet Drop)", &sConfig.gravity, -0.05f, 0.0f, "%.4f");
        ImGui::SliderFloat("Air Drag", &sConfig.drag, 0.90f, 1.0f, "%.3f");
    });
#endif
}

Projectile::Projectile() {
    railMover_ = std::make_unique<RailMover>();
    object_ = std::make_unique<Object3d>();
}

CollisionCategory Projectile::GetCategory() const {
    switch (owner_) {
    case ProjectileOwner::Player:
        return CollisionCategory::kPlayerProjectile;
    case ProjectileOwner::Enemy:
        return CollisionCategory::kEnemyProjectile;
    default:
        return CollisionCategory::kPlayerProjectile; // デフォルトはプレイヤー弾とする
    }
}
Projectile::~Projectile() = default;

void Projectile::Initialize(const RailPath* path, const ProjectileSpawnParam& param, ProjectileOwner owner) {
    static bool s_loaded = false;
    if (!s_loaded) {
        LoadGlobalConfig();
        s_loaded = true;
    }

    owner_ = owner; // 持ち主を保存
    damage_ = (std::max)(1, param.damage);
    damagePopup_ = (std::max)(1, param.damagePopup);
    isRocketPunch_ = param.isRocketPunch;

    useFree3DMove_ = param.useFree3DMove;
    isHoming_ = param.isHoming;
    homingTarget_ = param.homingTarget;
    homingTurnRate_ = param.homingTurnRate;
    homingAccel_ = param.homingAccel;
    homingMaxSpeed_ = (param.homingMaxSpeed > 0.0f) ? param.homingMaxSpeed : param.speed3D;

    speed_ = param.speed * param.direction.x;

    // 2. 高度方向の速度（Y方向の入力に基づき設定）
    velocityY_ = param.speed * param.direction.y;

    if (param.useCustomParams) {
        radius_ = param.radius;
        lifeTimer_ = param.lifeTimer;
        baseScale_ = param.scale;
        gravity_ = param.gravity;
        drag_ = param.drag;
    } else {
        radius_ = sConfig.radius;
        lifeTimer_ = sConfig.lifeTimer;
        baseScale_ = sConfig.scale;
        gravity_ = sConfig.gravity;
        drag_ = sConfig.drag;
    }

    // モデルの初期化
    object_->Initialize();
    const std::string& modelToUse =
        (param.useCustomParams && !param.modelPath.empty()) ? param.modelPath : sConfig.modelPath;
    object_->SetModel(modelToUse);
    if (isRocketPunch_) {
        object_->SetTexture("resources/textures/common/white.png");
        object_->SetEnableLighting(true);
    }
    object_->SetScale(baseScale_);
    if (param.useCustomParams) {
        object_->SetModelColor(param.color);
    }

    // レール設定
    railMover_->SetPath(path);

    if (useFree3DMove_) {
        worldPos_ = param.worldStartPos;
        worldY_ = worldPos_.y;
        Vector3 dir3D = (Length(param.initialDirection3D) > 0.0001f)
                            ? Normalize(param.initialDirection3D)
                            : Vector3{ 0.0f, 0.0f, 1.0f };
        velocity3D_ = Multiply(param.speed3D, dir3D);

        float initYaw = std::atan2(dir3D.x, dir3D.z);
        float horizDist = std::sqrt(dir3D.x * dir3D.x + dir3D.z * dir3D.z);
        float initPitch = -std::atan2(dir3D.y, (std::max)(horizDist, 0.0001f));
        object_->SetRotate({ initPitch, initYaw, 0.0f });
        object_->SetTranslate(worldPos_);
    } else {
        railMover_->SetProgress(param.position.x);
        worldY_ = param.position.y;

        // 初期向きをレール進行方向と仰角に合わせて設定
        Vector3 railDir = railMover_->GetCurrentDirection();
        if (param.direction.x < 0.0f) {
            railDir = Multiply(-1.0f, railDir);
        }
        float initYaw = (Length(railDir) > 0.001f) ? std::atan2(railDir.x, railDir.z) : 0.0f;
        float initPitch = -std::atan2(param.direction.y, std::abs(param.direction.x));
        object_->SetRotate({ initPitch, initYaw, 0.0f });

        // 初期位置を設定
        Vector3 railPos = railMover_->GetCurrentPosition();
        worldPos_ = { railPos.x, worldY_, railPos.z };
        object_->SetTranslate(worldPos_);
    }

    auto collider = std::make_unique<Collider>();
    collider->Initialize(this, radius_);
    SetCollider(std::move(collider));

    // 生成直後のフレームで単位行列のまま画面前に描画されるのを防ぐため初期WVPを確定
    if (object_) {
        if (camera_) {
            object_->SetCamera(camera_);
        }
        object_->Update();
    }
    if (Collider* col = GetCollider()) {
        col->Update();
    }
}

void Projectile::Update() {
#ifdef USE_IMGUI
    ImGuiDrawDebugInfo();
#endif

    if (isDead_) return;

    Vector3 prevPos = GetWorldPosition();
    Vector3 finalPos = prevPos;

    if (useFree3DMove_) {
        // 3Dフリー移動＋3Dホーミング（レール上にいない敵にも対応）
        if (isHoming_ && homingTarget_ != nullptr) {
            if (!IsTargetStillValid(scene_, homingTarget_)) {
                homingTarget_ = nullptr; // 撃破・消滅後は誘導を解除してそのまま直進
            } else {
                Vector3 toTarget = Subtract(homingTarget_->GetWorldPosition(), worldPos_);
                float dist = Length(toTarget);
                if (dist > 0.001f) {
                    Vector3 desiredDir = Multiply(1.0f / dist, toTarget);
                    float curSpeed = Length(velocity3D_);
                    Vector3 curDir = (curSpeed > 0.001f) ? Multiply(1.0f / curSpeed, velocity3D_) : desiredDir;

                    float dot = std::clamp(Dot(curDir, desiredDir), -1.0f, 1.0f);
                    float angle = std::acos(dot);
                    float maxStep = homingTurnRate_ * timeScale_;

                    Vector3 nextDir = desiredDir;
                    if (angle > maxStep && angle > 0.0001f) {
                        Vector3 axis = Cross(curDir, desiredDir);
                        float axisLen = Length(axis);
                        if (axisLen < 0.0001f) {
                            Vector3 up = (std::abs(curDir.y) < 0.9f) ? Vector3{ 0.0f, 1.0f, 0.0f } : Vector3{ 1.0f, 0.0f, 0.0f };
                            axis = Normalize(Cross(curDir, up));
                        } else {
                            axis = Multiply(1.0f / axisLen, axis);
                        }
                        nextDir = Normalize(RotateVectorAroundAxis(curDir, axis, maxStep));
                    }

                    float nextSpeed = (std::min)(curSpeed + homingAccel_ * timeScale_, homingMaxSpeed_);
                    velocity3D_ = Multiply(nextSpeed, nextDir);
                }
            }
        }

        // 重力・抵抗の適用（ロケットパンチ時は gravity=0, drag=1）
        velocity3D_ = Multiply(std::pow(drag_, timeScale_), velocity3D_);
        velocity3D_.y += gravity_ * timeScale_;

        worldPos_ = Add(worldPos_, Multiply(timeScale_, velocity3D_));
        worldY_ = worldPos_.y;
        finalPos = worldPos_;
    } else {
        // 1. 空気抵抗によるわずかな減速と、重力による弾道落下（Bullet Drop）
        speed_ *= std::pow(drag_, timeScale_);
        velocityY_ += gravity_ * timeScale_;

        // 2. レール上の位置と高度を更新
        railMover_->Advance(speed_ * timeScale_);
        worldY_ += velocityY_ * timeScale_;

        // 非ループのレール端（始点0.0 / 終点 GetMaxT()）に到達したら即座に消滅
        const RailPath* path = railMover_->GetRailPath();
        if (path && !path->IsLoop()) {
            float prog = railMover_->GetProgress();
            float maxT = path->GetMaxT();
            if (maxT > 0.0f && (prog <= 0.0005f || prog >= maxT - 0.0005f)) {
                isDead_ = true;
                return;
            }
        }

        // 3. 座標の合成
        Vector3 railPos = railMover_->GetCurrentPosition();
        finalPos = { railPos.x, worldY_, railPos.z }; // 更新された worldY_ を使う
        worldPos_ = finalPos;
    }

    // 4. 壁・地形との衝突判定（めり込む前に判定し、衝突した場合は潜った座標に更新せず消滅）
    if (CheckMapCollision(prevPos, finalPos)) {
        if (isRocketPunch_) {
            GpuParticleManager::GetInstance()->Emit("EnemyDefeat", finalPos);
        }
        isDead_ = true;
        return;
    }

    // 5. 3D移動ベクトルから弾頭の向き（Yaw / Pitch）を算出して飛翔方向へ真っ直ぐ向ける
    Vector3 moveVec = Subtract(finalPos, prevPos);
    float moveLen = Length(moveVec);
    if (moveLen > 0.0001f) {
        float yaw = std::atan2(moveVec.x, moveVec.z);
        float horizontalDist = std::sqrt(moveVec.x * moveVec.x + moveVec.z * moveVec.z);
        float pitch = -std::atan2(moveVec.y, (std::max)(horizontalDist, 0.0001f));
        object_->SetRotate({ pitch, yaw, 0.0f });

        Vector3 forward{ moveVec.x / moveLen, moveVec.y / moveLen, moveVec.z / moveLen };
        if (isRocketPunch_) {
            Vector3 backDir{ -forward.x, -forward.y, -forward.z };
            Vector3 jetPos{
                finalPos.x + backDir.x * 0.35f,
                finalPos.y + backDir.y * 0.35f,
                finalPos.z + backDir.z * 0.35f
            };
            GpuParticleManager::GetInstance()->Emit("PlayerDash", jetPos, backDir);
        } else {
            // 弾の飛翔軌道に沿ってらせん状シリンダーエフェクトを発生させる
            Vector3 spawnPos{
                prevPos.x + moveVec.x * 0.2f,
                prevPos.y + moveVec.y * 0.2f,
                prevPos.z + moveVec.z * 0.2f
            };
            GpuParticleManager::GetInstance()->Emit("BulletSpiral", spawnPos, forward);
        }
    }

    // 6. 消滅直前（残り6フレーム）は曳光剤が燃え尽きるように弾体を細く収束させる
    constexpr int kFadeFrames = 6;
    if (lifeTimer_ <= kFadeFrames) {
        float fadeRatio = static_cast<float>((std::max)(lifeTimer_, 0)) / static_cast<float>(kFadeFrames);
        object_->SetScale({
            baseScale_.x * fadeRatio,
            baseScale_.y * fadeRatio,
            baseScale_.z
        });
    } else {
        object_->SetScale(baseScale_);
    }

    object_->SetTranslate(finalPos);

    object_->Update();
    if (auto* col = GetCollider()) {
        col->Update();
    }

    lifeAccum_ += timeScale_;
    while (lifeAccum_ >= 1.0f) {
        lifeAccum_ -= 1.0f;
        if (--lifeTimer_ <= 0) {
            isDead_ = true;
            break;
        }
    }
}
void Projectile::Draw() {
    if (isDead_) return;
    object_->Draw();
}

Vector3 Projectile::GetWorldPosition() const {
    return object_ ? object_->GetTranslate() : Vector3{ 0.0f, 0.0f, 0.0f };
}

void Projectile::OnCollision(GameObject* other) {
    other; // 使わない場合は警告回避のために記述
    if (isRocketPunch_ && !isDead_) {
        GpuParticleManager::GetInstance()->Emit("EnemyDefeat", GetWorldPosition());
    }
    isDead_ = true; // 敵に当たったら1回で確実に消滅（貫通しない）
}

bool Projectile::CheckMapCollision(const Vector3& prevPos, const Vector3& finalPos) {
    if (!scene_ || isDead_) return false;

    const auto& triangles = scene_->GetTriangle();
    if (triangles.empty()) return false;

    Vector3 moveVec = Subtract(finalPos, prevPos);
    float moveDist = Length(moveVec);
    if (moveDist <= 0.0001f) return false;

    // 移動線分レイ（進行方向に半径分少し伸ばすことで、めり込む前に衝突判定を取る）
    Vector3 moveDir = Normalize(moveVec);
    Ray ray;
    ray.origin = prevPos;
    ray.diff = Multiply(moveDist + radius_, moveDir);

    // 現在位置での球体データ（めり込み判定用）
    // 3Dホーミング中のロケットパンチは床かすりでの誤爆を防ぐため地形判定球を絞る
    float mapCheckRadius = (isRocketPunch_ && isHoming_) ? (radius_ * 0.35f) : radius_;
    Sphere sphere = { finalPos, mapCheckRadius };

    for (const auto& tri : triangles) {
        // すり抜け足場(isOneway)は弾が貫通
        if (tri.isOneway) {
            continue;
        }

        // 1. 移動線分レイによる交差判定
        float dist = 0.0f;
        Vector3 hitPoint = {};
        RayTriangleCollisionResult result;
        if (CheckRayTriangle(ray, tri, &dist, &hitPoint, &result)) {
            if (result == RayTriangleCollisionResult::FrontFace || result == RayTriangleCollisionResult::BackFace) {
                // レイの有効範囲内でヒットしたら消滅
                if (dist >= 0.0f && dist <= 1.0f) {
                    return true;
                }
            }
        }

        // 2. 球体 vs 三角形の近接・交差判定（球の下面や側面が地面に接触した場合の検知）
        Vector3 closestPt = {};
        if (Physics::Intersect(sphere, tri, &closestPt)) {
            return true;
        }
    }
    return false;
}
