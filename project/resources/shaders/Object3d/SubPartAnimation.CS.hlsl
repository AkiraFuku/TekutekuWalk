struct VertexData {
    float4 position;
    float2 texCoord;
    float3 normal;
};

struct SubPartGPU {
    float4 pivotAndActive; // xyz: pivot, w: isActive (> 0.5)
    float4 scale;          // xyz: scale
    float4 rotate;         // xyz: euler angles (radians)
    float4 translate;      // xyz: translate
};

cbuffer SubPartParams : register(b0) {
    uint vertexCount;
    uint partCount;
    uint2 pad;
    SubPartGPU parts[16];
};

StructuredBuffer<VertexData> gSourceVertices : register(t0);
StructuredBuffer<uint>       gVertexPartIds  : register(t1);
RWStructuredBuffer<VertexData> gOutVertices  : register(u0);

// 既存CPU実装 (Rx * (Ry * Rz), 行ベクトル規約 v * M) と完全一致する回転行列
float3x3 MakeRotationMatrixXYZ(float3 r) {
    float sx = sin(r.x);
    float cx = cos(r.x);
    float sy = sin(r.y);
    float cy = cos(r.y);
    float sz = sin(r.z);
    float cz = cos(r.z);

    float3x3 rx = float3x3(
        1.0f, 0.0f, 0.0f,
        0.0f, cx,   sx,
        0.0f, -sx,  cx
    );
    float3x3 ry = float3x3(
        cy,   0.0f, -sy,
        0.0f, 1.0f, 0.0f,
        sy,   0.0f, cy
    );
    float3x3 rz = float3x3(
        cz,   sz,   0.0f,
        -sz,  cz,   0.0f,
        0.0f, 0.0f, 1.0f
    );

    return mul(rx, mul(ry, rz));
}

[numthreads(64, 1, 1)]
void main(uint3 dtid : SV_DispatchThreadID) {
    uint vid = dtid.x;
    if (vid >= vertexCount) {
        return;
    }

    VertexData src = gSourceVertices[vid];
    uint partId = gVertexPartIds[vid];

    if (partId == 0 || partId > partCount) {
        gOutVertices[vid] = src;
        return;
    }

    SubPartGPU p = parts[partId - 1];
    if (p.pivotAndActive.w < 0.5f) {
        gOutVertices[vid] = src;
        return;
    }

    float3 pivot = p.pivotAndActive.xyz;
    float3 localPos = (src.position.xyz - pivot) * p.scale.xyz;
    float3x3 rotMat = MakeRotationMatrixXYZ(p.rotate.xyz);
    float3 rotatedPos = mul(localPos, rotMat);

    VertexData dst;
    dst.position = float4(pivot + rotatedPos + p.translate.xyz, src.position.w);
    dst.texCoord = src.texCoord;

    float3 rotatedNorm = mul(src.normal, rotMat);
    float nLen = length(rotatedNorm);
    dst.normal = (nLen > 1e-5f) ? (rotatedNorm / nLen) : src.normal;

    gOutVertices[vid] = dst;
}
