#pragma once

#include <d3d12.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <memory>

#include "Vector4.h"
#include "Vector3.h"
#include "Vector2.h"
#include "RenderTypes.h"
#include "PbdSolver.h"
#include "Camera.h"

namespace F9Engine {


class PbdCloth {
public:
    struct VertexData {
        Vector4 position; // 頂点座標 (w=1.0f)
        Vector2 texcoord; // UV座標
        Vector3 normal;   // 法線
    };

    PbdCloth() = default;
    ~PbdCloth() = default;

    /// <summary>
    /// 初期化
    /// </summary>
    void Initialize(const Vector3& startPos, const Vector3& endPos, int width, int height,
                    float k = 0.1f, float dt = 1.0f / 60.0f, float kDamping = 0.05f,
                    const Vector3& gravity = { 0.0f, -9.8f, 0.0f });

    /// <summary>
    /// 毎フレーム更新（物理計算 + 頂点/法線バッファ更新）
    /// </summary>
    void Update();

    /// <summary>
    /// 描画
    /// </summary>
    void Draw();

    // --- セッター ---
    void SetTexture(const std::string& filePath);
    void SetColor(const Vector4& color);
    void SetEnableLighting(bool enable);
    void SetCamera(Camera* camera) { camera_ = camera; }
    void SetVisible(bool visible) { isVisible_ = visible; }
    bool IsVisible() const { return isVisible_; }

    // トランスフォーム制御
    void SetTranslate(const Vector3& translate) { translate_ = translate; }
    void SetRotate(const Vector3& rotate) { rotate_ = rotate; }
    void SetScale(const Vector3& scale) { scale_ = scale; }
    const Vector3& GetTranslate() const { return translate_; }
    const Vector3& GetRotate() const { return rotate_; }
    const Vector3& GetScale() const { return scale_; }

    /// 物理パラメータのセッター
    /// <summary>
    /// スタート地点
    /// </summary>
    void SetStartPos(const Vector3& pos) { startPos_ = pos; solver_.SetStartPos(pos); }
    void SetEndPos(const Vector3& pos) { endPos_ = pos; solver_.SetEndPos(pos); }
    /// <summary>
    /// 幅・高さ (格子数)
    /// </summary>
    void SetK(float k) { solver_.SetK(k); }
    void SetDt(float dt) { dt_ = dt; solver_.SetDt(dt); }
    void SetMass(float mass) { solver_.SetMass(mass); pointUploadDirty_ = true; }
    void SetGravity(const Vector3& g) { gravity_ = g; solver_.SetGravity(g); }
    void SetFixed(int x, int y, bool isFixed) { solver_.SetFixed(x, y, isFixed); pointUploadDirty_ = true; }
    void PinTopEdge(bool isFixed) { solver_.PinTopEdge(isFixed); pointUploadDirty_ = true; }
    void SetWind(const Vector3& baseWind, float turbulence = 0.5f) {
        baseWind_ = baseWind;
        windTurbulence_ = turbulence;
        solver_.SetWind(baseWind, turbulence);
    }
    void AddSphereCollider(const Sphere& sphere, const Vector3& velocity = { 0.0f, 0.0f, 0.0f }) {
        solver_.AddSphereCollider(sphere, velocity);
        if (gpuColliders_.size() < kMaxSphereColliders) {
            GpuSphereCollider col{};
            col.center = sphere.center;
            col.radius = sphere.radius;
            col.velocity = velocity;
            col.pad = 0.0f;
            gpuColliders_.push_back(col);
        }
    }
    void ClearSphereColliders() {
        solver_.ClearSphereColliders();
        gpuColliders_.clear();
    }

    // --- ゲッター ---
    PbdSolver& GetSolver() { return solver_; }
    const PbdSolver& GetSolver() const { return solver_; }

private:
    static constexpr uint32_t kMaxSphereColliders = 16;
    static constexpr uint32_t kMaxColorBatches = 8;

    struct GpuPoint {
        Vector3  position;
        float    invMass;
        Vector3  estPosition;
        uint32_t isFixed;
        Vector3  oldPosition;
        float    pad0;
        Vector3  velocity;
        float    pad1;
    };

    struct GpuConstraint {
        uint32_t idxA;
        uint32_t idxB;
        float    restLength;
        float    stiffness;
    };

    struct GpuSphereCollider {
        Vector3 center;
        float   radius;
        Vector3 velocity;
        float   pad;
    };

