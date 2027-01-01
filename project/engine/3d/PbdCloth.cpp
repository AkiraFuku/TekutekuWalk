#include "PbdCloth.h"
#include "PbdCommon.h"
#include "DXCommon.h"
#include "PSOManager.h"
#include "TextureManager.h"
#include "MathFunction.h"
#include "PerfRecorder.h"
#include <chrono>
#include <cstring>
#include <cassert>

namespace F9Engine {

namespace {
constexpr size_t kConstantBufferAlign = 256;
} // namespace


void PbdCloth::Initialize(const Vector3& startPos, const Vector3& endPos, int width, int height,
                          float k, float dt, float kDamping, const Vector3& gravity) {
    // 物理シミュレータ初期化（初期配置・制約情報・フォールバック用メタデータを保持）
    solver_.InitializeGrid(startPos, endPos, width, height, k, dt, kDamping, gravity);

    startPos_ = startPos;
    endPos_ = endPos;
    dt_ = dt;
    kDamping_ = kDamping;
    gravity_ = gravity;
    windTime_ = 0.0f;
    pendingSteps_ = 0;
    pointUploadDirty_ = true;
    gpuVerticesReady_ = false;
    gpuColliders_.clear();

    camera_ = PbdCommon::GetInstance()->GetDefaultCamera();

    // GPU バッファの作成
    CreateBuffers();
    CreateConstantBuffers();
    CreateGpuSimulationBuffers();

    // デフォルトテクスチャの読み込み
    SetTexture("resources/textures/common/white.png");
}

void PbdCloth::CreateBuffers() {
    int width  = solver_.GetWidth();
    int height = solver_.GetHeight();
    if (width < 2 || height < 2) return;

    vertexCount_ = static_cast<UINT>(width * height);
    indexCount_  = static_cast<UINT>((width - 1) * (height - 1) * 6);

    // 1. 頂点バッファの作成 (DEFAULT ヒープ + ALLOW_UNORDERED_ACCESS: Compute Shader が直接書き込む)
    vertexResource_ = DXCommon::GetInstance()->CreateUAVBufferResource(sizeof(VertexData) * vertexCount_);
    vertexBufferState_ = D3D12_RESOURCE_STATE_COMMON;

    vbv_.BufferLocation = vertexResource_->GetGPUVirtualAddress();
    vbv_.SizeInBytes = static_cast<UINT>(sizeof(VertexData) * vertexCount_);
    vbv_.StrideInBytes = sizeof(VertexData);

    // 2. インデックスバッファの作成 (UPLOAD)
    std::vector<uint32_t> indices;
    indices.reserve(indexCount_);

    for (int i = 0; i < width - 1; ++i) {
        for (int j = 0; j < height - 1; ++j) {
            uint32_t tl = static_cast<uint32_t>(i * height + j);
            uint32_t tr = static_cast<uint32_t>((i + 1) * height + j);
            uint32_t bl = static_cast<uint32_t>(i * height + (j + 1));
            uint32_t br = static_cast<uint32_t>((i + 1) * height + (j + 1));

            // 三角形 1: tl -> tr -> br
            indices.push_back(tl);
            indices.push_back(tr);
            indices.push_back(br);

            // 三角形 2: tl -> br -> bl
            indices.push_back(tl);
            indices.push_back(br);
            indices.push_back(bl);
        }
    }

    indexResource_ = DXCommon::GetInstance()->CreateBufferResource(sizeof(uint32_t) * indexCount_);
    uint32_t* indexDataPtr = nullptr;
    indexResource_->Map(0, nullptr, reinterpret_cast<void**>(&indexDataPtr));
    std::memcpy(indexDataPtr, indices.data(), sizeof(uint32_t) * indexCount_);
    indexResource_->Unmap(0, nullptr);

    ibv_.BufferLocation = indexResource_->GetGPUVirtualAddress();
    ibv_.SizeInBytes = static_cast<UINT>(sizeof(uint32_t) * indexCount_);
    ibv_.Format = DXGI_FORMAT_R32_UINT;
}

void PbdCloth::CreateConstantBuffers() {
    auto dxCommon = DXCommon::GetInstance();

    // WVP
    transformResource_ = dxCommon->CreateBufferResource(sizeof(TransformationMatrix));
    transformResource_->Map(0, nullptr, reinterpret_cast<void**>(&transformData_));
    transformData_->WVP = Makeidentity4x4();
    transformData_->World = Makeidentity4x4();
    transformData_->WorldInverseTranspose = Makeidentity4x4();

    // Material
    materialResource_ = dxCommon->CreateBufferResource(sizeof(MaterialCB));
    materialResource_->Map(0, nullptr, reinterpret_cast<void**>(&materialData_));
    materialData_->color = { 1.0f, 1.0f, 1.0f, 1.0f };
    materialData_->enableLighting = 1;

    // Camera (256バイト境界整列)
    size_t cameraBufferSize = (sizeof(CameraForGPU) + 0xff) & ~0xff;
    cameraResource_ = dxCommon->CreateBufferResource(cameraBufferSize);
    cameraResource_->Map(0, nullptr, reinterpret_cast<void**>(&cameraData_));
    cameraData_->worldPosition = { 0.0f, 0.0f, -10.0f };
    cameraData_->farClip = 1000.0f;
    cameraData_->cameraForward = { 0.0f, 0.0f, 1.0f };
}

void PbdCloth::CreateGpuSimulationBuffers() {
    int width  = solver_.GetWidth();
    int height = solver_.GetHeight();
    if (width < 2 || height < 2) return;

    auto dxCommon = DXCommon::GetInstance();
    const uint32_t pointCount = static_cast<uint32_t>(width * height);

    // 1. 質点バッファ (DEFAULT + UAV) と初期アップロード用バッファ (UPLOAD)
    pointResource_ = dxCommon->CreateUAVBufferResource(sizeof(GpuPoint) * pointCount);
    pointBufferState_ = D3D12_RESOURCE_STATE_COMMON;

    pointUploadResource_ = dxCommon->CreateBufferResource(sizeof(GpuPoint) * pointCount);
    pointUploadResource_->Map(0, nullptr, reinterpret_cast<void**>(&pointUploadData_));

    // 2. 制約バッファをグラフ彩色（最大 8 色：距離 4 色 + 曲げ 4 色）でグループ化して生成
    std::vector<GpuConstraint> colorGroups[kMaxColorBatches];
    const auto& points = solver_.GetPoints();

    auto toIdx = [height](int i, int j) -> uint32_t {
        return static_cast<uint32_t>(i * height + j);
    };

    // Color 0 / 1: 横距離制約 (i % 2)
    for (int i = 0; i < width - 1; ++i) {
        const uint32_t color = static_cast<uint32_t>(i % 2);
        for (int j = 0; j < height; ++j) {
            float rest = Length(points[i][j].position - points[i + 1][j].position);
            colorGroups[color].push_back({ toIdx(i, j), toIdx(i + 1, j), rest, 1.0f });
        }
    }

    // Color 2 / 3: 縦距離制約 (j % 2)
    for (int i = 0; i < width; ++i) {
        for (int j = 0; j < height - 1; ++j) {
            const uint32_t color = 2u + static_cast<uint32_t>(j % 2);
            float rest = Length(points[i][j].position - points[i][j + 1].position);
            colorGroups[color].push_back({ toIdx(i, j), toIdx(i, j + 1), rest, 1.0f });
        }
    }

    // Color 4 / 5: 横曲げ制約 ((i / 2) % 2)
    for (int i = 0; i < width - 2; ++i) {
        const uint32_t color = 4u + static_cast<uint32_t>((i / 2) % 2);
        for (int j = 0; j < height; ++j) {
            float rest = Length(points[i][j].position - points[i + 2][j].position);
            colorGroups[color].push_back({ toIdx(i, j), toIdx(i + 2, j), rest, 0.5f });
        }
    }

    // Color 6 / 7: 縦曲げ制約 ((j / 2) % 2)
    for (int i = 0; i < width; ++i) {
        for (int j = 0; j < height - 2; ++j) {
            const uint32_t color = 6u + static_cast<uint32_t>((j / 2) % 2);
            float rest = Length(points[i][j].position - points[i][j + 2].position);
            colorGroups[color].push_back({ toIdx(i, j), toIdx(i, j + 2), rest, 0.5f });
        }
    }

    std::vector<GpuConstraint> packedConstraints;
    colorBatches_.clear();
    for (uint32_t c = 0; c < kMaxColorBatches; ++c) {
        if (colorGroups[c].empty()) continue;
        ColorBatch batch{};
        batch.offset = static_cast<uint32_t>(packedConstraints.size());
        batch.count  = static_cast<uint32_t>(colorGroups[c].size());
        colorBatches_.push_back(batch);
        packedConstraints.insert(packedConstraints.end(), colorGroups[c].begin(), colorGroups[c].end());
    }

    const size_t constraintBytes = (packedConstraints.empty() ? 1 : packedConstraints.size()) * sizeof(GpuConstraint);
    constraintResource_ = dxCommon->CreateBufferResource(constraintBytes);
    if (!packedConstraints.empty()) {
        GpuConstraint* dst = nullptr;
        constraintResource_->Map(0, nullptr, reinterpret_cast<void**>(&dst));
        std::memcpy(dst, packedConstraints.data(), sizeof(GpuConstraint) * packedConstraints.size());
        constraintResource_->Unmap(0, nullptr);
    }

    // 3. スフィアコライダー用バッファ (UPLOAD, 最大 16 個)
    colliderResource_ = dxCommon->CreateBufferResource(sizeof(GpuSphereCollider) * kMaxSphereColliders);
    colliderResource_->Map(0, nullptr, reinterpret_cast<void**>(&colliderData_));
    std::memset(colliderData_, 0, sizeof(GpuSphereCollider) * kMaxSphereColliders);

    // 4. シミュレーション定数バッファ (2 スロット x 256B: スロット0=通常, スロット1=最終反復)
    simParamsResource_ = dxCommon->CreateBufferResource(kConstantBufferAlign * 2);
    simParamsResource_->Map(0, nullptr, reinterpret_cast<void**>(&simParamsData_));
    std::memset(simParamsData_, 0, kConstantBufferAlign * 2);

    // 5. 制約バッチ定数バッファ (最大 8 スロット x 256B)
    batchParamsResource_ = dxCommon->CreateBufferResource(kConstantBufferAlign * kMaxColorBatches);
    batchParamsResource_->Map(0, nullptr, reinterpret_cast<void**>(&batchParamsData_));
    std::memset(batchParamsData_, 0, kConstantBufferAlign * kMaxColorBatches);

    for (size_t i = 0; i < colorBatches_.size(); ++i) {
        GpuBatchParams bp{};
        bp.offset = colorBatches_[i].offset;
        bp.count  = colorBatches_[i].count;
        std::memcpy(batchParamsData_ + i * kConstantBufferAlign, &bp, sizeof(GpuBatchParams));
    }
}

void PbdCloth::SyncGpuParameters() {
    int width  = solver_.GetWidth();
    int height = solver_.GetHeight();
    if (width < 2 || height < 2 || !simParamsData_) return;

    // コライダー配列の同期
    const uint32_t colliderCount = static_cast<uint32_t>(
        (gpuColliders_.size() < kMaxSphereColliders) ? gpuColliders_.size() : kMaxSphereColliders);
    if (colliderCount > 0 && colliderData_) {
        std::memcpy(colliderData_, gpuColliders_.data(), sizeof(GpuSphereCollider) * colliderCount);
    }

    GpuSimParams params{};
    params.width = static_cast<uint32_t>(width);
    params.height = static_cast<uint32_t>(height);
    params.pointCount = static_cast<uint32_t>(width * height);
    params.colliderCount = colliderCount;
    params.gravity = gravity_;
    params.dt = dt_;
    params.baseWind = baseWind_;
    params.windTurbulence = windTurbulence_;
    params.windTime = windTime_;
    params.kDamping = kDamping_;
    params.hasWind = (Length(baseWind_) > 0.0001f) ? 1u : 0u;
    params.isLastIter = 0u;
    params.startPos = startPos_;
    params.endPos = endPos_;

    // スロット 0: 通常用 (isLastIter = 0)
    std::memcpy(simParamsData_, &params, sizeof(GpuSimParams));
    // スロット 1: Collision 最終反復用 (isLastIter = 1)
    params.isLastIter = 1u;
    std::memcpy(simParamsData_ + kConstantBufferAlign, &params, sizeof(GpuSimParams));
}

void PbdCloth::TransitionResource(ID3D12GraphicsCommandList* commandList,
                                  ID3D12Resource* resource,
                                  D3D12_RESOURCE_STATES& currentState,
                                  D3D12_RESOURCE_STATES nextState) {
    if (!commandList || !resource || currentState == nextState) {
        return;
    }
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    barrier.Transition.pResource = resource;
    barrier.Transition.StateBefore = currentState;
    barrier.Transition.StateAfter = nextState;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    commandList->ResourceBarrier(1, &barrier);
    currentState = nextState;
}

void PbdCloth::DispatchGpuSimulation(ID3D12GraphicsCommandList* commandList) {
    if (!commandList || !pointResource_ || !vertexResource_) return;
    if (pendingSteps_ <= 0 && !pointUploadDirty_ && gpuVerticesReady_) return;

    int width  = solver_.GetWidth();
    int height = solver_.GetHeight();
    if (width < 2 || height < 2) return;

    const uint32_t pointCount = static_cast<uint32_t>(width * height);
    const uint32_t pointGroups = (pointCount + 63u) / 64u;

    // 1. 初期配置または固定点/質量変更があれば質点バッファへアップロード
    if (pointUploadDirty_ && pointUploadData_) {
        const auto& points = solver_.GetPoints();
        for (int i = 0; i < width; ++i) {
            for (int j = 0; j < height; ++j) {
                const uint32_t idx = static_cast<uint32_t>(i * height + j);
                const auto& src = points[i][j];
                GpuPoint dst{};
                dst.position = src.position;
                dst.invMass = src.isFixed ? 0.0f : (src.mass > 0.0001f ? 1.0f / src.mass : 1.0f);
                dst.estPosition = src.estimationPosition;
                dst.isFixed = src.isFixed ? 1u : 0u;
                dst.oldPosition = src.position;
                dst.pad0 = 0.0f;
                dst.velocity = src.velocity;
                dst.pad1 = 0.0f;
                pointUploadData_[idx] = dst;
            }
        }

        TransitionResource(commandList, pointResource_.Get(), pointBufferState_, D3D12_RESOURCE_STATE_COPY_DEST);
        commandList->CopyResource(pointResource_.Get(), pointUploadResource_.Get());
        pointUploadDirty_ = false;
    }

    SyncGpuParameters();

    const D3D12_GPU_VIRTUAL_ADDRESS simCbAddr0 = simParamsResource_->GetGPUVirtualAddress();
    const D3D12_GPU_VIRTUAL_ADDRESS simCbAddr1 = simCbAddr0 + kConstantBufferAlign;
    const D3D12_GPU_VIRTUAL_ADDRESS pointGpuAddr = pointResource_->GetGPUVirtualAddress();
    const D3D12_GPU_VIRTUAL_ADDRESS constraintGpuAddr = constraintResource_->GetGPUVirtualAddress();
    const D3D12_GPU_VIRTUAL_ADDRESS colliderGpuAddr = colliderResource_->GetGPUVirtualAddress();
    const D3D12_GPU_VIRTUAL_ADDRESS vertexGpuAddr = vertexResource_->GetGPUVirtualAddress();

    D3D12_RESOURCE_BARRIER uavBarrier{};
    uavBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    uavBarrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    uavBarrier.UAV.pResource = pointResource_.Get();

    auto psoMgr = PSOManager::GetInstance();

    // 2. 蓄積されたステップ数分だけ GPU シミュレーションを実行
    const int executedSteps = pendingSteps_;
    const bool recordPerf = (executedSteps == 1);
    auto cpuStart = std::chrono::steady_clock::now();
    if (recordPerf) {
        PerfRecorder::GetInstance()->MarkPbdBegin(commandList);
    }

    if (pendingSteps_ > 0) {
        TransitionResource(commandList, pointResource_.Get(), pointBufferState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

        auto integratePso  = psoMgr->GetPso("PBDIntegrateCS");
        auto constraintPso = psoMgr->GetPso("PBDConstraintCS");
        auto collisionPso  = psoMgr->GetPso("PBDCollisionCS");
        auto finalizePso   = psoMgr->GetPso("PBDFinalizeCS");

        const uint32_t colliderCount = static_cast<uint32_t>(
            (gpuColliders_.size() < kMaxSphereColliders) ? gpuColliders_.size() : kMaxSphereColliders);

        for (int step = 0; step < pendingSteps_; ++step) {
            // 2-1. 外力・風・予測位置更新
            commandList->SetComputeRootSignature(integratePso.rootSignature.Get());
            commandList->SetPipelineState(integratePso.pipelineState.Get());
            commandList->SetComputeRootConstantBufferView(0, simCbAddr0);
            commandList->SetComputeRootUnorderedAccessView(1, pointGpuAddr);
            commandList->Dispatch(pointGroups, 1, 1);
            commandList->ResourceBarrier(1, &uavBarrier);

            if (recordPerf && step == 0) {
                PerfRecorder::GetInstance()->MarkPbdConstraintBegin(commandList);
            }

            // 2-2. 制約の反復解消（グラフ彩色バッチごとに UAV バリア）
            for (int iter = 0; iter < solverIterations_; ++iter) {
                commandList->SetComputeRootSignature(constraintPso.rootSignature.Get());
                commandList->SetPipelineState(constraintPso.pipelineState.Get());
                commandList->SetComputeRootConstantBufferView(0, simCbAddr0);
                commandList->SetComputeRootShaderResourceView(2, constraintGpuAddr);
                commandList->SetComputeRootUnorderedAccessView(3, pointGpuAddr);

                for (size_t b = 0; b < colorBatches_.size(); ++b) {
                    const uint32_t batchGroups = (colorBatches_[b].count + 63u) / 64u;
                    commandList->SetComputeRootConstantBufferView(
                        1, batchParamsResource_->GetGPUVirtualAddress() + b * kConstantBufferAlign);
                    commandList->Dispatch(batchGroups, 1, 1);
                    commandList->ResourceBarrier(1, &uavBarrier);
                }

                // 2-3. スフィアコライダー衝突解決
                if (colliderCount > 0) {
                    const bool isLastIter = (iter == solverIterations_ - 1);
                    commandList->SetComputeRootSignature(collisionPso.rootSignature.Get());
                    commandList->SetPipelineState(collisionPso.pipelineState.Get());
                    commandList->SetComputeRootConstantBufferView(0, isLastIter ? simCbAddr1 : simCbAddr0);
                    commandList->SetComputeRootShaderResourceView(1, colliderGpuAddr);
                    commandList->SetComputeRootUnorderedAccessView(2, pointGpuAddr);
                    commandList->Dispatch(pointGroups, 1, 1);
                    commandList->ResourceBarrier(1, &uavBarrier);
                }
            }

            if (recordPerf && step == 0) {
                PerfRecorder::GetInstance()->MarkPbdConstraintEnd(commandList);
            }

            // 2-4. 位置確定・速度再計算・ダンピング
            commandList->SetComputeRootSignature(finalizePso.rootSignature.Get());
            commandList->SetPipelineState(finalizePso.pipelineState.Get());
            commandList->SetComputeRootConstantBufferView(0, simCbAddr0);
            commandList->SetComputeRootUnorderedAccessView(1, pointGpuAddr);
            commandList->Dispatch(pointGroups, 1, 1);
            commandList->ResourceBarrier(1, &uavBarrier);
        }

        pendingSteps_ = 0;
    }

    // 3. 質点バッファ(SRV) から法線を計算し、描画用頂点バッファ(UAV) へ直接出力
    TransitionResource(commandList, pointResource_.Get(), pointBufferState_, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    TransitionResource(commandList, vertexResource_.Get(), vertexBufferState_, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

    auto buildVertexPso = psoMgr->GetPso("PBDBuildVertexCS");
    commandList->SetComputeRootSignature(buildVertexPso.rootSignature.Get());
    commandList->SetPipelineState(buildVertexPso.pipelineState.Get());
    commandList->SetComputeRootConstantBufferView(0, simCbAddr0);
    commandList->SetComputeRootShaderResourceView(1, pointGpuAddr);
    commandList->SetComputeRootUnorderedAccessView(2, vertexGpuAddr);
    commandList->Dispatch(pointGroups, 1, 1);

    if (recordPerf) {
        PerfRecorder::GetInstance()->MarkPbdEnd(commandList);
        auto cpuEnd = std::chrono::steady_clock::now();
        double cpuUs = std::chrono::duration<double, std::micro>(cpuEnd - cpuStart).count();
        uint32_t totalConstraints = 0;
        for (const auto& cb : colorBatches_) { totalConstraints += cb.count; }
        PerfRecorder::GetInstance()->RecordPbdDispatchMeta(
            cpuUs, solver_.GetWidth(), solver_.GetHeight(),
            totalConstraints, static_cast<uint32_t>(colorBatches_.size()),
            solverIterations_, executedSteps, dt_);
    }

    // 4. 頂点バッファを描画用ステートへ遷移
    TransitionResource(commandList, vertexResource_.Get(), vertexBufferState_, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
    gpuVerticesReady_ = true;
}

void PbdCloth::Update() {
    // 初期化中の事前シミュレーション等（コマンドリスト外）でも安全に呼べるようステップ数を蓄積し、
    // 実際の Compute Shader 実行は Draw() 内のコマンドリスト記録中に行う
    windTime_ += dt_;
    ++pendingSteps_;
}

void PbdCloth::Draw() {
    if (!isVisible_ || indexCount_ == 0 || !vertexResource_ || !indexResource_) return;

    auto commandList = DXCommon::GetInstance()->GetCommandList();

    // 蓄積された物理ステップを GPU Compute Shader で実行し、頂点バッファを更新
    DispatchGpuSimulation(commandList.Get());

    // カメラの自動同期
    if (!camera_) {
        camera_ = PbdCommon::GetInstance()->GetDefaultCamera();
    }

    Matrix4x4 worldMatrix = MakeAffineMatrix(scale_, rotate_, translate_);
    Matrix4x4 wvpMatrix = worldMatrix;

    if (camera_) {
        wvpMatrix = Multiply(worldMatrix, camera_->GetViewProtectionMatrix());
        cameraData_->worldPosition = camera_->GetTranslate();
        cameraData_->farClip = 1000.0f;

        const Matrix4x4& mat = camera_->GetWorldMatrix();
        Vector3 forward = { mat.m[2][0], mat.m[2][1], mat.m[2][2] };
        cameraData_->cameraForward = Normalize(forward);
    }

    transformData_->WVP = wvpMatrix;
    transformData_->World = worldMatrix;
    transformData_->WorldInverseTranspose = Transpose(Inverse(worldMatrix));

    // PBD共通パイプラインステートのバインド
    PbdCommon::GetInstance()->PbdCommonDraw();

    // ルートパラメータの設定
    // 0: WVP (Vertex)
    commandList->SetGraphicsRootConstantBufferView(0, transformResource_->GetGPUVirtualAddress());
    // 1: Material (Pixel)
    commandList->SetGraphicsRootConstantBufferView(1, materialResource_->GetGPUVirtualAddress());
    // 2: Texture (Pixel Table)
    commandList->SetGraphicsRootDescriptorTable(2, TextureManager::GetInstance()->GetSrvHandleGPU(textureIndex_));
    // 3: Camera (Pixel)
    commandList->SetGraphicsRootConstantBufferView(3, cameraResource_->GetGPUVirtualAddress());

    // 頂点バッファ & インデックスバッファのセット
    commandList->IASetVertexBuffers(0, 1, &vbv_);
    commandList->IASetIndexBuffer(&ibv_);

    // 描画実行
    commandList->DrawIndexedInstanced(indexCount_, 1, 0, 0, 0);
}

void PbdCloth::SetTexture(const std::string& filePath) {
    textureFilePath_ = filePath;
    TextureManager::GetInstance()->LoadTexture(filePath);
    textureIndex_ = TextureManager::GetInstance()->GetTextureIndexByFilePath(filePath);
}

void PbdCloth::SetColor(const Vector4& color) {
    if (materialData_) {
        materialData_->color = color;
    }
}

void PbdCloth::SetEnableLighting(bool enable) {
    if (materialData_) {
        materialData_->enableLighting = enable ? 1 : 0;
    }
}

} // namespace F9Engine
