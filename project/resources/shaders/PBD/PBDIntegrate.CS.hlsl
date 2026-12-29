#include "PBDCommon.hlsli"

RWStructuredBuffer<PbdPointGPU> gPoints : register(u0);

[numthreads(64, 1, 1)]
void main(uint3 dtid : SV_DispatchThreadID) {
    uint idx = dtid.x;
    if (idx >= pointCount) {
        return;
    }

    PbdPointGPU p = gPoints[idx];
    p.oldPosition = p.position;

    if (p.isFixed == 0) {
        float3 force = gravity;
        if (hasWind != 0) {
            uint i = idx / height;
            uint j = idx % height;
            float wave = sin(windTime * 2.5f + float(i) * 0.45f + float(j) * 0.3f);
            force += baseWind * (1.0f + wave * windTurbulence);
        }
        p.velocity += force * dt;
        p.estPosition = p.position + p.velocity * dt;
    } else {
        p.velocity = float3(0.0f, 0.0f, 0.0f);
        p.estPosition = p.position;
    }

    gPoints[idx] = p;
}
