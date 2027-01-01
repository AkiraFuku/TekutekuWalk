#include "GameScene.h"
#include "application/level/StageManager.h"
#include "application/level/TutorialManager.h"
#include "Animation.h"
#include "Boss.h"
#include "CameraController.h"
#include "Command.h"
#include "DXCommon.h"
#include "DisposableWeaponDrop.h"
#include "EditorManager.h"
#include "Enemy.h"
#include "FixedSlot.h"
#include "GaidUI.h"
#include "GoalObject.h"
#include "Object3d.h"
#include "ParticleEmitter.h"
#include "PauseMenu.h"
#include "PbdSolver.h"
#include "PerfRecorder.h"
#include "Phase.h"
#include "Player.h"
#include "PlayerAction.h"
#include "PlayerHPUI.h"
#include "PlayerState.h"
#include "PrimitiveDrawer.h"
#include "RailPath.h"
#include "ScoreUI.h"
#include "SkyBox.h"
#include "Sprite.h"
#include "StageSpawner.h"
#include "imgui.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <format>
#include <functional>

using namespace F9Engine;

struct GameScene::DebugContext {
    struct SpawnRecord {
        std::string kind = "Unknown";
        float posX = 0.0f;
        float posY = 0.0f;
    };

    struct AutoCaptureStep {
        std::string label;
        std::function<void()> onStart;
        std::function<void()> onTick;
        int waitFrames = 30;
        int elapsedFrames = 0;
        bool started = false;
        bool captureRequested = false;
        bool gameViewOnly = true;
        std::string outputPath;
    };

    StageSpawner stageSpawner{};
    FixedSlot<SpawnRecord, 8> recentSpawnSlot{};
    std::size_t nextOverwriteSlot = 0;

    std::deque<AutoCaptureStep> autoCaptureQueue;
    bool lockDebugCameraForCapture = false;
    Vector3 captureCamTranslate = { 0.0f, 0.0f, 0.0f };
    Vector3 captureCamRotate = { 0.0f, 0.0f, 0.0f };
};

GameScene::GameScene() : debugCtx_(std::make_unique<DebugContext>()) {}
GameScene::~GameScene() = default;

bool GameScene::IsCaptureCameraLocked() const {
    return debugCtx_ && debugCtx_->lockDebugCameraForCapture;
}

void GameScene::ApplyCaptureCameraOverride() {
    if (debugCtx_ && debugCtx_->lockDebugCameraForCapture &&
        cameraMap_.count("Main") && cameraMap_["Main"]) {
        cameraMap_["Main"]->SetTranslate(debugCtx_->captureCamTranslate);
        cameraMap_["Main"]->SetRotate(debugCtx_->captureCamRotate);
        cameraMap_["Main"]->Update();
    }
}

void GameScene::RunInitialBenchmarks() {
    PerfRecorder::GetInstance()->SetCurrentStageName(selectedStagePath_);
    if (RailPath* sRail = stageManager_ ? stageManager_->GetStageRail() : nullptr) {
        if (!PerfRecorder::GetInstance()->HasRailBenchmark() && sRail->GetPointCount() >= 2) {
            const float maxT = sRail->GetMaxT();
            auto buildTable = [&](int divPerSeg, std::vector<std::pair<float, float>>& tbl) {
                tbl.clear();
                const int numSegs = (std::max)(1, static_cast<int>(std::round(maxT)));
                const int totalSteps = numSegs * divPerSeg;
                tbl.reserve(static_cast<size_t>(totalSteps) + 1);
                float totalLen = 0.0f;
                Vector3 prev = sRail->GetPosition(0.0f);
                tbl.push_back({ 0.0f, 0.0f });
                for (int i = 1; i <= totalSteps; ++i) {
                    float t = maxT * (static_cast<float>(i) / static_cast<float>(totalSteps));
                    Vector3 cur = sRail->GetPosition(t);
                    totalLen += Length(cur - prev);
                    tbl.push_back({ totalLen, t });
                    prev = cur;
                }
                return totalLen;
            };
            std::vector<std::pair<float, float>> refTbl;
            const double refLen = static_cast<double>(buildTable(200, refTbl));
            std::vector<PerfRecorder::RailBenchRow> rows;
            for (int div : { 5, 10, 20, 40, 80 }) {
                std::vector<std::pair<float, float>> tbl;
                auto t0 = std::chrono::steady_clock::now();
                double len = 0.0;
                constexpr int kRebuildReps = 20;
                for (int r = 0; r < kRebuildReps; ++r) {
                    len = static_cast<double>(buildTable(div, tbl));
                }
                auto t1 = std::chrono::steady_clock::now();
                double rebuildUs = std::chrono::duration<double, std::micro>(t1 - t0).count() / kRebuildReps;

                constexpr int kLookupReps = 10000;
                volatile float sinkT = 0.0f;
                auto l0 = std::chrono::steady_clock::now();
                for (int k = 0; k < kLookupReps; ++k) {
                    float qDist = static_cast<float>(len * (static_cast<double>(k % 1000) / 1000.0));
                    auto it = std::upper_bound(tbl.begin(), tbl.end(), qDist,
                        [](float val, const std::pair<float, float>& e) { return val < e.first; });
                    if (it == tbl.begin()) sinkT = 0.0f;
                    else if (it == tbl.end()) sinkT = maxT;
                    else {
                        const auto& nxt = *it;
                        const auto& prv = *(it - 1);
                        float span = nxt.first - prv.first;
                        sinkT = (span <= 1e-6f) ? prv.second : (prv.second + (nxt.second - prv.second) * ((qDist - prv.first) / span));
                    }
                }
                auto l1 = std::chrono::steady_clock::now();
                (void)sinkT;
                double lookupNs = std::chrono::duration<double, std::nano>(l1 - l0).count() / kLookupReps;

                PerfRecorder::RailBenchRow row{};
                row.subdivisions = div;
                row.tableEntries = tbl.size();
                row.tableBytes = tbl.size() * sizeof(float) * 2;
                row.rebuildUs = rebuildUs;
                row.totalLength = len;
                row.lengthErrorM = std::abs(len - refLen);
                row.lookupAvgNs = lookupNs;
                rows.push_back(row);
            }
            PerfRecorder::GetInstance()->RecordRailBenchmark(selectedStagePath_, rows);
        }
    }
    if (!PerfRecorder::GetInstance()->HasCpuPbdBenchmark()) {
        std::vector<PerfRecorder::CpuPbdBenchRow> cpuRows;
        const std::pair<int, int> grids[] = { { 11, 9 }, { 21, 17 }, { 33, 27 } };
        for (auto [gw, gh] : grids) {
            PbdSolver cpuSolver;
            cpuSolver.InitializeGrid({ -1.5f, 1.5f, 0.0f }, { 1.5f, -1.5f, 0.0f }, gw, gh, 1.0f, 1.0f / 60.0f, 0.98f, { 0.0f, -15.0f, 0.0f });
            cpuSolver.PinTopEdge(true);
            cpuSolver.SetSolverIterations(5);
            cpuSolver.SetWind({ 0.0f, 12.0f, 8.0f }, 1.0f);
            constexpr int kSteps = 20;
            auto c0 = std::chrono::steady_clock::now();
            for (int st = 0; st < kSteps; ++st) {
                cpuSolver.Update();
            }
            auto c1 = std::chrono::steady_clock::now();
            PerfRecorder::CpuPbdBenchRow r{};
            r.width = gw;
            r.height = gh;
            r.pointCount = gw * gh;
            r.constraintCount = (gw - 1) * gh + gw * (gh - 1) + (gw - 2) * gh + gw * (gh - 2);
            r.iterations = 5;
            r.stepAvgUs = std::chrono::duration<double, std::micro>(c1 - c0).count() / kSteps;
            cpuRows.push_back(r);
        }
        PerfRecorder::GetInstance()->RecordCpuPbdBenchmark(cpuRows);
    }
}

