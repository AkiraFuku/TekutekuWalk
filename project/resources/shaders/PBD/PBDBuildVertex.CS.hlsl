#include "PBDCommon.hlsli"

StructuredBuffer<PbdPointGPU>    gPoints   : register(t0);
RWStructuredBuffer<PbdVertexGPU> gVertices : register(u0);

[numthreads(64, 1, 1)]
void main(uint3 dtid : SV_DispatchThreadID) {
    uint idx = dtid.x;
    if (idx >= pointCount || width < 2 || height < 2) {
        return;
    }

    uint i = idx / height;
    uint j = idx % height;

    float3 pos = gPoints[idx].position;

    float3 right = (i < width - 1)
        ? (gPoints[(i + 1) * height + j].position - pos)
        : (pos - gPoints[(i - 1) * height + j].position);

    float3 down = (j < height - 1)
        ? (gPoints[i * height + (j + 1)].position - pos)
        : (pos - gPoints[i * height + (j - 1)].position);

    float3 normal = cross(right, down);
    float len = length(normal);
    normal = (len > 0.0001f) ? (normal / len) : float3(0.0f, 0.0f, 1.0f);

    PbdVertexGPU v;
    v.position = float4(pos, 1.0f);
    v.texCoord = float2(float(i) / float(width - 1), float(j) / float(height - 1));
    v.normal   = normal;

    gVertices[idx] = v;
}
