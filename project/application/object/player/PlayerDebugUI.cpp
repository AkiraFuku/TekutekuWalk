#include "Player.h"
#include "EditorManager.h"
#include "Object3D.h"
#include "PlayerBehavior.h"
#include "PlayerState.h"
#include "RailMover.h"
#include "imgui.h"

using namespace F9Engine;

void Player::ImGuiDrawDebugInfo() {
#ifdef USE_IMGUI
  EditorManager::GetInstance()->RegisterInspectorItem("Player", "Player", "Scene Objects", [this]() {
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
  ImGui::Text("Rail Progress: %.2f", railMover_->GetProgress());
  Vector3 pos = object_->GetTranslate();
  ImGui::Text("Position: (%.2f, %.2f, %.2f)", pos.x, pos.y, pos.z);
  ImGui::Text("Velocity: (%.2f, %.2f, %.2f)", velocity_.x, velocity_.y,
              velocity_.z);

  ImGui::Separator();
  ImGui::Text("--- Player States ---");

  ImGui::Text("Base State: %s", stateHolder_.GetName());

  if (IPlayerBehavior *behavior = GetBehavior()) {
    ImGui::Text("Behavior: %s", behavior->GetName());
  } else {
    ImGui::Text("Behavior: None");
  }

  const char *moveStateStr = "Idle";
  if (moveState_ == MoveState::Walk)
    moveStateStr = "Walk";
  else if (moveState_ == MoveState::Dash)
    moveStateStr = "Dash (Running)";
  ImGui::Text("Move State: %s (Dashing: %s)", moveStateStr,
              isDashing_ ? "YES" : "NO");
  ImGui::Text("Current Speed: %.1f m/s", isDashing_
                                             ? config_.movement.dashSpeed
                                             : config_.movement.walkSpeed);
  ImGui::Separator();

  if (isKnockback_) {
    ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f),
                       "STATUS: KNOCKBACK! (Timer: %.2f)", knockbackTimer_);
  } else if (isDamaged_) {
    ImGui::TextColored(ImVec4(1.0f, 0.0f, 0.0f, 1.0f),
                       "STATUS: INVINCIBLE / DAMAGED!");
  } else {
    ImGui::Text("STATUS: Normal");
  }

  ImGui::Text("Hit Points: %d", hitPoints_.GetCurrent());
  ImGui::ProgressBar(hitInvincibilityTimer_ /
                         config_.combat.hitInvincibilityDuration,
                     ImVec2(0, 0), "Hit Timer");

  ImGui::Separator();
  ImGui::Text("--- Disposable Weapon Debug ---");
  DrawDisposableWeaponDebugUI();

  ImGui::Separator();
  ImGui::Text("--- Config File Actions ---");
  if (ImGui::Button("💾 Save Config to JSON")) {
    SaveConfig();
  }
  ImGui::SameLine();
  if (ImGui::Button("🔄 Reload from JSON")) {
    LoadConfig();
    ApplyColliderConfig();
  }

  ImGui::Separator();
  ImGui::Text("--- Movement Parameters ---");
  ImGui::SliderFloat("Walk Speed", &config_.movement.walkSpeed, 1.0f, 20.0f,
                     "%.1f m/s");
  ImGui::SliderFloat("Dash Speed", &config_.movement.dashSpeed, 2.0f, 40.0f,
                     "%.1f m/s");
  ImGui::SliderFloat("Gravity", &config_.movement.gravity, -120.0f, -10.0f,
                     "%.1f");
  ImGui::SliderFloat("Jump Accel", &config_.movement.jumpAcceleration, 5.0f,
                     50.0f, "%.1f");
  ImGui::SliderFloat("Coyote Time", &config_.movement.coyoteDuration, 0.01f,
                     0.5f, "%.2f s");
  ImGui::SliderFloat("Jump Buffer", &config_.movement.jumpBufferDuration, 0.01f,
                     0.5f, "%.2f s");
  ImGui::SliderFloat("Max Step Height", &config_.movement.maxStepHeight, 0.05f,
                     1.0f, "%.2f m");
  ImGui::SliderFloat("Ground Snap Dist", &config_.movement.groundSnapDistance,
                     0.1f, 3.0f, "%.2f m");
  ImGui::SliderFloat("Max Slope Cos", &config_.movement.maxSlopeCos, 0.2f,
                     0.95f, "%.2f");
  ImGui::SliderFloat("Landing Stagger Duration",
                     &config_.movement.landingStaggerDuration, 0.0f, 0.5f,
                     "%.2f s");
  ImGui::SliderFloat("Landing Stagger Min Speed",
                     &config_.movement.landingStaggerMinFallSpeed, 1.0f, 25.0f,
                     "%.1f m/s");
  ImGui::SliderFloat("Landing Speed Mult",
                     &config_.movement.landingSpeedMultiplier, 0.0f, 1.0f,
                     "%.2f");

  ImGui::Separator();
  ImGui::Text("--- Combat Parameters ---");
  ImGui::SliderFloat("Invincibility Duration",
                     &config_.combat.hitInvincibilityDuration, 0.1f, 5.0f,
                     "%.2f s");
  ImGui::SliderFloat("Knockback Duration", &config_.combat.knockbackDuration,
                     0.05f, 1.0f, "%.2f s");
  ImGui::SliderFloat("Knockback Speed", &config_.combat.knockbackSpeed, 1.0f,
                     25.0f, "%.1f m/s");
  ImGui::SliderFloat("Knockback Jump Force", &config_.combat.knockbackJumpForce,
                     1.0f, 20.0f, "%.1f");

  ImGui::Separator();
  ImGui::Text("--- Squash & Stretch (Juice) ---");
  ImGui::SliderFloat("Jump Stretch", &config_.juice.jumpStretchIntensity, 0.05f,
                     0.60f, "%.2f");
  ImGui::SliderFloat("Jump Duration", &config_.juice.jumpStretchDuration, 0.05f,
                     0.50f, "%.2f s");
  ImGui::SliderFloat("Land Squash Max", &config_.juice.landSquashIntensityMax,
                     0.05f, 0.60f, "%.2f");
  ImGui::SliderFloat("Land Duration", &config_.juice.landSquashDuration, 0.05f,
                     0.50f, "%.2f s");
  if (ImGui::Button("Test Jump Stretch")) {
    TriggerSquashStretch(config_.juice.jumpStretchIntensity,
                         config_.juice.jumpStretchDuration);
  }
  ImGui::SameLine();
  if (ImGui::Button("Test Land Squash")) {
    TriggerSquashStretch(-config_.juice.landSquashIntensityMax,
                         config_.juice.landSquashDuration);
  }

  ImGui::Separator();
  ImGui::Text("--- Slide Action Settings ---");
  ImGui::SliderFloat("Slide Duration", &config_.slide.duration, 0.1f, 1.5f,
                     "%.2f s");
  ImGui::SliderFloat("Slide Initial Speed", &config_.slide.initialSpeed, 5.0f,
                     40.0f, "%.1f m/s");
  ImGui::SliderFloat("Slide Invincibility After",
                     &config_.slide.invincibilityAfter, 0.0f, 1.0f, "%.2f s");

  ImGui::Separator();
  ImGui::Text("--- Hover Jump Settings ---");
  ImGui::SliderFloat("Hover Max Duration", &config_.hover.maxDuration, 0.5f,
                     6.0f, "%.2f s");
  ImGui::SliderFloat("Hover Ascend Speed", &config_.hover.ascendSpeed, 1.0f,
                     12.0f, "%.2f m/s");
  ImGui::SliderFloat("Hover Max Total Height", &config_.hover.maxTotalHeight,
                     2.0f, 12.0f, "%.2f m");
  ImGui::SliderFloat("Hover Hold Trigger", &config_.hover.holdTriggerDuration,
                     0.05f, 0.6f, "%.2f s");
  ImGui::SliderFloat("Hover Trigger Max VelY", &config_.hover.triggerMaxVelY,
                     -10.0f, 15.0f, "%.1f m/s");

  ImGui::Separator();
  ImGui::Text("--- Guard Form Settings ---");
  ImGui::SliderFloat("Guard Max Duration", &config_.guard.maxDuration, 0.5f,
                     8.0f, "%.2f s");
  ImGui::SliderFloat("Bash Duration", &config_.guard.bashDuration, 0.1f, 1.0f,
                     "%.2f s");
  ImGui::SliderFloat("Bash Speed", &config_.guard.bashSpeed, 5.0f, 40.0f,
                     "%.1f m/s");
  ImGui::SliderFloat("Guard Invincibility After",
                     &config_.guard.invincibilityAfter, 0.0f, 1.0f, "%.2f s");

  ImGui::Separator();
  ImGui::Text("--- Melee Attack Settings ---");
  ImGui::SliderFloat("Windup Duration", &config_.attackAction.windupDuration,
                     0.0f, 0.3f, "%.2f s");
  ImGui::SliderFloat("Strike Duration", &config_.attackAction.rushDuration,
                     0.05f, 0.5f, "%.2f s");
  ImGui::SliderFloat("Recovery Duration",
                     &config_.attackAction.recoveryDuration, 0.02f, 0.5f,
                     "%.2f s");
  ImGui::SliderFloat("Step Speed Multiplier",
                     &config_.attackAction.rushSpeedMultiplier, 0.2f, 3.0f,
                     "%.2f");
  ImGui::SliderFloat("Attack Invincibility After",
                     &config_.attackAction.invincibilityAfter, 0.0f, 1.0f,
                     "%.2f s");
  ImGui::SliderFloat("Fist Strike Reach Z",
                     &config_.attackAction.fistStrikeReachZ, 0.3f, 2.5f,
                     "%.2f m");
  ImGui::SliderFloat3("Fist Strike Scale",
                      &config_.attackAction.fistStrikeScale.x, 1.0f, 4.0f,
                      "%.2f");
  ImGui::SliderFloat("Attack Lean Pitch",
                     &config_.attackAction.attackLeanPitch, 0.0f, 1.0f,
                     "%.2f rad");
  ImGui::SliderFloat("Attack Twist Yaw",
                     &config_.attackAction.attackTwistYaw, -1.0f, 1.2f,
                     "%.2f rad");
  ImGui::SliderFloat("Attack Body Forward",
                     &config_.attackAction.attackBodyForwardOffset, 0.0f, 0.6f,
                     "%.2f m");

  ImGui::Separator();
  ImGui::Text("--- Rapid Fire (Machine Gun) Settings ---");
  ImGui::SliderFloat("Fire Interval", &config_.rapidFire.fireInterval, 0.03f,
                     0.50f, "%.2f s");
  ImGui::SliderFloat("Bullet Speed", &config_.rapidFire.bulletSpeed, 0.10f,
                     1.50f, "%.2f");
  ImGui::SliderFloat("Bullet Spread Y", &config_.rapidFire.bulletSpreadY, 0.0f,
                     0.20f, "%.3f");

  ImGui::Separator();
  ImGui::Text("--- Drop Through Settings ---");
  ImGui::SliderFloat("Drop Through Ignore Duration",
                     &config_.dropThrough.duration, 0.1f, 1.0f, "%.2f s");
  ImGui::SliderFloat("Drop Through Down Velocity",
                     &config_.dropThrough.downVelocity, -20.0f, -1.0f,
                     "%.1f m/s");

  ImGui::Separator();
  ImGui::Text("--- Ground & Raycast Settings ---");
  ImGui::SliderFloat("Height Offset", &config_.collider.heightOffset, -0.5f,
                     1.0f, "%.3f m");
  ImGui::SliderFloat("Wall Ray Height", &config_.collider.wallRayHeight, 0.1f,
                     1.2f, "%.3f m");
  ImGui::SliderFloat("Model Wall Radius", &config_.collider.modelRadius, 0.05f,
                     1.0f, "%.3f m");

  ImGui::Separator();
  ImGui::Text("--- Sphere Collider Settings ---");
  if (ImGui::SliderFloat("Collider Radius", &config_.collider.radius, 0.1f,
                         1.5f, "%.3f m") ||
      ImGui::SliderFloat("Head Offset Y", &config_.collider.headOffsetY, 0.5f,
                         2.0f, "%.3f m") ||
      ImGui::SliderFloat("Head Radius", &config_.collider.headRadius, 0.1f,
                         0.8f, "%.3f m") ||
      ImGui::SliderFloat("Body Offset Y", &config_.collider.bodyOffsetY, 0.1f,
                         1.5f, "%.3f m") ||
      ImGui::SliderFloat("Body Radius", &config_.collider.bodyRadius, 0.1f,
                         0.8f, "%.3f m")) {
    ApplyColliderConfig();
  }

  ImGui::Separator();
  ImGui::Text("--- Attack AABB Hitbox Settings ---");
  ImGui::Checkbox("Debug: Force Enable Hitbox", &debugForceAttackHitbox_);
  ImGui::Text("Active: %s", IsAttackHitboxActive() ? "YES (Attacking!)" : "NO");
  if (ImGui::SliderFloat("Attack Offset Y", &config_.collider.attackOffsetY,
                         -0.5f, 1.5f, "%.3f m") ||
      ImGui::SliderFloat("Attack Offset Forward",
                         &config_.collider.attackOffsetForward, 0.2f, 2.5f,
                         "%.3f m") ||
      ImGui::SliderFloat3("Attack Box HalfSize (X,Y,Z)",
                          &config_.collider.attackHalfSize.x, 0.1f, 2.0f,
                          "%.2f m")) {
    ApplyColliderConfig();
  }

  ImGui::Separator();
  ImGui::Text("--- Raycast Info ---");
  for (const CollisionRayInfo &rayInfo : rayList_) {
    if (rayInfo.isColide) {
      ImGui::TextColored(ImVec4(0.0f, 1.0f, 0.0f, 1.0f), "[%s] Hit! Dist: %.2f",
                         rayInfo.name.c_str(), rayInfo.distance);
    } else {
      ImGui::TextColored(ImVec4(0.5f, 0.5f, 0.5f, 1.0f), "[%s] No Hit",
                         rayInfo.name.c_str());
    }
  }

  },
  [this]() { return object_ ? object_->IsVisible() : true; },
  [this](bool v) { if (object_) object_->SetVisible(v); });
#endif
}

void Player::DrawDisposableWeaponDebugUI() {
  disposableWeapon_.DrawDebugUI(*this, animator_.GetLeftHandAnim(),
                                currentAngle_);
}
