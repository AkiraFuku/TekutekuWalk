#include "Boss.h"
#include "EditorManager.h"
#ifdef USE_IMGUI
#include "imgui.h"
#endif

using namespace F9Engine;

void Boss::ImGuiDrawDebugInfo() {
#ifdef USE_IMGUI
    EditorManager::GetInstance()->RegisterInspectorItem(
        "Boss", "Boss", "Scene Objects",
        [this]() {
            ImGui::Text("HP: %d / %d  (Phase %d)", hp_, maxHP_, static_cast<int>(battlePhase_) + 1);
            ImGui::Text("Exposed: %s  Approach: %.2f", IsAnyHandStunned() ? "Yes" : "No", approachRatio_);
            if (leftHand_) {
                ImGui::Text("LeftHand  HP: %d/%d  Stunned: %s",
                            leftHand_->GetHandHP(), leftHand_->GetMaxHandHP(),
                            leftHand_->IsStunned() ? "Yes" : "No");
            }
            if (rightHand_) {
                ImGui::Text("RightHand HP: %d/%d  Stunned: %s",
                            rightHand_->GetHandHP(), rightHand_->GetMaxHandHP(),
                            rightHand_->IsStunned() ? "Yes" : "No");
            }

            ImGui::Separator();
            if (ImGui::Button("Save boss.json")) {
                SaveConfig();
            }
            ImGui::SameLine();
            if (ImGui::Button("Reload boss.json")) {
                LoadConfig();
                const BossPhaseParams& p = phaseTable_[static_cast<size_t>(battlePhase_)];
                if (leftHand_) leftHand_->ApplyPhaseParams(p, false);
                if (rightHand_) rightHand_->ApplyPhaseParams(p, false);
            }
            ImGui::SameLine();
            if (ImGui::Button("Debug Hit WeakPoint")) {
                OnWeakPointHit(1);
            }

            ImGui::Separator();
            ImGui::Text("--- Approach ---");
            ImGui::SliderFloat("Approach Speed", &approachSpeed_, 0.1f, 3.0f, "%.2f");
            ImGui::SliderFloat("Retreat Speed", &retreatSpeed_, 0.1f, 3.0f, "%.2f");
            ImGui::SliderFloat("Approach Offset Dist", &approachOffsetDist_, 0.0f, 10.0f, "%.1f m");
            ImGui::SliderFloat("Rail Body Y", &railBodyY_, 0.5f, 4.0f, "%.2f");
            ImGui::SliderFloat("Rail Weak Y", &railWeakY_, 0.5f, 4.0f, "%.2f");

            ImGui::Separator();
            ImGui::Text("--- Defeat Sequence ---");
            ImGui::SliderFloat("Defeat PreDelay", &defeatPreDelay_, 0.0f, 2.0f, "%.2f s");
            ImGui::SliderFloat("Defeat Duration", &defeatDuration_, 0.5f, 5.0f, "%.2f s");

            ImGui::Separator();
            ImGui::Text("--- Phase Parameters ---");
            for (int i = 0; i < 3; ++i) {
                ImGui::PushID(i);
                if (ImGui::TreeNode("Phase", "Phase %d", i + 1)) {
                    bool changed = false;
                    changed |= ImGui::SliderFloat("Orbit Speed", &phaseTable_[i].handOrbitSpeed, 1.0f, 15.0f, "%.1f");
                    changed |= ImGui::SliderInt("Hand Stun HP", &phaseTable_[i].handStunHP, 1, 20);
                    changed |= ImGui::SliderFloat("Spawn Interval", &phaseTable_[i].spawnInterval, 1.0f, 15.0f, "%.1f s");
                    changed |= ImGui::SliderInt("Max Minions", &phaseTable_[i].maxMinions, 1, 8);
                    if (changed && static_cast<int>(battlePhase_) == i) {
                        if (leftHand_) leftHand_->ApplyPhaseParams(phaseTable_[i], false);
                        if (rightHand_) rightHand_->ApplyPhaseParams(phaseTable_[i], false);
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
        });
#endif
}
