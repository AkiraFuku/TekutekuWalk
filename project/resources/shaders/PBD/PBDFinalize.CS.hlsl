#include "PBDCommon.hlsli"

RWStructuredBuffer<PbdPointGPU> gPoints : register(u0);

[numthreads(64, 1, 1)]
void main(uint3 dtid : SV_DispatchThreadID) {
    uint idx = dtid.x;
    if (idx >= pointCount) {
        return;
    }

    PbdPointGPU p = gPoints[idx];
    if (p.isFixed == 0) {
        p.position = p.estPosition;
        float safeDt = max(dt, 0.0001f);
        p.velocity = (p.position - p.oldPosition) / safeDt;
        p.velocity *= saturate(1.0f - kDamping);
    } else {
        p.velocity = float3(0.0f, 0.0f, 0.0f);
        p.estPosition = p.position;
    }

    gPoints[idx] = p;
}
