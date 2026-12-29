#ifndef PBD_COMMON_HLSLI
#define PBD_COMMON_HLSLI

struct PbdPointGPU {
    float3 position;
    float  invMass;      // 固定点は 0.0f、通常点は 1.0f / mass
    float3 estPosition;
    uint   isFixed;
    float3 oldPosition;
    float  pad0;
    float3 velocity;
    float  pad1;
};

struct PbdConstraintGPU {
    uint  idxA;
    uint  idxB;
    float restLength;
    float stiffness;     // 距離制約は 1.0f、曲げ制約は 0.5f 等
};

struct PbdSphereColliderGPU {
    float3 center;
    float  radius;
    float3 velocity;
    float  pad;
};

struct PbdVertexGPU {
    float4 position;
    float2 texCoord;
    float3 normal;
};

cbuffer PbdSimParams : register(b0) {
    uint   width;
    uint   height;
    uint   pointCount;
    uint   colliderCount;

    float3 gravity;
    float  dt;

    float3 baseWind;
    float  windTurbulence;

    float  windTime;
    float  kDamping;
    uint   hasWind;
    uint   isLastIter;

    float3 startPos;
    uint   padA;

    float3 endPos;
    uint   padB;
};

#endif // PBD_COMMON_HLSLI