    struct GpuSimParams {
        uint32_t width;
        uint32_t height;
        uint32_t pointCount;
        uint32_t colliderCount;

        Vector3  gravity;
        float    dt;

        Vector3  baseWind;
        float    windTurbulence;

        float    windTime;
        float    kDamping;
        uint32_t hasWind;
        uint32_t isLastIter;

        Vector3  startPos;
        uint32_t padA;

        Vector3  endPos;
        uint32_t padB;
    };

    struct GpuBatchParams {
        uint32_t offset;
        uint32_t count;
        uint32_t pad[2];
    };

    struct ColorBatch {
        uint32_t offset = 0;
        uint32_t count = 0;
    };

    void CreateBuffers();
    void CreateConstantBuffers();
    void CreateGpuSimulationBuffers();
    void SyncGpuParameters();
    void DispatchGpuSimulation(ID3D12GraphicsCommandList* commandList);
    void TransitionResource(ID3D12GraphicsCommandList* commandList,
                            ID3D12Resource* resource,
                            D3D12_RESOURCE_STATES& currentState,
                            D3D12_RESOURCE_STATES nextState);

    PbdSolver solver_;

    Camera* camera_ = nullptr;

    Vector3 translate_ = { 0.0f, 0.0f, 0.0f };
    Vector3 rotate_    = { 0.0f, 0.0f, 0.0f };
    Vector3 scale_     = { 1.0f, 1.0f, 1.0f };

    // 頂点バッファ (GPU Compute Shader から直接書き込む DEFAULT + UAV バッファ)
    Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource_;
    D3D12_RESOURCE_STATES vertexBufferState_ = D3D12_RESOURCE_STATE_COMMON;
    D3D12_VERTEX_BUFFER_VIEW vbv_{};
    UINT vertexCount_ = 0;

    // インデックスバッファ (静的・UPLOAD)
    Microsoft::WRL::ComPtr<ID3D12Resource> indexResource_;
    D3D12_INDEX_BUFFER_VIEW ibv_{};
    UINT indexCount_ = 0;

    // GPU シミュレーション用バッファ
    Microsoft::WRL::ComPtr<ID3D12Resource> pointResource_;       // DEFAULT + UAV
    D3D12_RESOURCE_STATES pointBufferState_ = D3D12_RESOURCE_STATE_COMMON;
    Microsoft::WRL::ComPtr<ID3D12Resource> pointUploadResource_; // UPLOAD (初期/固定点同期用)
    GpuPoint* pointUploadData_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> constraintResource_;  // UPLOAD (SRV)
    Microsoft::WRL::ComPtr<ID3D12Resource> colliderResource_;    // UPLOAD (SRV)
    GpuSphereCollider* colliderData_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> simParamsResource_;   // UPLOAD (2スロット x 256B CBV)
    uint8_t* simParamsData_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> batchParamsResource_; // UPLOAD (8スロット x 256B CBV)
    uint8_t* batchParamsData_ = nullptr;

    std::vector<ColorBatch> colorBatches_;
    std::vector<GpuSphereCollider> gpuColliders_;

    // GPU シミュレーション用パラメータキャッシュ
    Vector3 startPos_       = { 0.0f, 0.0f, 0.0f };
    Vector3 endPos_         = { 0.0f, 0.0f, 0.0f };
    Vector3 gravity_        = { 0.0f, -9.8f, 0.0f };
    Vector3 baseWind_       = { 0.0f, 0.0f, 0.0f };
    float   windTurbulence_ = 0.5f;
    float   windTime_       = 0.0f;
    float   dt_             = 1.0f / 60.0f;
    float   kDamping_       = 0.05f;
    int     solverIterations_ = 5;
    int     pendingSteps_   = 0;
    bool    pointUploadDirty_ = true;
    bool    gpuVerticesReady_ = false;

    // 描画用定数バッファ
    Microsoft::WRL::ComPtr<ID3D12Resource> transformResource_; // slot 0: WVP
    Microsoft::WRL::ComPtr<ID3D12Resource> materialResource_;  // slot 1: Material
    Microsoft::WRL::ComPtr<ID3D12Resource> cameraResource_;    // slot 3: Camera

    TransformationMatrix* transformData_ = nullptr;
    MaterialCB*           materialData_  = nullptr;
    CameraForGPU*         cameraData_    = nullptr;

    // テクスチャ
    std::string textureFilePath_ = "resources/textures/common/white.png";
    uint32_t textureIndex_ = 0;
    bool isVisible_ = true;
};

} // namespace F9Engine
