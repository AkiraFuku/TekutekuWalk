#include "GoalObject.h"
#include "RailMover.h"
#include "ModelManager.h"
#include "PrimitiveDrawer.h"
#include "Player.h"
#include "Collider.h"
#include "DXCommon.h"
#include "JsonConfigHelper.h"
#include "Logger.h"

#ifdef USE_IMGUI
#include "imgui.h"
#include "EditorManager.h"
#endif

using namespace F9Engine;


namespace {
void BindGoalConfig(JsonConfigHelper::JsonBinder& b, GoalObject::GoalConfig& cfg) {
    b.Field("modelDir", cfg.modelDir);
    b.Field("modelFile", cfg.modelFile);
    b.Field("radius", cfg.radius);
    b.Field("rotateSpeed", cfg.rotateSpeed);
}
} // namespace

void GoalObject::LoadGlobalConfig(const std::string& filePath) {
    JsonConfigHelper::LoadSectionWithBinder("GameObjectsConfig", filePath, "goal", [](auto& b) {
        BindGoalConfig(b, sConfig);
    });
}

void GoalObject::SaveGlobalConfig(const std::string& filePath) {
    JsonConfigHelper::SaveSectionWithBinder("GameObjectsConfig", filePath, "goal", [](auto& b) {
        BindGoalConfig(b, sConfig);
    });
}

void GoalObject::ImGuiDrawDebugInfo() {
#ifdef USE_IMGUI
    EditorManager::GetInstance()->RegisterInspectorItem("GoalConfig", "Goal Config", "Configs", []() {
        ImGui::Text("--- Goal Global Config ---");

        if (ImGui::Button("Save Goal Config")) {
            SaveGlobalConfig();
        }
        ImGui::SameLine();
        if (ImGui::Button("Reload")) {
            LoadGlobalConfig();
        }

        ImGui::SliderFloat("Radius", &sConfig.radius, 0.1f, 3.0f);
        ImGui::SliderFloat("Rotate Speed", &sConfig.rotateSpeed, 0.0f, 20.0f);
    });
#endif
}

GoalObject::GoalObject() = default;
GoalObject::~GoalObject() = default;

void GoalObject::Initialize() {
    static bool s_loaded = false;
    if (!s_loaded) {
        LoadGlobalConfig();
        s_loaded = true;
    }

    radius_ = sConfig.radius;

    object_ = std::make_unique<Object3d>();
    ModelManager::GetInstance()->LoadModel(sConfig.modelDir, sConfig.modelFile);
    object_->Initialize();
    object_->SetModel(sConfig.modelFile);

    railMover_ = std::make_unique<RailMover>();
    auto collider = std::make_unique<Collider>();
    collider->Initialize(this, radius_);
    SetCollider(std::move(collider));
}

void GoalObject::SetRail(RailPath* rail) {

    if (railMover_) {
        railMover_->SetPath(rail);
        object_->SetTranslate(railMover_->GetCurrentPosition());
    }
}

void GoalObject::SetRailPosition(const Vector2& position) {
    if (railMover_) {
        float progress = position.x; // 進捗をx成分から取得（例）
        worldY_=position.y;


        railMover_->SetProgress(progress); // 進捗をRailMoverにバインド 
        // 初期座標の更新
        Vector3 railPos = railMover_->GetCurrentPosition();
        object_->SetTranslate({ railPos.x, railPos.y + position.y, railPos.z });
        object_->Update();
    }
}

void GoalObject::SetCamera(Camera* camera) {
     //if (railMover_) {
     //    object_->SetTranslate(railMover_->GetCurrentPosition());
     //}
    if (object_) object_->SetCamera(camera);
}

void GoalObject::Update() {
#ifdef USE_IMGUI
    ImGuiDrawDebugInfo();
#endif

    if (railMover_) {
        Vector3 pos = railMover_->GetCurrentPosition();
        pos.y += worldY_;
        // SetRailPositionで設定した Yオフセット（レールからの高さ）を反映
        object_->SetTranslate(pos);

    }

    object_->Update();
}

void GoalObject::Draw() {
     object_->Draw();

    Vector4 color = isCleared_ ? Vector4{ 0.0f, 1.0f, 0.0f, 1.0f } : Vector4{ 1.0f, 1.0f, 0.0f, 1.0f };

    Sphere collisionSphere = { object_->GetTranslate(), radius_, {0,0,0,1} };
    PrimitiveDrawer::GetInstance()->DrawSphere(collisionSphere, color);
}

void GoalObject::OnCollision(GameObject* other) {
    if (other->GetCategory() == CollisionCategory::kPlayer) {
        isCleared_ = true;
    }

}

