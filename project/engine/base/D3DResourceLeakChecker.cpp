#include "D3DResourceLeakChecker.h"

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl.h>

namespace F9Engine {


D3DResourceLeakChecker::~D3DResourceLeakChecker(){
      // D3D12デバッグレイヤーを有効にしている場合、リソースのリークをチェック
        Microsoft::WRL::ComPtr<IDXGIDebug1> debug;
        if (SUCCEEDED(DXGIGetDebugInterface1(0, IID_PPV_ARGS(&debug)))) {
        debug->ReportLiveObjects(DXGI_DEBUG_ALL,DXGI_DEBUG_RLO_ALL);
        debug->ReportLiveObjects(DXGI_DEBUG_APP,DXGI_DEBUG_RLO_ALL);
        debug->ReportLiveObjects(DXGI_DEBUG_D3D12,DXGI_DEBUG_RLO_ALL);

       
        }
}

} // namespace F9Engine