void GameScene::RegisterDebugUI() {
#ifdef USE_IMGUI
    EditorManager::GetInstance()->RegisterInspectorItem("SceneSettings", "GameScene Settings", "", [this]() {
        bool paused = IsEditorPaused();
        ImGui::Text("Time Status: %s", paused ? "[TIME FROZEN]" : "[RUNNING]");
        if (ImGui::Button(paused ? "Resume Time (F1)" : "Freeze Time (F1)")) {
            SetEditorPaused(!isEditorPaused_);
        }
        ImGui::SameLine();
        if (ImGui::Button("Step 1 Frame (F2)")) {
            RequestEditorStep();
        }
        ImGui::Separator();

        ImGui::SliderFloat3("Start", &(position_.x), 0.1f, 1000.0f);
        ImGui::DragFloat4("Rotate", &(rotation_.x));

        RailPath* currentStageRail = GetStageRaill();
        if (currentStageRail) {
            Vector3 point1_ = currentStageRail->GetPointPos(1);
            Vector3 point2_ = currentStageRail->GetPointPos(2);
            bool changed = false;
            if (ImGui::SliderFloat3("Point1", &(point1_.x), -10.0f, 10.0f)) {
                currentStageRail->SetPointPos(1, point1_);
                changed = true;
            }
            if (ImGui::SliderFloat3("Point2", &(point2_.x), -10.0f, 1000.0f)) {
                currentStageRail->SetPointPos(2, point2_);
                changed = true;
            }
            if (changed) {
                currentStageRail->Update();
            }
        }

        if (ImGui::Button("Reload Test Stage (test_stage.json)")) {
            ReloadStageForCapture("resources/stages/maps/test_stage.json");
        }
        if (ImGui::Button("Reload Stage (stage1.json)")) {
            ReloadStageForCapture("resources/stages/maps/stage1.json");
        }
        if (ImGui::Button("Switch Camera")) {
            SetUsingDebugCamera(!isDebugCamera_);
        }

        const bool isCaptureShowcaseStage =
            (selectedStagePath_.find("doc_action_showcase.json") != std::string::npos ||
             selectedStagePath_.find("doc_boss_showcase.json") != std::string::npos);

        if (isCaptureShowcaseStage &&
            ImGui::CollapsingHeader("Slide Capture Studio (資料撮影モード)", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (ImGui::Button("Load Doc: Action (アクション撮影)")) {
                ReloadStageForCapture("resources/stages/maps/doc_action_showcase.json");
                isFallDeathEnabled_ = false;
            }
            ImGui::SameLine();
            if (ImGui::Button("Load Doc: Boss (ボス布撮影)")) {
                ReloadStageForCapture("resources/stages/maps/doc_boss_showcase.json");
                isFallDeathEnabled_ = false;
            }

            if (cameraController_) {
                if (ImGui::Button("P5 Before (固定カメラ / フレーミングOFF)")) {
                    debugCtx_->lockDebugCameraForCapture = false;
                    SetUsingDebugCamera(false);
                    cameraController_->SetCameraMode(CameraController::CameraMode::RailCamera);
                    auto& cfg = cameraController_->GetConfig();
                    cfg.enemyFraming.enabled = false;
                    cfg.landingFraming.enabled = false;
                }
                ImGui::SameLine();
                if (ImGui::Button("P5 After (AutoOffset / フレーミングON)")) {
                    debugCtx_->lockDebugCameraForCapture = false;
                    SetUsingDebugCamera(false);
                    cameraController_->SetCameraMode(CameraController::CameraMode::AutoOffset);
                    auto& cfg = cameraController_->GetConfig();
                    cfg.enemyFraming.enabled = true;
                    cfg.landingFraming.enabled = true;
                }
            }

            if (ImGui::Button("P6 3種曲線デバッグ俯瞰 (黄/緑/赤)")) {
                if (stageManager_) stageManager_->SetDebugDrawEnabled(true);
                PrimitiveDrawer::GetInstance()->SetEnable(true);
                SetUsingDebugCamera(false);
                debugCtx_->lockDebugCameraForCapture = true;
                debugCtx_->captureCamTranslate = { -22.0f, 30.0f, 32.0f };
                debugCtx_->captureCamRotate = { 0.73f, 1.45f, 0.0f };
            }
            ImGui::SameLine();
            if (stageManager_) {
                bool dbgDraw = stageManager_->IsDebugDrawEnabled();
                if (ImGui::Checkbox("Rail DebugDraw", &dbgDraw)) {
                    stageManager_->SetDebugDrawEnabled(dbgDraw);
                }
            }

            if (player_) {
                if (ImGui::Button("Warp Zone A (敵接近)")) {
                    SetUsingDebugCamera(false);
                    player_->SetRailPosition({ 0.18f, 0.5f });
                }
                ImGui::SameLine();
                if (ImGui::Button("Warp Zone B (3種曲線)")) {
                    player_->SetRailPosition({ 1.25f, 0.5f });
                }
                ImGui::SameLine();
                if (ImGui::Button("Warp Zone C (高所ジャンプ台)")) {
                    SetUsingDebugCamera(false);
                    player_->SetRailPosition({ 4.08f, 4.6f });
                }
            }

            if (boss_) {
                ImGui::Separator();
                ImGui::Text("P17 ボス布物理 3コマ撮影:");
                if (ImGui::Button("コマ1: 通常(閉)")) {
                    boss_->SetClothCoverOverride(true, false);
                }
                ImGui::SameLine();
                if (ImGui::Button("コマ2/3: スタン(開・上昇風)")) {
                    boss_->SetClothCoverOverride(true, true);
                }
                ImGui::SameLine();
                if (ImGui::Button("オーバーライド解除")) {
                    boss_->SetClothCoverOverride(false, false);
                }
                if (ImGui::Button("ボス布 正面アップカメラ")) {
                    SetUsingDebugCamera(false);
                    debugCtx_->lockDebugCameraForCapture = true;
                    debugCtx_->captureCamTranslate = { 0.0f, 4.2f, 12.5f };
                    debugCtx_->captureCamRotate = { 0.10f, 3.14159f, 0.0f };
                }
            }

            ImGui::Separator();
            ImGui::Text("--- Auto Action & Screenshot (自動撮影) ---");
            if (ImGui::Button("[全自動] アクション7枚一括撮影")) {
                StartActionAutoCaptureSequence();
            }
            ImGui::SameLine();
            if (ImGui::Button("[全自動] ボス布3コマ一括撮影")) {
                StartBossAutoCaptureSequence();
            }
            if (!debugCtx_->autoCaptureQueue.empty()) {
                ImGui::SameLine();
                if (ImGui::Button("停止")) {
                    debugCtx_->autoCaptureQueue.clear();
                }
                const auto& cur = debugCtx_->autoCaptureQueue.front();
                ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f),
                    "実行中: %s (%d/%dF) [残%zu件]",
                    cur.label.c_str(), cur.elapsedFrames, cur.waitFrames, debugCtx_->autoCaptureQueue.size());
            }

            static int sCustomActionIdx = 1;
            static int sCustomWaitFrames = 18;
            static bool sCustomGameViewOnly = true;
            static char sCustomPathBuf[128] = "screenshots/custom_shot.png";
            static const char* kCustomActions[] = {
                "待機のみ (そのまま撮影)",
                "ジャンプ",
                "ホバー (ジャンプ→ホバー維持)",
                "スライド",
                "バックステップ",
                "攻撃",
                "ダッシュ攻撃",
                "ロケットパンチ発射",
                "ボス布オープン (上昇風)",
                "ボス布クローズ (通常)"
            };
            ImGui::Combo("自動アクション", &sCustomActionIdx, kCustomActions, IM_ARRAYSIZE(kCustomActions));
            ImGui::DragInt("撮影まで待機 (Frame)", &sCustomWaitFrames, 1.0f, 1, 240);
            ImGui::Checkbox("ゲーム画面のみ撮影 (OFFでImGui込み)", &sCustomGameViewOnly);
            ImGui::InputText("保存先PNG", sCustomPathBuf, sizeof(sCustomPathBuf));
            if (ImGui::Button("指定アクション実行 -> 自動スクショ")) {
                EnqueueCustomActionCapture(sCustomActionIdx, sCustomWaitFrames, std::string(sCustomPathBuf), sCustomGameViewOnly);
            }
            const std::string& lastShot = DXCommon::GetInstance()->GetLastScreenshotPath();
            if (!lastShot.empty()) {
                ImGui::Text("最終保存: %s", lastShot.c_str());
            }
        }

        ImGui::Checkbox("Enable Fall Death", &isFallDeathEnabled_);
        ImGui::DragFloat("Fall Limit Y", &fallLimit_, 0.5f, -50.0f, 10.0f);
        if (player_ && ImGui::Button("Reset to Normal State")) {
            player_->ChangeState(PlayerStateFactory::CreateState(PlayerFormType::Normal));
        }

        ImGui::Separator();
        ImGui::Text("--- Add Enemy ---");
        static int sAddEnemyTypeIdx = 6;
        static float sAddEnemyDistOffset = 6.0f;
        static float sAddEnemyHeightOffset = 0.0f;
        static const char* kAddEnemyTypeNames[] = {
            "Normal", "Bound", "Chase", "Hover", "Shield", "Cannon", "Melee"
        };
        static const Enemy::EnemyType kAddEnemyTypes[] = {
            Enemy::EnemyType::Normal, Enemy::EnemyType::Bound, Enemy::EnemyType::Chase,
            Enemy::EnemyType::Hover, Enemy::EnemyType::Shield, Enemy::EnemyType::Cannon, Enemy::EnemyType::Melee
        };
        ImGui::Combo("Enemy Type", &sAddEnemyTypeIdx, kAddEnemyTypeNames, IM_ARRAYSIZE(kAddEnemyTypeNames));
        ImGui::DragFloat("Distance from Player (m)", &sAddEnemyDistOffset, 0.5f, -30.0f, 30.0f, "%.1f m");
        ImGui::DragFloat("Height Offset (m)", &sAddEnemyHeightOffset, 0.1f, -5.0f, 10.0f, "%.1f m");
        if (ImGui::Button("Add Enemy") && player_) {
            float spawnProgress = player_->GetRailProgress();
            if (RailPath* rail = GetStageRaill()) {
                spawnProgress = rail->GetTFromDistance(player_->GetCurrentDistance() + sAddEnemyDistOffset);
            }
            AddEnemy({ spawnProgress, player_->GetWorldPosition().y + sAddEnemyHeightOffset }, kAddEnemyTypes[sAddEnemyTypeIdx]);
        }

        if (player_) {
            ImGui::Separator();
            ImGui::Text("--- Action Debug ---");
            if (auto currentState = player_->GetState()) {
                ImGui::Text("State Name: %s", currentState->GetName());
                auto moveAction = currentState->GetMoveAction();
                auto jumpAction = currentState->GetJumpAction();
                auto attackAction = currentState->GetAttackAction_();
                auto shootAction = currentState->GetShootAction();
                ImGui::Text("MoveAction: %s", moveAction ? "Available" : "Null");
                ImGui::Text("JumpAction: %s", jumpAction ? "Available" : "Null");
                ImGui::Text("AttackAction: %s", attackAction ? "Available" : "Null");
                ImGui::Text("ShootAction: %s", shootAction ? "Available" : "Null");
                if (ImGui::Button("Test: Execute Move Action") && moveAction) moveAction->Execute(player_.get());
                if (ImGui::Button("Test: Execute Shoot Action") && shootAction) shootAction->Execute(player_.get());
            }
        }
    });

    if (RailPath* currentStageRail = GetStageRaill()) {
        EditorManager::GetInstance()->RegisterInspectorItem("RailPath", "Stage Rail", "Stage", [currentStageRail]() {
            static float r = 20.0f;
            static float hScale = 0.5522f;
            ImGui::Text("Point Count: %zu", currentStageRail->GetPointCount());
            ImGui::Text("Interpolation Mode Switch:");
            if (ImGui::Button("All Linear (Straight)")) {
                currentStageRail->SetAllInterpolationType(RailPath::InterpolationType::Linear);
                currentStageRail->Update();
            }
            ImGui::SameLine();
            if (ImGui::Button("All Bezier (Smooth)")) {
                currentStageRail->SetAllInterpolationType(RailPath::InterpolationType::Bezier);
                currentStageRail->Update();
            }
            ImGui::SameLine();
            if (ImGui::Button("All CatmullRom")) {
                currentStageRail->SetAllInterpolationType(RailPath::InterpolationType::CatmullRom);
                currentStageRail->Update();
            }
            ImGui::Separator();
            ImGui::Text("Circle Preset Test:");
            if (ImGui::SliderFloat("Radius", &r, 5.0f, 50.0f) || ImGui::SliderFloat("Handle Scale", &hScale, 0.1f, 1.0f)) {
                currentStageRail->Initialize();
                float h = r * hScale;
                currentStageRail->AddBezierPoint({ 0, 0,  r }, { -h, 0, 0 }, { h, 0, 0 });
                currentStageRail->AddBezierPoint({ r, 0, 0 }, { 0, 0,  h }, { 0, 0, -h });
                currentStageRail->AddBezierPoint({ 0, 0, -r }, { h, 0, 0 }, { -h, 0, 0 });
                currentStageRail->AddBezierPoint({ -r, 0, 0 }, { 0, 0, -h }, { 0, 0,  h });
                currentStageRail->Update();
            }
        });
    }

    if (IsHitStopActive()) {
        EditorManager::GetInstance()->RegisterSection("HitStop", "Hit Stop Debug", [this]() {
            ImGui::Text("Hit Stop Remaining Time: %.2f seconds", stopTimer_);
            ImGui::ProgressBar(stopTimer_ / 0.1f, ImVec2(0, 0), "Hit Stop Progress");
        });
    }

    EditorManager::GetInstance()->RegisterInspectorItem("AddEnemyTool", "[+ Add Enemy]", "Enemies", [this]() {
        static int sToolEnemyTypeIdx = 6;
        static float sToolDistOffset = 6.0f;
        static float sToolHeightOffset = 0.0f;
        static const char* kToolEnemyTypeNames[] = {
            "Normal", "Bound", "Chase", "Hover", "Shield", "Cannon", "Melee"
        };
        static const Enemy::EnemyType kToolEnemyTypes[] = {
            Enemy::EnemyType::Normal, Enemy::EnemyType::Bound, Enemy::EnemyType::Chase,
            Enemy::EnemyType::Hover, Enemy::EnemyType::Shield, Enemy::EnemyType::Cannon, Enemy::EnemyType::Melee
        };
        ImGui::Text("Spawn a new enemy on the stage rail");
        ImGui::Separator();
        ImGui::Combo("Enemy Type", &sToolEnemyTypeIdx, kToolEnemyTypeNames, IM_ARRAYSIZE(kToolEnemyTypeNames));
        ImGui::DragFloat("Distance from Player (m)", &sToolDistOffset, 0.5f, -30.0f, 30.0f, "%.1f m");
        ImGui::DragFloat("Height Offset (m)", &sToolHeightOffset, 0.1f, -5.0f, 10.0f, "%.1f m");
        if (ImGui::Button("Add Enemy") && player_) {
            float spawnProgress = player_->GetRailProgress();
            if (RailPath* rail = GetStageRaill()) {
                spawnProgress = rail->GetTFromDistance(player_->GetCurrentDistance() + sToolDistOffset);
            }
            AddEnemy({ spawnProgress, player_->GetWorldPosition().y + sToolHeightOffset }, kToolEnemyTypes[sToolEnemyTypeIdx]);
        }
    });

    for (size_t i = 0; i < enemySpawnTriggers_.size(); ++i) {
        const auto& trigger = enemySpawnTriggers_[i];
        if (trigger.hasSpawned) continue;
        const char* typeName = "Normal";
        switch (trigger.enemyType) {
        case Enemy::EnemyType::Bound:  typeName = "Bound";  break;
        case Enemy::EnemyType::Chase:  typeName = "Chase";  break;
        case Enemy::EnemyType::Hover:  typeName = "Hover";  break;
        case Enemy::EnemyType::Shield: typeName = "Shield"; break;
        case Enemy::EnemyType::Cannon: typeName = "Cannon"; break;
        case Enemy::EnemyType::Melee:  typeName = "Melee";  break;
        default: break;
        }
        std::string spawnerId = std::format("EnemySpawner_{}", i);
        std::string spawnerLabel = std::format("[Wait #{}] {} (t={:.2f})", i, typeName, trigger.railPos.x);
        EditorManager::GetInstance()->RegisterInspectorItem(spawnerId, spawnerLabel, "Enemies", [this, i, typeName]() {
            if (i >= enemySpawnTriggers_.size()) return;
            auto& t = enemySpawnTriggers_[i];
            ImGui::Text("Enemy Type: %s", typeName);
            ImGui::Text("Status: %s", t.hasSpawned ? "Spawned" : "Waiting");
            ImGui::Separator();
            ImGui::DragFloat("Rail Progress (X)", &t.railPos.x, 0.005f, 0.0f, 1.0f);
            ImGui::DragFloat("Height (Y)", &t.railPos.y, 0.1f);
            ImGui::DragFloat("Trigger Distance", &t.triggerDistance, 0.5f, 1.0f, 100.0f);
            if (!t.hasSpawned && ImGui::Button("Spawn Now")) {
                AddEnemy(t.railPos, t.enemyType, t.properties);
                t.hasSpawned = true;
            }
        });
    }

    EditorManager::GetInstance()->RegisterInstance("GameBoxObject", "Box Object", "Scene Objects", boxObject_.get());
    EditorManager::GetInstance()->RegisterInstance("GameTestGround", "Test Ground", "Scene Objects", testGround_.get());

    if (player_) {
        EditorManager::GetInstance()->RegisterSection("Player", "Disposable Weapon", [this]() {
            if (player_) player_->DrawDisposableWeaponDebugUI();
        });
        EditorManager::GetInstance()->RegisterInspectorItem("GamePlayer", "Player", "Scene Objects", [this]() {
            if (player_) {
                ImGui::Text("--- Disposable Weapon ---");
                player_->DrawDisposableWeaponDebugUI();
            }
        });
    }

    EditorManager::GetInstance()->RegisterSection("PG4", "FixedSlot & StageSpawner", [this]() {
        DrawPG4FixedSlotSpawnerDebugUI();
    });
