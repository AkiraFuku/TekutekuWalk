#include "PBDCommon.hlsli"

StructuredBuffer<PbdSphereColliderGPU> gColliders : register(t0);
RWStructuredBuffer<PbdPointGPU>        gPoints    : register(u0);

[numthreads(64, 1, 1)]
void main(uint3 dtid : SV_DispatchThreadID) {
    uint idx = dtid.x;
    if (idx >= pointCount) {
        return;
    }

    PbdPointGPU p = gPoints[idx];
    if (p.isFixed != 0) {
        return;
    }

    for (uint ci = 0; ci < colliderCount; ++ci) {
        PbdSphereColliderGPU col = gColliders[ci];
        if (col.radius <= 0.0f) {
            continue;
        }

        float3 diff = p.estPosition - col.center;
        float distSq = dot(diff, diff);
        float rSq = col.radius * col.radius;
        if (distSq < rSq) {
            float dist = sqrt(distSq);
            float3 normal = (dist > 0.0001f) ? (diff / dist) : float3(0.0f, 1.0f, 0.0f);
            p.estPosition = col.center + normal * col.radius;
            if (isLastIter != 0) {
                p.estPosition += col.velocity * (dt * 0.35f);
            }
        }
    }

    gPoints[idx] = p;
}
