#include "Enemy.h"
#include "EditorManager.h"
#include "EnemyBehavior.h"
#include "EnemyState.h"
#include "RailMover.h"
#include <format>
#ifdef USE_IMGUI
#include "imgui.h"
#endif

using namespace F9Engine;

void Enemy::ImGuiDrawDebugInfo() {
#ifdef USE_IMGUI
  std::string enemyId = std::format("Enemy_{:x}", reinterpret_cast<uintptr_t>(this));
  std::string enemyLabel = std::format("Enemy ({})", behaviorHolder_ ? behaviorHolder_.GetName() : "Normal");
  EditorManager::GetInstance()->RegisterInspectorItem(enemyId, enemyLabel, "Enemies", [this]() {
    // 敵の基本情報 & Transform編集
    if (object_) {
      if (ImGui::CollapsingHeader("Transform (時間停止中も編集可)", ImGuiTreeNodeFlags_DefaultOpen)) {
        Vector3 pos = object_->GetTranslate();
        Vector3 rot = object_->GetRotate();
        Vector3 scl = object_->GetScale();
        bool changed = false;
        if (ImGui::DragFloat3("Translate", &pos.x, 0.05f)) {
          object_->SetTranslate(pos);
          worldY_ = pos.y;
          changed = true;
        }
        if (ImGui::DragFloat3("Rotate", &rot.x, 0.02f)) {
          object_->SetRotate(rot);
          changed = true;
        }
        if (ImGui::DragFloat3("Scale", &scl.x, 0.02f)) {
          object_->SetScale(scl);
          changed = true;
        }
        if (changed) {
          object_->Update();
        }
      }
    }

    // レールの進捗
    if (railMover_) {
      ImGui::Text("Rail Progress: %.2f", railMover_->GetProgress());
      Vector3 dir = railMover_->GetCurrentDirection();
      ImGui::Text("Direction: (%.2f, %.2f, %.2f)", dir.x, dir.y, dir.z);
    }

    ImGui::Separator();
    ImGui::Text("--- Config File Actions ---");
    if (ImGui::Button("Save Enemy Config to JSON")) {
      SaveConfig();
    }
    ImGui::SameLine();
    if (ImGui::Button("Reload from JSON")) {
      LoadConfig();
      ApplyColliderConfig();
    }

    ImGui::Separator();
    ImGui::Text("--- Movement Parameters ---");
    if (ImGui::SliderFloat("Move Speed", &config_.movement.moveSpeed, 0.5f, 30.0f,
                           "%.1f m/s")) {
      moveSpeed_ = config_.movement.moveSpeed;
    }
    ImGui::SliderFloat("Gravity", &config_.movement.gravity, -120.0f, -10.0f,
                       "%.1f");
    ImGui::SliderFloat("Gravity Scale", &config_.movement.gravityScale, 0.1f,
                       5.0f, "%.2f");
    ImGui::SliderFloat("Turn Cooldown", &config_.movement.turnCooldown, 0.05f,
                       2.0f, "%.2f s");
    ImGui::SliderFloat("Height Offset", &config_.movement.heightOffset, -0.5f,
                       2.0f, "%.2f m");

    ImGui::Separator();
    ImGui::Text("--- Combat Parameters ---");
    ImGui::SliderInt("Max HP (Bullets to Kill)", &config_.combat.maxHP, 1, 20);
    ImGui::SliderFloat("Invincibility Duration",
                       &config_.combat.hitInvincibilityDuration, 0.1f, 3.0f,
                       "%.2f s");
    ImGui::SliderFloat("Knockback Duration", &config_.combat.knockbackDuration,
                       0.1f, 2.0f, "%.2f s");
    ImGui::SliderFloat("Knockback Speed", &config_.combat.knockbackSpeed, 1.0f,
                       25.0f, "%.1f m/s");
    ImGui::SliderFloat("Knockback Jump Force", &config_.combat.knockbackJumpForce,
                       1.0f, 30.0f, "%.1f");

    ImGui::Separator();
    ImGui::Text("--- Collider Parameters ---");
    if (ImGui::SliderFloat("Collider Radius", &config_.collider.radius, 0.1f,
                           3.0f, "%.2f m")) {
      ApplyColliderConfig();
    }

    ImGui::Separator();
    ImGui::Text("--- Enemy States ---");

    // 敵の状態表示
    if (stateHolder_) {
      ImGui::TextColored(ImVec4(0.0f, 1.0f, 1.0f, 1.0f), "State: %s",
                         stateHolder_.GetName());
    } else {
      ImGui::Text("State: None");
    }

    // 敵の行動表示
    if (behaviorHolder_) {
      ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "Behavior: %s",
                         behaviorHolder_.GetName());
    } else {
      ImGui::Text("Behavior: None");
    }

    ImGui::Separator();

    // 物理情報
    ImGui::Text("IsGrounded: %s", isGrounded_ ? "True" : "False");
    ImGui::Text("WorldY: %.2f", worldY_);
    ImGui::Text("Velocity: (%.2f, %.2f, %.2f)", velocity_.x, velocity_.y,
                velocity_.z);

    ImGui::Separator();
    if (isDamaged_) {
      ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f),
                         "Status: CoolDown (Hit!)");
    } else {
      ImGui::Text("Status: Ready");
    }
    ImGui::ProgressBar(hitInvincibilityTimer_ /
                           config_.combat.hitInvincibilityDuration,
                       ImVec2(0, 0), "CD Timer");
  },
  [this]() { return object_ ? object_->IsVisible() : true; },
  [this](bool v) { if (object_) object_->SetVisible(v); });
#endif // USE_IMGUI
}
