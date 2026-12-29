#include "PBDCommon.hlsli"

cbuffer PbdBatchParams : register(b1) {
    uint batchOffset;
    uint batchCount;
    uint2 batchPad;
};

StructuredBuffer<PbdConstraintGPU> gConstraints : register(t0);
RWStructuredBuffer<PbdPointGPU>    gPoints      : register(u0);

[numthreads(64, 1, 1)]
void main(uint3 dtid : SV_DispatchThreadID) {
    if (dtid.x >= batchCount) {
        return;
    }

    PbdConstraintGPU c = gConstraints[batchOffset + dtid.x];
    PbdPointGPU p1 = gPoints[c.idxA];
    PbdPointGPU p2 = gPoints[c.idxB];

    float w1 = (p1.isFixed != 0) ? 0.0f : p1.invMass;
    float w2 = (p2.isFixed != 0) ? 0.0f : p2.invMass;
    float wsum = w1 + w2;
    if (wsum <= 0.0f) {
        return;
    }

    float3 delta = p2.estPosition - p1.estPosition;
    float dist = length(delta);
    if (dist <= 0.0001f) {
        return;
    }

    float3 correction = ((c.restLength - dist) / dist) * delta * c.stiffness;

    if (p1.isFixed == 0) {
        p1.estPosition -= (w1 / wsum) * correction;
        gPoints[c.idxA] = p1;
    }
    if (p2.isFixed == 0) {
        p2.estPosition += (w2 / wsum) * correction;
        gPoints[c.idxB] = p2;
    }
}