#endif
}

void GameScene::RecordSpawnEvent(const std::string& kind, float posX, float posY) {
    if (!debugCtx_) return;
    auto record = debugCtx_->stageSpawner.CreateDefault<DebugContext::SpawnRecord>();
    record.kind = kind;
    record.posX = posX;
    record.posY = posY;

    if (debugCtx_->recentSpawnSlot.IsFull()) {
        debugCtx_->recentSpawnSlot.Remove(debugCtx_->nextOverwriteSlot);
        debugCtx_->nextOverwriteSlot = (debugCtx_->nextOverwriteSlot + 1) % debugCtx_->recentSpawnSlot.GetCapacity();
    }
    debugCtx_->recentSpawnSlot.Add(record);
}

void GameScene::DrawPG4FixedSlotSpawnerDebugUI() {
#ifdef USE_IMGUI
    if (!debugCtx_) return;
    ImGui::Text("=== 1. GameScene Integration (Live) ===");
    ImGui::Text("Total Spawned (Enemy + Bullet): %d", debugCtx_->stageSpawner.GetTotalSpawned());
    ImGui::Text("Recent Slot Used: %zu / %zu (IsFull: %s)",
                debugCtx_->recentSpawnSlot.GetUsedCount(),
                debugCtx_->recentSpawnSlot.GetCapacity(),
                debugCtx_->recentSpawnSlot.IsFull() ? "true" : "false");

    if (ImGui::Button("Reset Live Counter & Slots")) {
        debugCtx_->stageSpawner.ResetCount();
        for (std::size_t i = 0; i < debugCtx_->recentSpawnSlot.GetCapacity(); ++i) {
            debugCtx_->recentSpawnSlot.Remove(i);
        }
        debugCtx_->nextOverwriteSlot = 0;
    }

    for (std::size_t i = 0; i < debugCtx_->recentSpawnSlot.GetCapacity(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (debugCtx_->recentSpawnSlot.IsUsed(i)) {
            const auto& rec = debugCtx_->recentSpawnSlot.Get(i);
            ImGui::Text("[%zu] %s (x=%.2f, y=%.2f)", i, rec.kind.c_str(), rec.posX, rec.posY);
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove")) debugCtx_->recentSpawnSlot.Remove(i);
        } else {
            ImGui::TextDisabled("[%zu] <Empty>", i);
        }
        ImGui::PopID();
    }

    ImGui::Separator();
    ImGui::Text("=== 2. PG4 Assignment Sandbox ===");
    struct DebugItem { std::string name{"Potion"}; std::int32_t heal = 50; };
    struct DebugBullet { float x = 0.0f; float y = 0.0f; };
    static StageSpawner testSpawner{};
    static FixedSlot<DebugItem, 4> testItemSlot{};
    static FixedSlot<DebugBullet, 8> testBulletSlot{};
    static std::int32_t lastItemIdx = -1;
    static std::int32_t lastBulletIdx = -1;

    ImGui::Text("Sandbox Total Spawned: %d", testSpawner.GetTotalSpawned());
    if (ImGui::Button("SpawnInto<DebugItem, 4>")) lastItemIdx = testSpawner.SpawnInto(testItemSlot);
    ImGui::SameLine();
    if (ImGui::Button("SpawnInto<DebugBullet, 8>")) lastBulletIdx = testSpawner.SpawnInto(testBulletSlot);
    ImGui::SameLine();
    if (ImGui::Button("Reset Sandbox")) {
        testSpawner.ResetCount();
        for (std::size_t i = 0; i < testItemSlot.GetCapacity(); ++i) testItemSlot.Remove(i);
        for (std::size_t i = 0; i < testBulletSlot.GetCapacity(); ++i) testBulletSlot.Remove(i);
        lastItemIdx = -1;
        lastBulletIdx = -1;
    }

    ImGui::Text("Item Slot: %zu / %zu (IsFull: %s, LastIdx: %d)",
                testItemSlot.GetUsedCount(), testItemSlot.GetCapacity(),
                testItemSlot.IsFull() ? "true" : "false", lastItemIdx);
    for (std::size_t i = 0; i < testItemSlot.GetCapacity(); ++i) {
        ImGui::PushID(100 + static_cast<int>(i));
        if (testItemSlot.IsUsed(i)) {
            const DebugItem& item = testItemSlot.Get(i);
            ImGui::Text("  [%zu] %s (heal=%d)", i, item.name.c_str(), item.heal);
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove")) testItemSlot.Remove(i);
        } else {
            ImGui::TextDisabled("  [%zu] <Empty>", i);
        }
        ImGui::PopID();
    }

    ImGui::Text("Bullet Slot: %zu / %zu (IsFull: %s, LastIdx: %d)",
                testBulletSlot.GetUsedCount(), testBulletSlot.GetCapacity(),
                testBulletSlot.IsFull() ? "true" : "false", lastBulletIdx);
    for (std::size_t i = 0; i < testBulletSlot.GetCapacity(); ++i) {
        ImGui::PushID(200 + static_cast<int>(i));
        if (testBulletSlot.IsUsed(i)) {
            const DebugBullet& bullet = testBulletSlot.Get(i);
            ImGui::Text("  [%zu] Bullet(%.1f, %.1f)", i, bullet.x, bullet.y);
            ImGui::SameLine();
            if (ImGui::SmallButton("Remove")) testBulletSlot.Remove(i);
        } else {
            ImGui::TextDisabled("  [%zu] <Empty>", i);
        }
        ImGui::PopID();
    }
#endif
}

void GameScene::ReloadStageForCapture(const char* path) {
    if (!stageManager_ || !path) return;
    enemies_.clear();
    enemySpawnTriggers_.clear();
    weaponDrops_.clear();
    boss_.reset();
    stageManager_->Load(path, activeCamera_,
        [this](const LevelObjectData& data) {
            Enemy::EnemyType type = Enemy::EnemyType::Normal;
            if (data.enemyType == "Bound") type = Enemy::EnemyType::Bound;
            else if (data.enemyType == "Chase") type = Enemy::EnemyType::Chase;
            else if (data.enemyType == "Hover") type = Enemy::EnemyType::Hover;
            else if (data.enemyType == "Shield") type = Enemy::EnemyType::Shield;
            else if (data.enemyType == "Cannon") type = Enemy::EnemyType::Cannon;
            else if (data.enemyType == "Melee") type = Enemy::EnemyType::Melee;
            AddEnemy(data.railPos, type, data.properties);
        }
    );
    RailPath* sRail = GetStageRaill();
    if (sRail && player_) {
        player_->SetRail(sRail);
        player_->SetRailPosition(stageManager_->GetPlayerSpawnRailPosition());
    }
    std::string pathStr(path);
    selectedStagePath_ = pathStr;
    PerfRecorder::GetInstance()->SetCurrentStageName(selectedStagePath_);
    isBossStage_ = (pathStr.find("ring_island.json") != std::string::npos ||
                    pathStr.find("stage2.json") != std::string::npos ||
                    pathStr.find("doc_boss_showcase.json") != std::string::npos);
    if (isBossStage_) {
        goal_.reset();
        boss_ = std::make_unique<Boss>();
        boss_->Initialize(this, activeCamera_);
    } else if (sRail && goal_) {
        goal_->SetRail(sRail);
        goal_->SetRailPosition(stageManager_->GetGoalRailPosition());
    }
    if (stageManager_->GetCameraRail() && cameraController_) {
        cameraController_->SetRailPath(stageManager_->GetCameraRail());
    }
    if (cameraController_) {
        cameraController_->SetStageRail(stageManager_->GetStageRail());
        cameraController_->SetTerrain(stageManager_->GetTerrain());
        cameraController_->SetAutoOffsetParams(
            stageManager_->GetStageCameraDistance(),
            stageManager_->GetStageCameraHeight()
        );
    }
}

void GameScene::UpdateAutoCapture() {
    if (!debugCtx_ || debugCtx_->autoCaptureQueue.empty()) return;
    if (DXCommon::GetInstance()->IsScreenshotPending()) return;

    auto& step = debugCtx_->autoCaptureQueue.front();
    if (step.captureRequested) {
        debugCtx_->autoCaptureQueue.pop_front();
        return;
    }

    if (!step.started) {
        if (step.onStart) step.onStart();
        step.started = true;
    }
    if (step.onTick) step.onTick();
    ++step.elapsedFrames;

    if (step.elapsedFrames >= step.waitFrames) {
        if (!step.outputPath.empty()) {
            DXCommon::GetInstance()->RequestScreenshot(step.outputPath, step.gameViewOnly);
            step.captureRequested = true;
        } else {
            debugCtx_->autoCaptureQueue.pop_front();
        }
    }
}

void GameScene::StartActionAutoCaptureSequence() {
    if (!debugCtx_) return;
    debugCtx_->autoCaptureQueue.clear();
    isFallDeathEnabled_ = false;

    using Step = DebugContext::AutoCaptureStep;
    {
        Step s{};
        s.label = "01_p5_before";
        s.waitFrames = 35;
        s.outputPath = "screenshots/01_p5_before.png";
        s.onStart = [this]() {
            ReloadStageForCapture("resources/stages/maps/doc_action_showcase.json");
            if (stageManager_) stageManager_->SetDebugDrawEnabled(false);
            PrimitiveDrawer::GetInstance()->SetEnable(false);
            debugCtx_->lockDebugCameraForCapture = false;
            SetUsingDebugCamera(false);
            if (player_) player_->SetRailPosition({ 0.18f, 0.5f });
            if (cameraController_) {
                cameraController_->SetCameraMode(CameraController::CameraMode::RailCamera);
                auto& cfg = cameraController_->GetConfig();
                cfg.enemyFraming.enabled = false;
                cfg.landingFraming.enabled = false;
            }
        };
        debugCtx_->autoCaptureQueue.push_back(std::move(s));
    }
    {
        Step s{};
        s.label = "02_p5_after";
        s.waitFrames = 55;
        s.outputPath = "screenshots/02_p5_after.png";
        s.onStart = [this]() {
            debugCtx_->lockDebugCameraForCapture = false;
            SetUsingDebugCamera(false);
            if (player_) player_->SetRailPosition({ 0.18f, 0.5f });
            if (cameraController_) {
                cameraController_->SetCameraMode(CameraController::CameraMode::AutoOffset);
                auto& cfg = cameraController_->GetConfig();
                cfg.enemyFraming.enabled = true;
                cfg.landingFraming.enabled = true;
            }
        };
        debugCtx_->autoCaptureQueue.push_back(std::move(s));
    }
    {
        Step s{};
        s.label = "03_p6_rail_3curves";
        s.waitFrames = 15;
        s.outputPath = "screenshots/03_p6_rail_3curves.png";
        s.onStart = [this]() {
            if (stageManager_) stageManager_->SetDebugDrawEnabled(true);
            PrimitiveDrawer::GetInstance()->SetEnable(true);
            SetUsingDebugCamera(false);
            debugCtx_->lockDebugCameraForCapture = true;
            debugCtx_->captureCamTranslate = { -22.0f, 30.0f, 32.0f };
            debugCtx_->captureCamRotate = { 0.73f, 1.45f, 0.0f };
        };
        debugCtx_->autoCaptureQueue.push_back(std::move(s));
    }
    {
        Step s{};
        s.label = "04_p8_enemy_framing";
        s.waitFrames = 45;
        s.outputPath = "screenshots/04_p8_enemy_framing.png";
        s.onStart = [this]() {
            debugCtx_->lockDebugCameraForCapture = false;
            if (stageManager_) stageManager_->SetDebugDrawEnabled(false);
            PrimitiveDrawer::GetInstance()->SetEnable(false);
            SetUsingDebugCamera(false);
            if (player_) player_->SetRailPosition({ 0.28f, 0.5f });
        };
        debugCtx_->autoCaptureQueue.push_back(std::move(s));
    }
    {
        Step s{};
        s.label = "07_p14_action_rocket";
        s.waitFrames = 26;
        s.outputPath = "screenshots/07_p14_action_rocket.png";
        auto fired = std::make_shared<bool>(false);
        auto tickCount = std::make_shared<int>(0);
        s.onStart = [this, fired, tickCount]() {
            *fired = false;
            *tickCount = 0;
            debugCtx_->lockDebugCameraForCapture = false;
            PrimitiveDrawer::GetInstance()->SetEnable(false);
            SetUsingDebugCamera(false);
            if (player_) {
                player_->SetRailPosition({ 0.26f, 0.5f });
                player_->SetFacingDirection(1);
                player_->SetVelocity({ 0.0f, 0.0f, 0.0f });
                player_->TransitionBehavior(BehaviorType::Root);
            }
        };
        s.onTick = [this, fired, tickCount]() {
            if (!player_) return;
            ++(*tickCount);
            if (*tickCount == 18 && !(*fired)) {
                player_->SetFacingDirection(1);
                player_->AcquireDisposableWeapon(PlayerDisposableWeaponType::RocketPunchMissile, 1);
                player_->UseDisposableWeapon();
                *fired = true;
            }
        };
        debugCtx_->autoCaptureQueue.push_back(std::move(s));
    }
    {
        Step s{};
        s.label = "05_p9_high_jump";
        s.waitFrames = 44;
        s.outputPath = "screenshots/05_p9_high_jump.png";
        auto jumped = std::make_shared<bool>(false);
        auto tickCount = std::make_shared<int>(0);
        s.onStart = [this, jumped, tickCount]() {
            *jumped = false;
            *tickCount = 0;
            debugCtx_->lockDebugCameraForCapture = false;
            SetUsingDebugCamera(false);
            if (player_) {
                player_->SetRailPosition({ 4.10f, 5.0f });
                player_->SetVelocity({ 0.0f, -1.0f, 0.0f });
                player_->TransitionBehavior(BehaviorType::Root);
            }
        };
        s.onTick = [this, jumped, tickCount]() {
            if (!player_) return;
            ++(*tickCount);
            if (*tickCount < 22) return;
            if (!(*jumped) && player_->IsGround()) {
                player_->Jump();
                *jumped = true;
            }
            player_->MoveAtSpeed(6.5f);
        };
        debugCtx_->autoCaptureQueue.push_back(std::move(s));
    }
    {
        Step s{};
        s.label = "06_p14_action_hover";
        s.waitFrames = 38;
        s.outputPath = "screenshots/06_p14_action_hover.png";
        auto jumped = std::make_shared<bool>(false);
        s.onStart = [this, jumped]() {
            *jumped = false;
            debugCtx_->lockDebugCameraForCapture = false;
            SetUsingDebugCamera(false);
            if (player_) {
                player_->SetRailPosition({ 4.55f, 0.5f });
                player_->SetVelocity({ 0.0f, -1.0f, 0.0f });
                player_->TransitionBehavior(BehaviorType::Root);
            }
        };
        s.onTick = [this, jumped]() {
            if (!player_) return;
            if (!(*jumped) && player_->IsGround()) {
                player_->Jump();
                *jumped = true;
            }
            player_->MoveAtSpeed(4.5f);
            if (*jumped) {
                if (IPlayerState* st = player_->GetState()) {
                    JumpHoldCommand holdCmd;
                    st->HandleInput(player_.get(), &holdCmd);
                }
            }
        };
        debugCtx_->autoCaptureQueue.push_back(std::move(s));
    }
}

void GameScene::StartBossAutoCaptureSequence() {
    if (!debugCtx_) return;
    debugCtx_->autoCaptureQueue.clear();
    isFallDeathEnabled_ = false;

    using Step = DebugContext::AutoCaptureStep;
    {
        Step s{};
        s.label = "08_p17_boss_closed";
        s.waitFrames = 45;
        s.outputPath = "screenshots/08_p17_boss_closed.png";
        s.onStart = [this]() {
            ReloadStageForCapture("resources/stages/maps/doc_boss_showcase.json");
            SetUsingDebugCamera(false);
            debugCtx_->lockDebugCameraForCapture = true;
            debugCtx_->captureCamTranslate = { 0.0f, 4.2f, 12.5f };
            debugCtx_->captureCamRotate = { 0.10f, 3.14159f, 0.0f };
            if (boss_) boss_->SetClothCoverOverride(true, false);
        };
        debugCtx_->autoCaptureQueue.push_back(std::move(s));
    }
    {
        Step s{};
        s.label = "09_p17_boss_opening";
        s.waitFrames = 18;
        s.outputPath = "screenshots/09_p17_boss_opening.png";
        s.onStart = [this]() {
            if (boss_) boss_->SetClothCoverOverride(true, true);
        };
        debugCtx_->autoCaptureQueue.push_back(std::move(s));
    }
    {
        Step s{};
        s.label = "10_p17_boss_exposed";
        s.waitFrames = 45;
        s.outputPath = "screenshots/10_p17_boss_exposed.png";
        s.onStart = [this]() {
            if (boss_) boss_->SetClothCoverOverride(true, true);
        };
        debugCtx_->autoCaptureQueue.push_back(std::move(s));
    }
}

void GameScene::EnqueueCustomActionCapture(int actionIdx, int waitFrames, const std::string& outputPath, bool gameViewOnly) {
    if (!debugCtx_) return;
    DebugContext::AutoCaptureStep s{};
    s.label = "CustomAction_" + std::to_string(actionIdx);
    s.waitFrames = (std::max)(1, waitFrames);
    s.gameViewOnly = gameViewOnly;
    s.outputPath = outputPath.empty() ? "screenshots/custom_shot.png" : outputPath;
    s.onStart = [this, actionIdx]() {
        switch (actionIdx) {
        case 0: break;
        case 1: if (player_) player_->Jump(); break;
        case 2: if (player_) player_->Jump(); break;
        case 3: if (player_) player_->TransitionBehavior(BehaviorType::Slide); break;
        case 4: if (player_) player_->TransitionBehavior(BehaviorType::BackStep); break;
        case 5: if (player_) player_->TransitionBehavior(BehaviorType::Attack); break;
        case 6: if (player_) player_->TransitionBehavior(BehaviorType::DashAttack); break;
        case 7:
            if (player_) {
                player_->AcquireDisposableWeapon(PlayerDisposableWeaponType::RocketPunchMissile, 1);
                player_->UseDisposableWeapon();
            }
            break;
        case 8: if (boss_) boss_->SetClothCoverOverride(true, true); break;
        case 9: if (boss_) boss_->SetClothCoverOverride(true, false); break;
        default: break;
        }
    };
    if (actionIdx == 2) {
        s.onTick = [this]() {
            if (player_) {
                if (IPlayerState* st = player_->GetState()) {
                    JumpHoldCommand holdCmd;
                    st->HandleInput(player_.get(), &holdCmd);
                }
            }
        };
    }
    debugCtx_->autoCaptureQueue.push_back(std::move(s));
}
