#include "PbdCommon.h"
#include "PSOManager.h"
#include "DXCommon.h"
#include "Logger.h"

namespace F9Engine {


void PbdCommon::Initialize() {
    PsoConfig config{};

    PsoConfig::ShaderPath vsPath{ ShaderType::VS, L"resources/shaders/PBD/PBD.VS.hlsl", "main", L"vs_6_0" };
    PsoConfig::ShaderPath psPath{ ShaderType::PS, L"resources/shaders/PBD/PBD.PS.hlsl", "main", L"ps_6_0" };

    config.shaderPaths.push_back(vsPath);
    config.shaderPaths.push_back(psPath);

    config.rootSignatureGenerator = []() {
        return RootSignatureBuilder()
            // 0. WVP (CBV b0, Vertex)
            .AddCBV(0, D3D12_SHADER_VISIBILITY_VERTEX)
            // 1. Material (CBV b0, Pixel)
            .AddCBV(0, D3D12_SHADER_VISIBILITY_PIXEL)
            // 2. Texture (Table t0, Pixel)
            .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, D3D12_SHADER_VISIBILITY_PIXEL)
            // 3. Camera (CBV b1, Pixel)
            .AddCBV(1, D3D12_SHADER_VISIBILITY_PIXEL)
            // スタティックサンプラー
            .AddStaticSampler(PSOManager::GetInstance()->StaticSamplers())
            // ビルド
            .Build(DXCommon::GetInstance()->GetDevice().Get());
    };

    config.inputLayoutGenerator = []() {
        InputLayout inputLayout = {};
        inputLayout.inputElement = {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        };
        inputLayout.inputLayout.pInputElementDescs = inputLayout.inputElement.data();
        inputLayout.inputLayout.NumElements = static_cast<UINT>(inputLayout.inputElement.size());
        return inputLayout;
    };

    // 深度設定
    config.depthEnable = true;
    config.depthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    config.cullMode = D3D12_CULL_MODE_NONE; // 布の裏面も描画

    // PSOManager に登録
    PSOManager::GetInstance()->RegisterPsoGenerator("PBD", config);

    // PSOとRootSignatureを取得してキャッシュ
    auto psoSet = PSOManager::GetInstance()->GetPso("PBD");
    rootSignature_ = psoSet.rootSignature;
    graphicsPipelineState_ = psoSet.pipelineState;

    // ─── PBD GPU シミュレーション用 Compute Shader PSO の登録 ───
    // 1. 外力・風・予測位置更新 (PBDIntegrateCS)
    {
        PsoConfig csConfig{};
        csConfig.shaderPaths.push_back({
            ShaderType::CS,
            L"resources/shaders/PBD/PBDIntegrate.CS.hlsl",
            "main",
            L"cs_6_0"
        });
        csConfig.rootSignatureGenerator = []() {
            return RootSignatureBuilder()
                .SetFlags(D3D12_ROOT_SIGNATURE_FLAG_NONE)
                .AddCBV(0, D3D12_SHADER_VISIBILITY_ALL) // b0: PbdSimParams
                .AddUAV(0, D3D12_SHADER_VISIBILITY_ALL) // u0: gPoints
                .Build(DXCommon::GetInstance()->GetDevice().Get());
        };
        PSOManager::GetInstance()->RegisterPsoGenerator("PBDIntegrateCS", csConfig);
    }

    // 2. グラフ彩色バッチ単位の制約解消 (PBDConstraintCS)
    {
        PsoConfig csConfig{};
        csConfig.shaderPaths.push_back({
            ShaderType::CS,
            L"resources/shaders/PBD/PBDConstraint.CS.hlsl",
            "main",
            L"cs_6_0"
        });
        csConfig.rootSignatureGenerator = []() {
            return RootSignatureBuilder()
                .SetFlags(D3D12_ROOT_SIGNATURE_FLAG_NONE)
                .AddCBV(0, D3D12_SHADER_VISIBILITY_ALL) // b0: PbdSimParams
                .AddCBV(1, D3D12_SHADER_VISIBILITY_ALL) // b1: PbdBatchParams
                .AddSRV(0, D3D12_SHADER_VISIBILITY_ALL) // t0: gConstraints
                .AddUAV(0, D3D12_SHADER_VISIBILITY_ALL) // u0: gPoints
                .Build(DXCommon::GetInstance()->GetDevice().Get());
        };
        PSOManager::GetInstance()->RegisterPsoGenerator("PBDConstraintCS", csConfig);
    }

    // 3. スフィアコライダー衝突解決 (PBDCollisionCS)
    {
        PsoConfig csConfig{};
        csConfig.shaderPaths.push_back({
            ShaderType::CS,
            L"resources/shaders/PBD/PBDCollision.CS.hlsl",
            "main",
            L"cs_6_0"
        });
        csConfig.rootSignatureGenerator = []() {
            return RootSignatureBuilder()
                .SetFlags(D3D12_ROOT_SIGNATURE_FLAG_NONE)
                .AddCBV(0, D3D12_SHADER_VISIBILITY_ALL) // b0: PbdSimParams
                .AddSRV(0, D3D12_SHADER_VISIBILITY_ALL) // t0: gColliders
                .AddUAV(0, D3D12_SHADER_VISIBILITY_ALL) // u0: gPoints
                .Build(DXCommon::GetInstance()->GetDevice().Get());
        };
        PSOManager::GetInstance()->RegisterPsoGenerator("PBDCollisionCS", csConfig);
    }

    // 4. 位置確定・速度更新・減衰 (PBDFinalizeCS)
    {
        PsoConfig csConfig{};
        csConfig.shaderPaths.push_back({
            ShaderType::CS,
            L"resources/shaders/PBD/PBDFinalize.CS.hlsl",
            "main",
            L"cs_6_0"
        });
        csConfig.rootSignatureGenerator = []() {
            return RootSignatureBuilder()
                .SetFlags(D3D12_ROOT_SIGNATURE_FLAG_NONE)
                .AddCBV(0, D3D12_SHADER_VISIBILITY_ALL) // b0: PbdSimParams
                .AddUAV(0, D3D12_SHADER_VISIBILITY_ALL) // u0: gPoints
                .Build(DXCommon::GetInstance()->GetDevice().Get());
        };
        PSOManager::GetInstance()->RegisterPsoGenerator("PBDFinalizeCS", csConfig);
    }

    // 5. 頂点バッファ・法線生成 (PBDBuildVertexCS)
    {
        PsoConfig csConfig{};
        csConfig.shaderPaths.push_back({
            ShaderType::CS,
            L"resources/shaders/PBD/PBDBuildVertex.CS.hlsl",
            "main",
            L"cs_6_0"
        });
        csConfig.rootSignatureGenerator = []() {
            return RootSignatureBuilder()
                .SetFlags(D3D12_ROOT_SIGNATURE_FLAG_NONE)
                .AddCBV(0, D3D12_SHADER_VISIBILITY_ALL) // b0: PbdSimParams
                .AddSRV(0, D3D12_SHADER_VISIBILITY_ALL) // t0: gPoints
                .AddUAV(0, D3D12_SHADER_VISIBILITY_ALL) // u0: gVertices
                .Build(DXCommon::GetInstance()->GetDevice().Get());
        };
        PSOManager::GetInstance()->RegisterPsoGenerator("PBDBuildVertexCS", csConfig);
    }
}

void PbdCommon::PbdCommonDraw() {
    auto commandList = DXCommon::GetInstance()->GetCommandList();
    commandList->SetGraphicsRootSignature(rootSignature_.Get());
    commandList->SetPipelineState(graphicsPipelineState_.Get());
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}

} // namespace F9Engine
