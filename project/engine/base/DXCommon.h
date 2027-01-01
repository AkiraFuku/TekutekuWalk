#pragma once

#include "WinApp.h"
#include <array> //
#include <d3d12.h>
#include <dxcapi.h>
#include <dxgi1_6.h>
#include <wrl.h>

#pragma comment(lib, "dxcompiler.lib")
#include "DirectXTex.h"
#include "Vector4.h"
#include "d3dx12.h"
#include <chrono>
#include <memory>
#include "Singleton.h"

namespace F9Engine {


class DXCommon : public Singleton<DXCommon> {
public:
    friend class Singleton<DXCommon>;
    friend struct std::default_delete<DXCommon>;

    void Initialize();
    void Finalize();

    // 描画開始前処理
    void PreDraw();
    // 描画終了後処理
    void PostDraw();
    void SwapChainDraw();
    // エディターViewport用：RenderTexture[0]の描画をOffScreenポストエフェクトでrenderTextures_[index]へ出力
    void BeginPostEffectToTexture(size_t index = 1);
    void EndPostEffectToTexture(size_t index = 1);
    // エディターScene(Debug)ビュー用：指定レンダーテクスチャに直接3Dシーンを描画
    void BeginSceneViewportDraw(size_t index = 2);
    void EndSceneViewportDraw(size_t index = 2);
    // コマンドリストを一旦実行・完了待機し、次パス用にリセットする
    void FlushCommandList();
    // エディターViewport用：SwapChainのみをクリアして描画ターゲットにセット
    void SwapChainDrawOnly();

    // getter
    Microsoft::WRL::ComPtr<ID3D12Device> GetDevice() const {
        return device_.Get();
    }
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> GetCommandList() const {
        return commandList_.Get();
    }
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> GetCommandQueue() const {
        return commandQueue_.Get();
    }
    const std::string& GetAdapterName() const {
        return adapterName_;
    }
    // コンパイルシェーダー
    Microsoft::WRL::ComPtr<IDxcBlob> CompileShader(const std::wstring& filePath,
        const wchar_t* profile);
    // クリエイトバッファ
    Microsoft::WRL::ComPtr<ID3D12Resource>
        CreateBufferResource(size_t sizeInBytes);
    // クリエイトUAVバッファ (DefaultHeap + ALLOW_UNORDERED_ACCESS)
    Microsoft::WRL::ComPtr<ID3D12Resource>
        CreateUAVBufferResource(size_t sizeInBytes);
    // クリエイトテクスチャ
    Microsoft::WRL::ComPtr<ID3D12Resource>
        CreateTextureResourse(const DirectX::TexMetadata& metadata);
    // アップロードテクスチャ
    Microsoft::WRL::ComPtr<ID3D12Resource>
        UploadTextureData(const Microsoft::WRL::ComPtr<ID3D12Resource> textur,
            const DirectX::ScratchImage& mipImages);

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap>
        CreateDescriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE heepType, UINT numDescriptors,
            bool shaderVisible);

    uint32_t GetSwapChainBufferCount() const {
        return swapChainDesc_.BufferCount;
    }

    WinApp* GetWinApp() const {
        return WinApp::GetInstance();
    }
    static const float kDeltaTime;


    struct RenderTexture {
        Microsoft::WRL::ComPtr<ID3D12Resource> resource;
        uint32_t srvIndex;
        D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle;
        Vector4 clearColor;
    };

    void CreateRenderTexture(DXGI_FORMAT format, const Vector4& ClearColor);
    void CreateDepthTexture(DXGI_FORMAT format);


    const RenderTexture& GetRenderTexture(size_t index) const {
        return renderTextures_.at(index);
    }
    uint32_t GetRenderTextureSrvIndex(size_t index = 0) const {
        return renderTextures_.at(index).srvIndex;
    }  uint32_t GetDepthTextureSrvIndex() const {
        return depthTexture_.srvIndex;
    }

    /// 次フレームの描画完了時にスクリーンショットを PNG 保存する
    /// captureGameViewOnly=true のとき、エディタ表示中でも Game ビュー(ゲーム画面のみ)を保存
    void RequestScreenshot(const std::string& filePath, bool captureGameViewOnly = true);
    bool IsScreenshotPending() const { return screenshotPending_; }
    const std::string& GetLastScreenshotPath() const { return lastScreenshotPath_; }

protected:
    DXCommon() = default;
    ~DXCommon() override = default;

private:
    void RenderTextureDraw(size_t index = 0);
    void DepthTextureDraw();

