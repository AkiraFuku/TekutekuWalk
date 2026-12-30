#include "ImGuiManager.h"
#include "SrvManager.h"
#include "WinApp.h"
#include "DXCommon.h"
#include <filesystem>
#ifdef USE_IMGUI
#include"imgui.h"
#include"imgui_impl_dx12.h"
#include"imgui_impl_win32.h"
#endif // USE_IMGUI

namespace F9Engine {


void ImGuiManager::Initialize() {
    #ifdef USE_IMGUI

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = "externals/imgui/my_imgui_settings.ini";

    // 日本語フォントの読み込み（Windows標準フォントを優先順に探索）
    static const char* kJapaneseFontCandidates[] = {
        "C:/Windows/Fonts/meiryo.ttc",
        "C:/Windows/Fonts/YuGothM.ttc",
        "C:/Windows/Fonts/msgothic.ttc"
    };
    for (const char* fontPath : kJapaneseFontCandidates) {
        std::error_code ec;
        if (std::filesystem::exists(fontPath, ec)) {
            ImFont* jpFont = io.Fonts->AddFontFromFileTTF(
                fontPath, 16.0f, nullptr, io.Fonts->GetGlyphRangesJapanese());
            if (jpFont) {
                io.FontDefault = jpFont;
                break;
            }
        }
    }

    ImGui::StyleColorsDark();
    ImGui_ImplWin32_Init(WinApp::GetInstance()->GetHwnd());

    // InitInfo をスタック変数で初期化（newによるメモリリークを修正）
    ImGui_ImplDX12_InitInfo initInfo = {};
    initInfo.Device = DXCommon::GetInstance()->GetDevice().Get();
    initInfo.CommandQueue = DXCommon::GetInstance()->GetCommandQueue().Get(); // 必須: テクスチャアップロード用
    initInfo.NumFramesInFlight =
        static_cast<int>(DXCommon::GetInstance()->GetSwapChainBufferCount());
    initInfo.RTVFormat = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    initInfo.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
    initInfo.SrvDescriptorHeap = SrvManager::GetInstance()->GetDescriptorHeap().Get();

    // SRVアロケーターコールバックを SrvManager と連携して設定
    initInfo.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu, D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu) {
        uint32_t index = SrvManager::GetInstance()->AllocateSRV();
        *out_cpu = SrvManager::GetInstance()->GetCPUDescriptorHandle(index);
        *out_gpu = SrvManager::GetInstance()->GetGPUDescriptorHandle(index);
    };
    initInfo.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE, D3D12_GPU_DESCRIPTOR_HANDLE) {
        // 現在の SrvManager は解放機能未実装のためノーオップ
    };

    ImGui_ImplDX12_Init(&initInfo);

#endif // USE_IMGUI

}
void ImGuiManager::Finalize() {
    #ifdef USE_IMGUI

    ImGui_ImplDX12_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
#endif // USE_IMGUI

}
void ImGuiManager::Begin() {
    #ifdef USE_IMGUI

#if defined(NDEBUG)
    if (!isShow_) {
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    } else {
        ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
    }
#endif

    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
#endif // USE_IMGUI

}
void ImGuiManager::End() {
    #ifdef USE_IMGUI

    ImGui::Render();
#endif // USE_IMGUI

}
void ImGuiManager::Draw() {
    #ifdef USE_IMGUI

    // 非表示設定時はGPU描画をスキップ
    if (!isShow_) {
        return;
    }

    ID3D12GraphicsCommandList* commandList = DXCommon::GetInstance()->GetCommandList().Get();

    ID3D12DescriptorHeap* ppHeaps[] = { SrvManager::GetInstance()->GetDescriptorHeap().Get() };
    commandList->SetDescriptorHeaps(_countof(ppHeaps), ppHeaps);
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), commandList);
#endif // USE_IMGUI

}

void ImGuiManager::SetShow(bool show) {
    isShow_ = show;
    WinApp::GetInstance()->RefreshCursor();
}

void ImGuiManager::ToggleShow() {
    isShow_ = !isShow_;
    WinApp::GetInstance()->RefreshCursor();
}

} // namespace F9Engine
