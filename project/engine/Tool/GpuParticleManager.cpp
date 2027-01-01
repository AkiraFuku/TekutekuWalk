#include "GpuParticleManager.h"
#include "JsonManager.h"
#include "SrvManager.h"
#include "TextureManager.h"
#include <numbers>
#include <cmath>
#include <cstring>
#include <algorithm>

namespace F9Engine {


namespace {
size_t Align256(size_t size) {
    return (size + 255) & ~size_t(255);
}

Vector3 RotateXY(const Vector3& v, float pitch, float yaw) {
    float cx = std::cos(pitch);
    float sx = std::sin(pitch);
    Vector3 rx{
        v.x,
        v.y * cx - v.z * sx,
        v.y * sx + v.z * cx
    };

    float cy = std::cos(yaw);
    float sy = std::sin(yaw);
    return {
        rx.x * cy + rx.z * sy,
        rx.y,
        -rx.x * sy + rx.z * cy
    };
}

void RotateRangeXY(Vector3& minVal, Vector3& maxVal, float pitch, float yaw) {
    // 回転後の軸平行バウンディングボックスを求めて min <= max を保証する
    const Vector3 corners[8] = {
        { minVal.x, minVal.y, minVal.z },
        { maxVal.x, minVal.y, minVal.z },
        { minVal.x, maxVal.y, minVal.z },
        { maxVal.x, maxVal.y, minVal.z },
        { minVal.x, minVal.y, maxVal.z },
        { maxVal.x, minVal.y, maxVal.z },
        { minVal.x, maxVal.y, maxVal.z },
        { maxVal.x, maxVal.y, maxVal.z },
    };
    Vector3 r0 = RotateXY(corners[0], pitch, yaw);
    Vector3 outMin = r0;
    Vector3 outMax = r0;
    for (int i = 1; i < 8; ++i) {
        Vector3 r = RotateXY(corners[i], pitch, yaw);
        outMin.x = (std::min)(outMin.x, r.x);
        outMin.y = (std::min)(outMin.y, r.y);
        outMin.z = (std::min)(outMin.z, r.z);
        outMax.x = (std::max)(outMax.x, r.x);
        outMax.y = (std::max)(outMax.y, r.y);
        outMax.z = (std::max)(outMax.z, r.z);
    }
    minVal = outMin;
    maxVal = outMax;
}

void ReleaseGroupGpuResources(GpuParticleManager::GpuParticleGroup& group) {
    if (group.perViewResource) {
        group.perViewResource->Unmap(0, nullptr);
        group.perViewData = nullptr;
        group.perViewResource.Reset();
    }
    for (uint32_t i = 0; i < GpuParticleManager::kMaxEmitRequestsPerFrame; ++i) {
        if (group.emitRequestResources[i]) {
            group.emitRequestResources[i]->Unmap(0, nullptr);
            group.emitRequestData[i] = nullptr;
            group.emitRequestResources[i].Reset();
        }
    }
    group.particleResource.Reset();
    group.freeListIndexResource.Reset();
    group.freeListResource.Reset();
}
} // namespace

void GpuParticleManager::Initialize() {
    RegisterPsos();
    CreateSharedResources();
    CreatePrimitiveBuffers();
    totalTime_ = 0.0f;
    frameDeltaAccum_ = 0.0f;
}

void GpuParticleManager::Finalize() {
    for (auto& [name, group] : groups_) {
        if (group) {
            ReleaseGroupGpuResources(*group);
        }
    }
    groups_.clear();
    groupOrder_.clear();
    effectSets_.clear();
    effectSetActive_.clear();

    if (perFrameResource_) {
        perFrameResource_->Unmap(0, nullptr);
        perFrameData_ = nullptr;
        perFrameResource_.Reset();
    }
    primitiveResources_.clear();

    Singleton<GpuParticleManager>::Finalize();
}

void GpuParticleManager::RegisterPsos() {
    auto psoManager = PSOManager::GetInstance();
    auto device = DXCommon::GetInstance()->GetDevice().Get();

    // 1. InitializeParticle.CS
    {
        PsoConfig config{};
        config.shaderPaths.push_back({ ShaderType::CS, L"resources/shaders/GpuParticle/InitializeParticle.CS.hlsl", "main", L"cs_6_0" });
        config.rootSignatureGenerator = [device]() {
            return RootSignatureBuilder()
                .SetFlags(D3D12_ROOT_SIGNATURE_FLAG_NONE)
                .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 0, D3D12_SHADER_VISIBILITY_ALL) // u0: gParticles
                .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 1, D3D12_SHADER_VISIBILITY_ALL) // u1: gFreeListIndex
                .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 2, D3D12_SHADER_VISIBILITY_ALL) // u2: gFreeList
                .Build(device);
        };
        psoManager->RegisterPsoGenerator("GpuParticleInitializeCS", config);
    }

    // 2. EmitParticle.CS
    {
        PsoConfig config{};
        config.shaderPaths.push_back({ ShaderType::CS, L"resources/shaders/GpuParticle/EmitParticle.CS.hlsl", "main", L"cs_6_0" });
        config.rootSignatureGenerator = [device]() {
            return RootSignatureBuilder()
                .SetFlags(D3D12_ROOT_SIGNATURE_FLAG_NONE)
                .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 0, D3D12_SHADER_VISIBILITY_ALL) // u0: gParticles
                .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 1, D3D12_SHADER_VISIBILITY_ALL) // u1: gFreeListIndex
                .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 2, D3D12_SHADER_VISIBILITY_ALL) // u2: gFreeList
                .AddCBV(0, D3D12_SHADER_VISIBILITY_ALL)                                               // b0: gEmitter
                .AddCBV(1, D3D12_SHADER_VISIBILITY_ALL)                                               // b1: gPerFrame
                .Build(device);
        };
        psoManager->RegisterPsoGenerator("GpuParticleEmitCS", config);
    }

    // 3. UpdateParticle.CS
    {
        PsoConfig config{};
        config.shaderPaths.push_back({ ShaderType::CS, L"resources/shaders/GpuParticle/UpdateParticle.CS.hlsl", "main", L"cs_6_0" });
        config.rootSignatureGenerator = [device]() {
            return RootSignatureBuilder()
                .SetFlags(D3D12_ROOT_SIGNATURE_FLAG_NONE)
                .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 0, D3D12_SHADER_VISIBILITY_ALL) // u0: gParticles
                .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 1, D3D12_SHADER_VISIBILITY_ALL) // u1: gFreeListIndex
                .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 2, D3D12_SHADER_VISIBILITY_ALL) // u2: gFreeList
                .AddCBV(0, D3D12_SHADER_VISIBILITY_ALL)                                               // b0: gPerFrame
                .Build(device);
        };
        psoManager->RegisterPsoGenerator("GpuParticleUpdateCS", config);
    }

    // 4. Graphics PSO (GpuParticle / GpuParticleWrap)
    auto registerGraphicsPso = [psoManager, device](const std::string& psoName, D3D12_TEXTURE_ADDRESS_MODE addressMode) {
        PsoConfig config{};
        config.shaderPaths.push_back({ ShaderType::VS, L"resources/shaders/GpuParticle/GpuParticle.VS.hlsl", "main", L"vs_6_0" });
        config.shaderPaths.push_back({ ShaderType::PS, L"resources/shaders/GpuParticle/GpuParticle.PS.hlsl", "main", L"ps_6_0" });
        config.rootSignatureGenerator = [device, psoManager, addressMode]() {
            auto sampler = psoManager->StaticSamplers();
            sampler.AddressU = addressMode;
            sampler.AddressV = addressMode;
            return RootSignatureBuilder()
                .AddCBV(0, D3D12_SHADER_VISIBILITY_VERTEX)                                                  // b0: gPerView
                .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, D3D12_SHADER_VISIBILITY_VERTEX) // t0 (VS): gParticles
                .AddDescriptorTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, D3D12_SHADER_VISIBILITY_PIXEL)  // t0 (PS): gTexture
                .AddStaticSampler(sampler)
                .Build(device);
        };
        config.inputLayoutGenerator = []() {
            InputLayout layout{};
            layout.inputElement = {
                { "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
                { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
                { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            };
            layout.inputLayout.pInputElementDescs = layout.inputElement.data();
            layout.inputLayout.NumElements = static_cast<UINT>(layout.inputElement.size());
            return layout;
        };
        config.depthEnable = true;
        config.depthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
        config.cullMode = D3D12_CULL_MODE_NONE;
        psoManager->RegisterPsoGenerator(psoName, config);
    };

    registerGraphicsPso("GpuParticle", D3D12_TEXTURE_ADDRESS_MODE_CLAMP);
    registerGraphicsPso("GpuParticleWrap", D3D12_TEXTURE_ADDRESS_MODE_WRAP);
}

void GpuParticleManager::CreateSharedResources() {
    auto dxCommon = DXCommon::GetInstance();
    perFrameResource_ = dxCommon->CreateBufferResource(Align256(sizeof(PerFrame)));
    perFrameResource_->Map(0, nullptr, reinterpret_cast<void**>(&perFrameData_));
    perFrameData_->time = 0.0f;
    perFrameData_->deltaTime = DXCommon::kDeltaTime;
}

void GpuParticleManager::CreatePrimitiveBuffers() {
    CreatePrimitiveBuffer(EffectType::Plane);
    CreatePrimitiveBuffer(EffectType::Ring);
    CreatePrimitiveBuffer(EffectType::Cylinder);
}

void GpuParticleManager::CreatePrimitiveBuffer(EffectType type) {
    std::vector<VertexData> vertices;
    switch (type) {
    case EffectType::Plane:
        vertices = PrimitiveVertexPlane();
        break;
    case EffectType::Ring:
        vertices = PrimitiveVertexRing();
        break;
    case EffectType::Cylinder:
        vertices = PrimitiveVertexCylinder();
        break;
    }

    PrimitiveResource prim{};
    prim.vertexCount = static_cast<uint32_t>(vertices.size());
    size_t sizeVB = sizeof(VertexData) * vertices.size();
    prim.resource = DXCommon::GetInstance()->CreateBufferResource(sizeVB);
    prim.vbv.BufferLocation = prim.resource->GetGPUVirtualAddress();
    prim.vbv.SizeInBytes = static_cast<UINT>(sizeVB);
    prim.vbv.StrideInBytes = sizeof(VertexData);

    void* mapped = nullptr;
    prim.resource->Map(0, nullptr, &mapped);
    std::memcpy(mapped, vertices.data(), sizeVB);
    prim.resource->Unmap(0, nullptr);

    primitiveResources_[type] = std::move(prim);
}

std::vector<GpuParticleManager::VertexData> GpuParticleManager::PrimitiveVertexPlane() {
    return {
        {{-1.0f,  1.0f, 0.0f, 1.0f}, {0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
        {{ 1.0f,  1.0f, 0.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
        {{-1.0f, -1.0f, 0.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}},
        {{ 1.0f,  1.0f, 0.0f, 1.0f}, {1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
        {{ 1.0f, -1.0f, 0.0f, 1.0f}, {1.0f, 1.0f}, {0.0f, 0.0f, 1.0f}},
        {{-1.0f, -1.0f, 0.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}},
    };
}

std::vector<GpuParticleManager::VertexData> GpuParticleManager::PrimitiveVertexRing() {
    const uint32_t kRingDivide = 32;
    const float kOuterRadius = 1.0f;
    const float kInnerRadius = 0.2f;
    const float radianPerDivide = 2.0f * std::numbers::pi_v<float> / float(kRingDivide);
    std::vector<VertexData> vertices;
    vertices.reserve(kRingDivide * 6);
    for (uint32_t i = 0; i < kRingDivide; ++i) {
        float s = std::sin(i * radianPerDivide);
        float c = std::cos(i * radianPerDivide);
        float sNext = std::sin((i + 1) * radianPerDivide);
        float cNext = std::cos((i + 1) * radianPerDivide);
        float u = float(i) / float(kRingDivide);
        float uNext = float(i + 1) / float(kRingDivide);

        VertexData p1 = { {c * kInnerRadius, s * kInnerRadius, 0.0f, 1.0f}, {u, 1.0f}, {0.0f, 0.0f, 1.0f} };
        VertexData p2 = { {c * kOuterRadius, s * kOuterRadius, 0.0f, 1.0f}, {u, 0.0f}, {0.0f, 0.0f, 1.0f} };
        VertexData p3 = { {cNext * kInnerRadius, sNext * kInnerRadius, 0.0f, 1.0f}, {uNext, 1.0f}, {0.0f, 0.0f, 1.0f} };
        VertexData p4 = { {cNext * kOuterRadius, sNext * kOuterRadius, 0.0f, 1.0f}, {uNext, 0.0f}, {0.0f, 0.0f, 1.0f} };

        vertices.push_back(p1);
        vertices.push_back(p2);
        vertices.push_back(p3);
        vertices.push_back(p2);
        vertices.push_back(p4);
        vertices.push_back(p3);
    }
    return vertices;
}

std::vector<GpuParticleManager::VertexData> GpuParticleManager::PrimitiveVertexCylinder() {
    const uint32_t kDivide = 32;
    const float kTopRadius = 0.5f;
    const float kBottomRadius = 0.5f;
    const float kHeight = 1.0f;
    const float radianPerDivide = 2.0f * std::numbers::pi_v<float> / float(kDivide);
    std::vector<VertexData> vertices;
    vertices.reserve(kDivide * 6);
    for (uint32_t i = 0; i < kDivide; ++i) {
        float s = std::sin(i * radianPerDivide);
        float c = std::cos(i * radianPerDivide);
        float sNext = std::sin((i + 1) * radianPerDivide);
        float cNext = std::cos((i + 1) * radianPerDivide);
        float u = float(i) / float(kDivide);
        float uNext = float(i + 1) / float(kDivide);

        VertexData p1 = { {-s * kTopRadius, kHeight, c * kTopRadius, 1.0f}, {u, 0.0f}, {-s, 0.0f, c} };
        VertexData p2 = { {-sNext * kTopRadius, kHeight, cNext * kTopRadius, 1.0f}, {uNext, 0.0f}, {-sNext, 0.0f, cNext} };
        VertexData p3 = { {-s * kBottomRadius, 0.0f, c * kBottomRadius, 1.0f}, {u, 1.0f}, {-s, 0.0f, c} };
        VertexData p4 = { {-sNext * kBottomRadius, 0.0f, cNext * kBottomRadius, 1.0f}, {uNext, 1.0f}, {-sNext, 0.0f, cNext} };

        vertices.push_back(p1);
        vertices.push_back(p2);
        vertices.push_back(p3);
        vertices.push_back(p2);
        vertices.push_back(p4);
        vertices.push_back(p3);
    }
    return vertices;
}

void GpuParticleManager::InitGroupResources(GpuParticleGroup& group) {
    auto dxCommon = DXCommon::GetInstance();
    auto srvManager = SrvManager::GetInstance();

    group.particleResource = dxCommon->CreateUAVBufferResource(sizeof(ParticleCS) * kMaxParticles);
    group.particleUavIndex = srvManager->AllocateSRV();
    srvManager->CreateUAVForStructuredBuffer(group.particleUavIndex, group.particleResource.Get(), kMaxParticles, sizeof(ParticleCS));
    group.particleSrvIndex = srvManager->AllocateSRV();
    srvManager->CreateSRVForStructuredBuffer(group.particleSrvIndex, group.particleResource.Get(), kMaxParticles, sizeof(ParticleCS));

    group.freeListIndexResource = dxCommon->CreateUAVBufferResource(sizeof(int32_t));
    group.freeListIndexUavIndex = srvManager->AllocateSRV();
    srvManager->CreateUAVForStructuredBuffer(group.freeListIndexUavIndex, group.freeListIndexResource.Get(), 1, sizeof(int32_t));

    group.freeListResource = dxCommon->CreateUAVBufferResource(sizeof(uint32_t) * kMaxParticles);
    group.freeListUavIndex = srvManager->AllocateSRV();
    srvManager->CreateUAVForStructuredBuffer(group.freeListUavIndex, group.freeListResource.Get(), kMaxParticles, sizeof(uint32_t));

    group.perViewResource = dxCommon->CreateBufferResource(Align256(sizeof(PerView)));
    group.perViewResource->Map(0, nullptr, reinterpret_cast<void**>(&group.perViewData));
    *group.perViewData = {};
    group.perViewData->viewProjection = Makeidentity4x4();
    group.perViewData->billboardMatrix = Makeidentity4x4();
    group.perViewData->useBillboard = group.useBillboard ? 1u : 0u;
    group.perViewData->useVelocityStretch = group.useVelocityStretch ? 1u : 0u;
    group.perViewData->flipUvY = group.config.flipUvY ? 1u : 0u;
    group.perViewData->uvTwist = group.config.uvTwist;

    for (uint32_t i = 0; i < kMaxEmitRequestsPerFrame; ++i) {
        group.emitRequestResources[i] = dxCommon->CreateBufferResource(Align256(sizeof(EmitterConfigGPU)));
        group.emitRequestResources[i]->Map(0, nullptr, reinterpret_cast<void**>(&group.emitRequestData[i]));
        *group.emitRequestData[i] = {};
    }
}

void GpuParticleManager::CreateParticleGroup(
    const std::string& groupName,
    const std::string& textureFilepath,
    const EmitterConfig& config,
    bool useBillboard,
    bool useVelocityStretch,
    BlendMode blendMode,
    EffectType effectType
) {
    TextureManager::GetInstance()->LoadTexture(textureFilepath);
    uint32_t texSrv = TextureManager::GetInstance()->GetTextureIndexByFilePath(textureFilepath);

    auto it = groups_.find(groupName);
    if (it != groups_.end() && it->second) {
        it->second->effectType = effectType;
        it->second->config = config;
        it->second->useBillboard = useBillboard;
        it->second->useVelocityStretch = useVelocityStretch;
        it->second->blendMode = blendMode;
        it->second->textureSrvIndex = texSrv;
        return;
    }

    auto group = std::make_unique<GpuParticleGroup>();
    group->name = groupName;
    group->effectType = effectType;
    group->config = config;
    group->useBillboard = useBillboard;
    group->useVelocityStretch = useVelocityStretch;
    group->blendMode = blendMode;
    group->textureSrvIndex = texSrv;
    group->seedOffset = static_cast<float>(std::hash<std::string>{}(groupName) % 10000) * 0.0137f + 0.1f;
    InitGroupResources(*group);

    groups_[groupName] = std::move(group);
    groupOrder_.push_back(groupName);
}

void GpuParticleManager::AddGroupToSet(const std::string& setName, const std::string& groupName) {
    auto& list = effectSets_[setName];
    if (std::find(list.begin(), list.end(), groupName) == list.end()) {
        list.push_back(groupName);
    }
    if (!effectSetActive_.contains(setName)) {
        effectSetActive_[setName] = true;
    }
}

void GpuParticleManager::RegisterEffectGroup(
    const std::string& setName,
    const std::string& groupName,
    const std::string& textureFilepath,
    const EmitterConfig& config,
    bool useBillboard,
    bool useVelocityStretch,
    BlendMode blendMode,
    EffectType effectType
) {
    CreateParticleGroup(groupName, textureFilepath, config, useBillboard, useVelocityStretch, blendMode, effectType);
    AddGroupToSet(setName, groupName);
}

void GpuParticleManager::Emit(const std::string& setName, const Vector3& position) {
    if (!isActive_ || !IsEffectSetActive(setName)) return;
    auto it = effectSets_.find(setName);
    if (it == effectSets_.end()) return;
    for (const auto& groupName : it->second) {
        EmitGroup(groupName, position);
    }
}

void GpuParticleManager::Emit(const std::string& setName, const Vector3& position, const Vector3& direction) {
    if (!isActive_ || !IsEffectSetActive(setName)) return;
    auto it = effectSets_.find(setName);
    if (it == effectSets_.end()) return;
    for (const auto& groupName : it->second) {
        EmitGroup(groupName, position, direction);
    }
}

void GpuParticleManager::EmitGroup(const std::string& groupName, const Vector3& position) {
    if (!isActive_) return;
    auto it = groups_.find(groupName);
    if (it == groups_.end() || !it->second || !it->second->isActive) return;
    if (it->second->pendingEmits.size() >= kMaxEmitRequestsPerFrame) return;
    it->second->pendingEmits.push_back({ position, { 0.0f, 0.0f, 1.0f }, false });
}

void GpuParticleManager::EmitGroup(const std::string& groupName, const Vector3& position, const Vector3& direction) {
    if (!isActive_) return;
    auto it = groups_.find(groupName);
    if (it == groups_.end() || !it->second || !it->second->isActive) return;
    if (it->second->pendingEmits.size() >= kMaxEmitRequestsPerFrame) return;
    it->second->pendingEmits.push_back({ position, direction, true });
}

void GpuParticleManager::Emit(const Vector3& position, uint32_t count, float radius) {
    (void)count;
    (void)radius;
    Emit("EnemyDefeat", position);
}

void GpuParticleManager::SetEffectSetActive(const std::string& setName, bool active) {
    effectSetActive_[setName] = active;
    auto it = effectSets_.find(setName);
    if (it == effectSets_.end()) return;
    for (const auto& groupName : it->second) {
        SetGroupActive(groupName, active);
    }
}

bool GpuParticleManager::IsEffectSetActive(const std::string& setName) const {
    auto it = effectSetActive_.find(setName);
    return it == effectSetActive_.end() ? true : it->second;
}

void GpuParticleManager::SetGroupActive(const std::string& groupName, bool active) {
    auto it = groups_.find(groupName);
    if (it != groups_.end() && it->second) {
        it->second->isActive = active;
    }
}

void GpuParticleManager::ReleaseEffectSet(const std::string& setName) {
    auto setIt = effectSets_.find(setName);
    if (setIt == effectSets_.end()) return;

    std::vector<std::string> targets = std::move(setIt->second);
    effectSets_.erase(setIt);
    effectSetActive_.erase(setName);

    // 他セットから参照されていないグループのみ解放する
    for (const auto& groupName : targets) {
        bool referencedElsewhere = false;
        for (const auto& [otherSet, groupList] : effectSets_) {
            (void)otherSet;
            if (std::find(groupList.begin(), groupList.end(), groupName) != groupList.end()) {
                referencedElsewhere = true;
                break;
            }
        }
        if (referencedElsewhere) continue;

        auto gIt = groups_.find(groupName);
        if (gIt != groups_.end() && gIt->second) {
            ReleaseGroupGpuResources(*gIt->second);
            groups_.erase(gIt);
        }
        groupOrder_.erase(std::remove(groupOrder_.begin(), groupOrder_.end(), groupName), groupOrder_.end());
    }
}

void GpuParticleManager::ResetParticles() {
    for (auto& [name, group] : groups_) {
        if (!group) continue;
        group->isInitializedGpu = false;
        group->pendingEmits.clear();
    }
}

GpuParticleManager::EmitterConfigGPU GpuParticleManager::MakeGpuConfig(GpuParticleGroup& group, const EmitRequest& req) const {
    const auto& src = group.config;
    EmitterConfigGPU dst{};
    dst.translate = req.position;
    dst.count = src.count;
    dst.emitRangeMin = src.emitRangeMin;
    dst.emitRangeMax = src.emitRangeMax;
    dst.lifeTimeMin = src.lifeTimeMin;
    dst.lifeTimeMax = src.lifeTimeMax;
    dst.startScaleMin = src.startScaleMin;
    dst.startScaleMax = src.startScaleMax;
    dst.endScaleMin = src.endScaleMin;
    dst.endScaleMax = src.endScaleMax;
    dst.rotateMin = src.rotateMin;
    dst.rotateMax = src.rotateMax;
    dst.velocityMin = src.velocityMin;
    dst.velocityMax = src.velocityMax;
    dst.startColorMin = src.startColorMin;
    dst.startColorMax = src.startColorMax;
    dst.endColorMin = src.endColorMin;
    dst.endColorMax = src.endColorMax;
    dst.angularVelocityMin = src.angularVelocityMin;
    dst.angularVelocityMax = src.angularVelocityMax;
    dst.uvOffset = src.uvOffset;
    dst.uvScale = src.uvScale;
    dst.uvScrollSpeed = src.uvScrollSpeed;
    dst.drag = src.drag;
    dst.gravity = src.gravity;

    group.seedCounter = (group.seedCounter + 1) % 4096;
    dst.randomSeed = group.seedOffset + static_cast<float>(group.seedCounter) * 0.317f;

    if (req.useDirection) {
        float lenSq = req.direction.x * req.direction.x + req.direction.y * req.direction.y + req.direction.z * req.direction.z;
        if (lenSq > 1e-6f) {
            float invLen = 1.0f / std::sqrt(lenSq);
            Vector3 dir{ req.direction.x * invLen, req.direction.y * invLen, req.direction.z * invLen };
            float yaw = std::atan2(dir.x, dir.z);
            float pitch = -std::asin(std::clamp(dir.y, -1.0f, 1.0f));
            dst.rotateMin.x += pitch;
            dst.rotateMax.x += pitch;
            dst.rotateMin.y += yaw;
            dst.rotateMax.y += yaw;
            RotateRangeXY(dst.emitRangeMin, dst.emitRangeMax, pitch, yaw);
            RotateRangeXY(dst.velocityMin, dst.velocityMax, pitch, yaw);
        }
    }

    return dst;
}

void GpuParticleManager::Update() {
    if (!isActive_) return;

    totalTime_ += DXCommon::kDeltaTime;
    frameDeltaAccum_ += DXCommon::kDeltaTime;
    if (perFrameData_) {
        perFrameData_->time = totalTime_;
        perFrameData_->deltaTime = frameDeltaAccum_;
    }

    if (camera_) {
        Matrix4x4 backFrontMatrix = MakeRotateYMatrix(std::numbers::pi_v<float>);
        Matrix4x4 billboardMatrix = Multiply(backFrontMatrix, camera_->GetWorldMatrix());
        billboardMatrix.m[3][0] = 0.0f;
        billboardMatrix.m[3][1] = 0.0f;
        billboardMatrix.m[3][2] = 0.0f;
        Matrix4x4 viewProjection = Multiply(camera_->GetViewMatrix(), camera_->GetProjectionMatrix());

        for (const auto& name : groupOrder_) {
            auto& group = groups_[name];
            if (!group || !group->perViewData) continue;
            group->perViewData->billboardMatrix = billboardMatrix;
            group->perViewData->viewProjection = viewProjection;
            group->perViewData->useBillboard = group->useBillboard ? 1u : 0u;
            group->perViewData->useVelocityStretch = group->useVelocityStretch ? 1u : 0u;
            group->perViewData->flipUvY = group->config.flipUvY ? 1u : 0u;
            group->perViewData->uvTwist = group->config.uvTwist;
        }
    }
}

void GpuParticleManager::Draw() {
    if (!isActive_ || !camera_) return;

    auto commandList = DXCommon::GetInstance()->GetCommandList();
    auto srvManager = SrvManager::GetInstance();
    auto psoManager = PSOManager::GetInstance();

    for (const auto& name : groupOrder_) {
        auto it = groups_.find(name);
        if (it == groups_.end() || !it->second || !it->second->isActive) continue;
        auto& group = *it->second;

        // 1. リソース状態遷移 (SRV/COMMON -> UAV)
        if (group.particleResourceState != D3D12_RESOURCE_STATE_UNORDERED_ACCESS) {
            std::vector<D3D12_RESOURCE_BARRIER> preBarriers;
            D3D12_RESOURCE_BARRIER pBarrier{};
            pBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            pBarrier.Transition.pResource = group.particleResource.Get();
            pBarrier.Transition.StateBefore = group.particleResourceState;
            pBarrier.Transition.StateAfter = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
            pBarrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            preBarriers.push_back(pBarrier);

            if (!group.isFreeListBarrierInitialized) {
                ID3D12Resource* flResources[2] = { group.freeListIndexResource.Get(), group.freeListResource.Get() };
                for (int i = 0; i < 2; ++i) {
                    D3D12_RESOURCE_BARRIER flBarrier{};
                    flBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                    flBarrier.Transition.pResource = flResources[i];
                    flBarrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON;
                    flBarrier.Transition.StateAfter = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
                    flBarrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                    preBarriers.push_back(flBarrier);
                }
                group.isFreeListBarrierInitialized = true;
            }

            commandList->ResourceBarrier(static_cast<UINT>(preBarriers.size()), preBarriers.data());
            group.particleResourceState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        }

        auto insertUavBarriers = [&]() {
            D3D12_RESOURCE_BARRIER uavBarriers[3]{};
            uavBarriers[0].Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
            uavBarriers[0].UAV.pResource = group.particleResource.Get();
            uavBarriers[1].Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
            uavBarriers[1].UAV.pResource = group.freeListIndexResource.Get();
            uavBarriers[2].Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
            uavBarriers[2].UAV.pResource = group.freeListResource.Get();
            commandList->ResourceBarrier(3, uavBarriers);
        };

        // 2. InitializeParticle.CS
        if (!group.isInitializedGpu) {
            const auto& initPso = psoManager->GetPso("GpuParticleInitializeCS");
            commandList->SetComputeRootSignature(initPso.rootSignature.Get());
            commandList->SetPipelineState(initPso.pipelineState.Get());
            srvManager->SetComputeRootDescriptorTable(0, group.particleUavIndex);
            srvManager->SetComputeRootDescriptorTable(1, group.freeListIndexUavIndex);
            srvManager->SetComputeRootDescriptorTable(2, group.freeListUavIndex);
            commandList->Dispatch(1, 1, 1);
            insertUavBarriers();
            group.isInitializedGpu = true;
        }

        // 3. EmitParticle.CS
        if (!group.pendingEmits.empty()) {
            const auto& emitPso = psoManager->GetPso("GpuParticleEmitCS");
            for (size_t i = 0; i < group.pendingEmits.size(); ++i) {
                *group.emitRequestData[i] = MakeGpuConfig(group, group.pendingEmits[i]);

                commandList->SetComputeRootSignature(emitPso.rootSignature.Get());
                commandList->SetPipelineState(emitPso.pipelineState.Get());
                srvManager->SetComputeRootDescriptorTable(0, group.particleUavIndex);
                srvManager->SetComputeRootDescriptorTable(1, group.freeListIndexUavIndex);
                srvManager->SetComputeRootDescriptorTable(2, group.freeListUavIndex);
                commandList->SetComputeRootConstantBufferView(3, group.emitRequestResources[i]->GetGPUVirtualAddress());
                commandList->SetComputeRootConstantBufferView(4, perFrameResource_->GetGPUVirtualAddress());
                commandList->Dispatch(1, 1, 1);
                insertUavBarriers();
            }
            group.pendingEmits.clear();
        }

        // 4. UpdateParticle.CS
        {
            const auto& updatePso = psoManager->GetPso("GpuParticleUpdateCS");
            commandList->SetComputeRootSignature(updatePso.rootSignature.Get());
            commandList->SetPipelineState(updatePso.pipelineState.Get());
            srvManager->SetComputeRootDescriptorTable(0, group.particleUavIndex);
            srvManager->SetComputeRootDescriptorTable(1, group.freeListIndexUavIndex);
            srvManager->SetComputeRootDescriptorTable(2, group.freeListUavIndex);
            commandList->SetComputeRootConstantBufferView(3, perFrameResource_->GetGPUVirtualAddress());
            commandList->Dispatch(1, 1, 1);

            D3D12_RESOURCE_BARRIER barriers[3]{};
            barriers[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            barriers[0].Transition.pResource = group.particleResource.Get();
            barriers[0].Transition.StateBefore = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
            barriers[0].Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
            barriers[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            barriers[1].Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
            barriers[1].UAV.pResource = group.freeListIndexResource.Get();
            barriers[2].Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
            barriers[2].UAV.pResource = group.freeListResource.Get();
            commandList->ResourceBarrier(3, barriers);
            group.particleResourceState = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        }

        // 5. DrawInstanced
        {
            const auto& prim = primitiveResources_[group.effectType];
            const char* psoName = (group.effectType == EffectType::Cylinder || group.config.useUvWrap)
                ? "GpuParticleWrap"
                : "GpuParticle";
            const auto& drawPso = psoManager->GetPso(psoName, group.blendMode);
            commandList->SetGraphicsRootSignature(drawPso.rootSignature.Get());
            commandList->SetPipelineState(drawPso.pipelineState.Get());
            commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            commandList->IASetVertexBuffers(0, 1, &prim.vbv);

            commandList->SetGraphicsRootConstantBufferView(0, group.perViewResource->GetGPUVirtualAddress());
            srvManager->SetGraphicsRootDescriptorTable(1, group.particleSrvIndex);
            srvManager->SetGraphicsRootDescriptorTable(2, group.textureSrvIndex);

            commandList->DrawInstanced(prim.vertexCount, kMaxParticles, 0, 0);
        }
    }

    frameDeltaAccum_ = 0.0f;
}

bool GpuParticleManager::LoadEffectsFromJson(const std::string& filePath) {
    auto* jsonMgr = JsonManager::GetInstance();
    if (!jsonMgr->Load("GpuParticleEffects", filePath)) {
        return false;
    }
    const auto& root = jsonMgr->Get("GpuParticleEffects");
    if (!root.contains("effects") || !root["effects"].is_array()) {
        return false;
    }

    auto readVec2 = [](const JsonManager::json& j, const char* key, Vector2& out) {
        if (j.contains(key) && j[key].is_array() && j[key].size() >= 2) {
            out = { j[key][0].get<float>(), j[key][1].get<float>() };
        }
    };
    auto readVec3 = [](const JsonManager::json& j, const char* key, Vector3& out) {
        if (j.contains(key) && j[key].is_array() && j[key].size() >= 3) {
            out = { j[key][0].get<float>(), j[key][1].get<float>(), j[key][2].get<float>() };
        }
    };
    auto readVec4 = [](const JsonManager::json& j, const char* key, Vector4& out) {
        if (j.contains(key) && j[key].is_array() && j[key].size() >= 4) {
            out = { j[key][0].get<float>(), j[key][1].get<float>(), j[key][2].get<float>(), j[key][3].get<float>() };
        }
    };
    auto parseBlendMode = [](const std::string& s) {
        if (s == "Normal")   return BlendMode::Normal;
        if (s == "Subtract") return BlendMode::Subtract;
        if (s == "Multiply") return BlendMode::Multiply;
        if (s == "Screen")   return BlendMode::Screen;
        if (s == "None")     return BlendMode::None;
        return BlendMode::Add;
    };
    auto parseEffectType = [](const std::string& s) {
        if (s == "Ring")     return EffectType::Ring;
        if (s == "Cylinder") return EffectType::Cylinder;
        return EffectType::Plane;
    };

    for (const auto& item : root["effects"]) {
        if (!item.is_object()) continue;
        const std::string groupName = item.value("group", "");
        const std::string effectName = item.value("name", "");
        const std::string texturePath = item.value("texture", "");
        if (groupName.empty() || effectName.empty() || texturePath.empty()) continue;

        EmitterConfig cfg{};
        if (item.contains("config") && item["config"].is_object()) {
            const auto& c = item["config"];
            cfg.count = std::clamp(c.value("count", cfg.count), 1u, kMaxParticles);
            readVec3(c, "emitRangeMin", cfg.emitRangeMin);
            readVec3(c, "emitRangeMax", cfg.emitRangeMax);
            cfg.lifeTimeMin = (std::max)(0.01f, c.value("lifeTimeMin", cfg.lifeTimeMin));
            cfg.lifeTimeMax = (std::max)(cfg.lifeTimeMin, c.value("lifeTimeMax", cfg.lifeTimeMax));
            readVec3(c, "startScaleMin", cfg.startScaleMin);
            readVec3(c, "startScaleMax", cfg.startScaleMax);
            readVec3(c, "endScaleMin", cfg.endScaleMin);
            readVec3(c, "endScaleMax", cfg.endScaleMax);
            readVec3(c, "rotateMin", cfg.rotateMin);
            readVec3(c, "rotateMax", cfg.rotateMax);
            readVec3(c, "velocityMin", cfg.velocityMin);
            readVec3(c, "velocityMax", cfg.velocityMax);
            readVec4(c, "startColorMin", cfg.startColorMin);
            readVec4(c, "startColorMax", cfg.startColorMax);
            readVec4(c, "endColorMin", cfg.endColorMin);
            readVec4(c, "endColorMax", cfg.endColorMax);
            readVec3(c, "angularVelocityMin", cfg.angularVelocityMin);
            readVec3(c, "angularVelocityMax", cfg.angularVelocityMax);
            readVec2(c, "uvOffset", cfg.uvOffset);
            readVec2(c, "uvScale", cfg.uvScale);
            readVec2(c, "uvScrollSpeed", cfg.uvScrollSpeed);
            cfg.uvTwist = c.value("uvTwist", cfg.uvTwist);
            cfg.flipUvY = c.value("flipUvY", cfg.flipUvY);
            cfg.useUvWrap = c.value("useUvWrap", cfg.useUvWrap);
            cfg.drag = (std::max)(0.0f, c.value("drag", cfg.drag));
            cfg.gravity = c.value("gravity", cfg.gravity);
        }

        RegisterEffectGroup(
            groupName,
            effectName,
            texturePath,
            cfg,
            item.value("useBillboard", true),
            item.value("useVelocityStretch", false),
            parseBlendMode(item.value("blendMode", "Add")),
            parseEffectType(item.value("effectType", "Plane")));
    }
    return true;
}

} // namespace F9Engine