    // FPS固定
    void InitializeFixFPS();
    // FPS更新
    void UpdateFixFPS();
    // 記録用時間
    std::chrono::steady_clock::time_point reference_;

private:
    HRESULT hr_;

    void CreateDevice();
    // D3D12デバイス
    Microsoft::WRL::ComPtr<ID3D12Device> device_;
    // DXGIファクトリー
    Microsoft::WRL::ComPtr<IDXGIFactory7> dxgiFactory_;

    // コマンドキュー
    void CreateCommand();
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> commandQueue_;
    // コマンドアロケーター
    Microsoft::WRL::ComPtr<ID3D12CommandAllocator> commandAllocator_;
    // コマンドリスト
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> commandList_;
    // レンダーテクスチャ
public:
    // レンダーテクスチャの枚数（メイン描画 + Gameビュー + Scene(Debug)ビュー）
    static constexpr size_t kRenderTextureCount = 3;



private:
    std::array<RenderTexture, kRenderTextureCount> renderTextures_;
    Microsoft::WRL::ComPtr<ID3D12Resource>
        CreateRenderTextureResource(DXGI_FORMAT format, const Vector4& ClearColor);
    // レンダーテクスチャリソースデスクリプション
    D3D12_RESOURCE_DESC renderTextureResourceDesc_{};
    D3D12_HEAP_PROPERTIES renderTextureHeapProperties_{};
    // レンダーテクスチャのRTV
    void CreateRenderTextureRTV();

    struct DepthTexture {
        Microsoft::WRL::ComPtr<ID3D12Resource> resource;
        uint32_t srvIndex;
        D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle;
    };
    DepthTexture depthTexture_;
    Microsoft::WRL::ComPtr<ID3D12Resource>
        CreateDepthTextureResource(DXGI_FORMAT format);
    void CreateDepthTextureDSV();
    D3D12_RESOURCE_BARRIER depthBarrier_{};
    // スワップチェーン
    void CreateSwapChain();
    Microsoft::WRL::ComPtr<IDXGISwapChain4> swapChain_;
    DXGI_SWAP_CHAIN_DESC1 swapChainDesc_{};



    // 各種ディスクプリプターヒープ
    void CreateDescriptorHeaps();
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> rtvHeap_;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> dsvHeap_;
    uint32_t descriptorSizeRTV_;
    uint32_t descriptorSizeDSV_;

    // レンダーターゲットビュー
    void CreateRenderTargetView();
    std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, 2> swapChainResources_;
    D3D12_RENDER_TARGET_VIEW_DESC rtvDesc_{};
    // ディスクリプタ２つ用意
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandles_[2];
    D3D12_CPU_DESCRIPTOR_HANDLE GetCPUDescriptorHandle(
        const Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> descriptorHeap,
        uint32_t descriptorSize, uint32_t index);
    D3D12_GPU_DESCRIPTOR_HANDLE GetGPUDescriptorHandle(
        const Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> descriptorHeap,
        uint32_t descriptorSize, uint32_t index);
    // フェンス
    void CreateFence();
    Microsoft::WRL::ComPtr<ID3D12Fence> fence_ = nullptr;
    HANDLE fenceEvent_ = nullptr;
    // ビューポート矩形
    void CreateViewport();
    D3D12_VIEWPORT viewport_{};
    // シザー矩形
    D3D12_RECT scissorRect_{};
    void CreateScissorRect();
    // DXCコンパイラ
    void CreateDXCompiler();
    Microsoft::WRL::ComPtr<IDxcUtils> dxcUtils = nullptr;
    Microsoft::WRL::ComPtr<IDxcCompiler3> dxcCompiler = nullptr;
    Microsoft::WRL::ComPtr<IDxcIncludeHandler> includeHandler = nullptr;
    // IMGUI初期化

    // バリア
    D3D12_RESOURCE_BARRIER barrier_{};
    // フェンス値
    uint64_t fenceValue_ = 0;

    // スクリーンショット自動保存用
    void EnsureScreenshotReadbackBuffer(const D3D12_RESOURCE_DESC& backBufferDesc);
    void SaveReadbackBufferToPng();
    bool screenshotPending_ = false;
    bool screenshotGameViewOnly_ = true;
    bool screenshotCopiedThisFrame_ = false;
    std::string screenshotPath_;
    std::string lastScreenshotPath_;
    Microsoft::WRL::ComPtr<ID3D12Resource> screenshotReadbackBuffer_;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT screenshotFootprint_{};
    UINT64 screenshotTotalBytes_ = 0;
    UINT screenshotWidth_ = 0;
    UINT screenshotHeight_ = 0;
    std::string adapterName_ = "Unknown GPU";
};

} // namespace F9Engine
