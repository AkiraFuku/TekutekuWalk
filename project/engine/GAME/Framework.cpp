#include "Framework.h"
#include "ParticleManager.h"//フレームワークに移植
#include "GpuParticleManager.h"
#include "SceneManager.h"
#include "WinApp.h"//フレームワークに移植
#include "ImGuiManager.h"//フレームワークに移植
#include "EditorManager.h"
#include"Audio.h"//フレームワークに移植
#include"Input.h"//フレームワークに移植
#include"StringUtility.h"//フレームワークに移植
#include"Logger.h"//フレームワークに移植
#include "SpriteCommon.h"//フレームワークに移植
#include "TextureManager.h"//フレームワークに移植
#include "Object3DCommon.h"//フレームワークに移植
#include "PbdCommon.h"
#include "ModelManager.h"//フレームワークに移植
#include "SrvManager.h"//フレームワークに移植
#include <fstream>
#include <iostream>
#include <algorithm>
#include "PSOManager.h"
#include "LightManager.h"
#include "OffScreen.h"
#include "JsonManager.h"
#include "PrimitiveDrawer.h"
#include "PerfRecorder.h"

namespace F9Engine {

static LONG WINAPI ExportDump(EXCEPTION_POINTERS* exception) {
    //ダンプファイルの作成
    SYSTEMTIME time;
    GetLocalTime(&time);
    wchar_t filePath[MAX_PATH] = { 0 };
    CreateDirectory(L"./Dumps", nullptr);
    StringCchPrintfW(filePath, MAX_PATH,
        L"./Dumps/%04d-%02d%02d-%02d%02d.dmp",
        time.wYear, time.wMonth, time.wDay,
        time.wHour, time.wMinute);
    HANDLE dumpFileHandle = CreateFile(
        filePath,
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_WRITE | FILE_SHARE_READ,
        0, CREATE_ALWAYS, 0, 0
    );
    //プロセスIDとクラッシュが発生したスレッドIDを取得
    DWORD procesessId = GetCurrentProcessId();
    DWORD threadId = GetCurrentThreadId();
    //設定情報入力
    MINIDUMP_EXCEPTION_INFORMATION minidumpInformation{ 0 };
    minidumpInformation.ThreadId = threadId;
    minidumpInformation.ExceptionPointers = exception;
    minidumpInformation.ClientPointers = TRUE;
    //ダンプの出力
    MiniDumpWriteDump(
        GetCurrentProcess(),
        procesessId,
        dumpFileHandle,
        MiniDumpNormal,
        &minidumpInformation,
        nullptr,
        nullptr
    );
    return EXCEPTION_EXECUTE_HANDLER;
}

void Framework::Initialize()
{
    //D3D12の初期化
    CoInitializeEx(0, COINIT_MULTITHREADED);

    SetUnhandledExceptionFilter(ExportDump);
    //ログ出力用のディレクトリを作成
    std::filesystem::create_directory("logs");
    std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
    std::chrono::time_point<std::chrono::system_clock, std::chrono::seconds>
        nowSeconds = std::chrono::time_point_cast<std::chrono::seconds>(now);
    std::chrono::zoned_time localTime{
        std::chrono::current_zone(),
        nowSeconds
    };
    std::string dataString = std::format(
        "{:%Y%m%d_%H%M%S}",
        localTime
    );
    std::string logFilePath = std::string("logs/") + dataString + ".log";
    //ファイルへの書き込み
    std::ofstream logStream(logFilePath);


    WinApp::GetInstance()->Initialize();


    // 引数には生のポインタが必要なので .get() を使用
    DXCommon::GetInstance()->Initialize();
    PSOManager::GetInstance()->Initialize();
    OffScreen::GetInstance()->Initialize();

    ImGuiManager::GetInstance()->Initialize();
    EditorManager::GetInstance()->Initialize();
    JsonManager::GetInstance()->Initialize();
    TextureManager::GetInstance()->Initialize();
    ModelManager::GetInstance()->Initialize();
    ParticleManager::GetInstance()->Initialize();
    GpuParticleManager::GetInstance()->Initialize();
    const std::wstring wstr = L"Hello,DirectX!";
    Logger::Log(StringUtility::ConvertString(std::format(L"WSTRING{}\n", wstr)));
    LightManager::GetInstance()->Initialize();
    // 外部入力
    Input::GetInstance()->Initialize();

    SpriteCommon::GetInstance()->Initialize();
    Object3dCommon::GetInstance()->Initialize();
    PbdCommon::GetInstance()->Initialize();
    Audio::GetInstance()->Initialize();
    PerfRecorder::GetInstance()->Initialize(
        DXCommon::GetInstance()->GetDevice().Get(),
        DXCommon::GetInstance()->GetCommandQueue().Get(),
        DXCommon::GetInstance()->GetAdapterName(),
        WinApp::kClientWidth,
        WinApp::kClientHeight);
}

void Framework::Finalize()
{
    PerfRecorder::GetInstance()->Finalize();
    JsonManager::GetInstance()->Finalize();
    LightManager::GetInstance()->Finalize();
    SrvManager::GetInstance()->Finalize();
    SceneManager::GetInstance()->Finalize();
    GpuParticleManager::GetInstance()->Finalize();
    DXCommon::GetInstance()->Finalize();
    PSOManager::GetInstance()->Finalize();

    // すべてのD3D12リソース破棄後に、DXGIDebugチェックを実行
    LeakCheck.reset();  // この時点で全リソースが破棄済み

    Audio::GetInstance()->Finalize();
    Input::GetInstance()->Finalize();
    PbdCommon::GetInstance()->Finalize();
    Object3dCommon::GetInstance()->Finalize();

    EditorManager::GetInstance()->Finalize();
    ImGuiManager::GetInstance()->Finalize();

    SpriteCommon::GetInstance()->Finalize();
    TextureManager::GetInstance()->Finalize();
    ModelManager::GetInstance()->Finalize();
    ParticleManager::GetInstance()->Finalize();

    WinApp::GetInstance()->Finalize();
}
void Framework::Update()
{
    //メッセージがある限りGetMessageを呼び出す
    if (WinApp::GetInstance()->ProcessMessage()) {
        endRequest_ = true;


    }
#ifdef USE_IMGUI
    ImGuiManager::GetInstance()->Begin();
    EditorManager::GetInstance()->BeginFrame();
#endif
    Input::GetInstance()->Update();
#ifdef USE_IMGUI
    if (Input::GetInstance()->TriggerSystemKeyDown(DIK_F3)) {
        ImGuiManager::GetInstance()->ToggleShow();
    }
    if (Input::GetInstance()->TriggerSystemKeyDown(DIK_F4)) {
        PrimitiveDrawer::GetInstance()->ToggleEnable();
    }
    // ツールバーや他ウィンドウ上でクリックした瞬間（1フレーム遅れ防止）は即座にゲーム入力を無効化
    if (ImGuiManager::GetInstance()->IsShow()) {
        const ImGuiIO& io = ImGui::GetIO();
        bool anyMouseClickedOrDown = io.MouseDown[0] || io.MouseDown[1] || io.MouseDown[2];
        if (anyMouseClickedOrDown && !EditorManager::GetInstance()->IsMouseInGameViewport()) {
            EditorManager::GetInstance()->ClearGameViewportActive();
        }
    }
    bool blockGameInput = ImGuiManager::GetInstance()->IsShow() &&
        (EditorManager::GetInstance()->IsDebugMode() ||
         !EditorManager::GetInstance()->IsGameViewportActive() ||
         EditorManager::GetInstance()->IsSceneViewportHovered() ||
         EditorManager::GetInstance()->IsSceneViewportFocused());
    Input::GetInstance()->SetGameInputBlocked(blockGameInput);
    if (ImGuiManager::GetInstance()->IsShow()) {
        EditorManager::GetInstance()->UpdateDebugCamera();
    }
#endif
}

void Framework::PostUpdate()
{
    Scene* curScene = SceneManager::GetInstance()->GetCurrentScene();
    bool pauseAudio = curScene ? curScene->IsEditorPaused() : false;
    Audio::GetInstance()->SetGlobalPaused(pauseAudio);
    Audio::GetInstance()->Update();
    LightManager::GetInstance()->Update();

    OffScreen::GetInstance()->Update();
}

void Framework::PreDraw()
{
    DXCommon::GetInstance()->PreDraw();
    SrvManager::GetInstance()->PreDraw();
}

void Framework::Draw()
{
#ifdef USE_IMGUI
    bool useEditorViewport = ImGuiManager::GetInstance()->IsShow();
#else
    bool useEditorViewport = false;
#endif

    if (useEditorViewport) {
        DXCommon::GetInstance()->BeginPostEffectToTexture(1);
        OffScreen::GetInstance()->Draw();
        DXCommon::GetInstance()->EndPostEffectToTexture(1);

#ifdef USE_IMGUI
        if (EditorManager::GetInstance()->IsSceneViewportVisible()) {
            DXCommon::GetInstance()->FlushCommandList();
            DXCommon::GetInstance()->BeginSceneViewportDraw(2);
            Object3dCommon::GetInstance()->SetOverrideCamera(EditorManager::GetInstance()->GetDebugCamera());
            SceneManager::GetInstance()->DrawDebugView();
            Object3dCommon::GetInstance()->SetOverrideCamera(nullptr);
            DXCommon::GetInstance()->EndSceneViewportDraw(2);
        }
#endif

        DXCommon::GetInstance()->SwapChainDrawOnly();
    } else {
        DXCommon::GetInstance()->SwapChainDraw();
        OffScreen::GetInstance()->Draw();
    }

#ifdef USE_IMGUI
    EditorManager::GetInstance()->Draw();
    ImGuiManager::GetInstance()->End();

    ImGuiManager::GetInstance()->Draw();
#endif
    DXCommon::GetInstance()->PostDraw();
    TextureManager::GetInstance()->ReleaseIntermediateResources();

    // 基底クラスの描画処理（純粋仮想関数として宣言されているため、必ずオーバーライドする必要があります）
}
void Framework::Run()
{
    constexpr double kFixedStepSec = 1.0 / 60.0;
    constexpr double kSnapMinSec = 1.0 / 68.0;
    constexpr double kSnapMaxSec = 1.0 / 54.0;
    constexpr double kMaxFrameDeltaSec = 0.1;
    constexpr int kMaxSubSteps = 4;

    Initialize();
    lastFrameTime_ = std::chrono::steady_clock::now();
    accumulator_ = 0.0;
    isFirstFrame_ = true;

    while (true) {
        auto now = std::chrono::steady_clock::now();
        double rawDeltaSec = kFixedStepSec;
        double frameDelta = kFixedStepSec;
        if (isFirstFrame_) {
            isFirstFrame_ = false;
        } else {
            rawDeltaSec = std::chrono::duration<double>(now - lastFrameTime_).count();
            frameDelta = rawDeltaSec;
            if (frameDelta >= kSnapMinSec && frameDelta <= kSnapMaxSec) {
                frameDelta = kFixedStepSec;
            }
            frameDelta = std::clamp(frameDelta, 0.0, kMaxFrameDeltaSec);
        }
        lastFrameTime_ = now;
        accumulator_ += frameDelta;

        PerfRecorder::GetInstance()->BeginFrame();

        Update();
        if (IsEnd()) {
            break;
        }

        int stepCount = 0;
        while (accumulator_ >= kFixedStepSec && stepCount < kMaxSubSteps) {
            if (stepCount > 0) {
                Input::GetInstance()->ConsumeTriggers();
                PrimitiveDrawer::GetInstance()->Clear();
            }

            FixedUpdate();

            if (SceneManager::GetInstance()->ConsumeSceneChanged()) {
                lastFrameTime_ = std::chrono::steady_clock::now();
                accumulator_ = 0.0;
                break;
            }

            accumulator_ -= kFixedStepSec;
            ++stepCount;
        }

        // スパイラル・オブ・デス防止（最大更新回数に達しても大きく遅れている場合は残差を捨てる）
        if (stepCount == kMaxSubSteps && accumulator_ > kFixedStepSec) {
            accumulator_ = 0.0;
        }

        PostUpdate();
        PreDraw();
        Draw();
        PerfRecorder::GetInstance()->EndFrame(rawDeltaSec);
    }
    Finalize();
}

} // namespace F9Engine
