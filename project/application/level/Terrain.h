#pragma once
#include "Vector2.h"
#include "Vector3.h"
#include "Vector4.h"
#include "Transform.h"
#include "Camera.h"
#include "LevelData.h"
#include "DrawFunction.h"
#include <d3d12.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <memory>

using namespace F9Engine;

class RailPath;

/// <summary>
/// 地形グリッド専用クラス（Terrain）
/// 専用PSO（シェーダー）を持ち、落とし穴のマス目抜き・縁の三角ポリゴン化、
/// および道・地面テクスチャのマルチマッピング描画を行う。
/// </summary>
class Terrain
{
public:
    /// セル属性
    enum class CellType : uint8_t {
        kGround   = 0, // 通常の地面（草）
        kRoad     = 1, // コースの道
        kHole     = 2, // 完全な穴（ポリゴン削除）
        kEdgeTri0 = 3, // 穴の縁（三角形0のみ残す）
        kEdgeTri1 = 4, // 穴の縁（三角形1のみ残す）
    };

    /// 奈落の落とし穴ごとのワールド領域情報
    struct AbyssPitInfo {
        Vector3 center = { 0.0f, 0.0f, 0.0f };
        Vector3 minPos = { 0.0f, 0.0f, 0.0f };
        Vector3 maxPos = { 0.0f, 0.0f, 0.0f };
    };

    struct VertexData {
        Vector4 position;
        Vector2 texCoord;
        Vector3 normal;
        float   roadAttr;   // 0.0 = 地面(草), 1.0 = 道
        Vector3 extendInfo; // xy: XZ押し出し方向, z: 延長ウェイト (0.0=元の端, 1.0=地平線)
    };

    struct MaterialData {
        Vector4 color;
        float   uvTile;
        Vector3 cameraPos;
        Vector2 uvOffset;
        float   abyssFogStartY;
        float   abyssFogEndY;
        Vector4 abyssFogColor; // rgb: 暗闇・霧の色, a: 有効強度 (0.0=無効, 1.0=有効)
    };

    struct TransformationMatrix {
        Matrix4x4 WVP;
        Matrix4x4 World;
        Matrix4x4 WorldInverseTranspose;
        float horizonExtendDist;
        float horizonDropY;
        float sizeX;
        float sizeY;
    };

    Terrain() = default;
    ~Terrain() = default;

    void Initialize(const LevelObjectData& data, Camera* camera);
    void Update();
    void Draw();

    // ─── ゲッター / セッター ──────────────────────────────────────────
    const std::vector<Triangle>& GetWorldTriangles() const { return triangles_; }
    void SetCamera(Camera* camera) { camera_ = camera; }

    const Vector3& GetTranslate() const { return transform_.translate; }
    const Vector3& GetRotate()    const { return transform_.rotate; }
    const Vector3& GetScale()     const { return transform_.scale; }

    void SetTranslate(const Vector3& translate) { transform_.translate = translate; }
    void SetRotate(const Vector3& rotate)       { transform_.rotate = rotate; }
    void SetScale(const Vector3& scale)         { transform_.scale = scale; }
    void SetColor(const Vector4& color);
    void SetUvOffset(const Vector2& offset);

    /// <summary>
    /// シーン背景・演出用の平坦な平原テラインを生成するヘルパー
    /// roadAxis: 0=道なし(全面草原), 1=X軸方向に道, 2=Z軸方向に道
    /// </summary>
    static std::unique_ptr<Terrain> CreatePlain(
        Camera* camera,
        const Vector3& centerPos = { 0.0f, -0.3f, 0.0f },
        float sizeX = 160.0f,
        float sizeY = 160.0f,
        int roadAxis = 0,
        float roadHalfWidth = 2.2f);

    /// <summary>
    /// ワールド座標からその位置のセル属性（GROUND / ROAD / HOLE）を取得
    /// </summary>
    CellType GetSurfaceType(const Vector3& worldPos) const;

    /// <summary>
    /// StageRail の軌道に沿って地形頂点の roadAttr（道テクスチャ領域）を自動設定する
    /// </summary>
    void ApplyRailRoad(const RailPath* rail, float roadHalfWidth = 1.6f);

    /// <summary>
    /// 奈落の穴からカメラ手前側の地面ポリゴンをえぐり取り、穴の中が見える断面形状にする
    /// </summary>
    void ApplyAbyssCameraCutout(const RailPath* rail, bool flipSide = false);

    /// <summary>
    /// 奈落の落とし穴領域リストを取得（カメラの引き判定などに利用）
    /// </summary>
    const std::vector<AbyssPitInfo>& GetAbyssPits() const { return abyssPits_; }

    /// <summary>
    /// 奈落（穴あけ・ベースフロア非表示）が有効な地形かどうか
    /// </summary>
    bool IsAbyssEnabled() const { return abyssEnabled_ || hideBaseFloor_; }

private:
    struct AbyssCameraCut {
        Vector3 center;  // 奈落穴点のワールド位置
        Vector3 fwd;     // レール進行方向（XZ単位ベクトル）
        Vector3 nearDir; // カメラ手前方向（XZ単位ベクトル）
    };

    void BuildMesh(const LevelObjectData& data);
    void BuildAbyssPits();
    void SetupPSO();

private:
    std::string name_;
    EulerTransform transform_{};
    Camera* camera_ = nullptr;

    float sizeX_ = 160.0f;
    float sizeY_ = 240.0f;
    int   divX_  = 64;
    int   divY_  = 80;
    float uvTile_ = 10.0f;

    bool    abyssFogEnabled_     = false;
    float   abyssFogLocalStartY_ = -0.8f;
    float   abyssFogLocalEndY_   = -6.8f;
    Vector4 abyssFogColor_       = { 0.04f, 0.05f, 0.10f, 1.0f };

    LevelObjectData             sourceData_{};
    bool                        abyssEnabled_  = false;
    bool                        hideBaseFloor_ = false;
    std::vector<Vector3>        innerAbyssPoints_;
    std::vector<AbyssCameraCut> abyssCameraCuts_;
    std::vector<AbyssPitInfo>   abyssPits_;

    std::string grassTexturePath_;
    std::string roadTexturePath_;
    uint32_t grassTexIndex_ = 0;
    uint32_t roadTexIndex_  = 0;

    std::vector<CellType> cellTypes_;
    std::vector<VertexData> vertices_;
    std::vector<uint32_t> indices_;
    std::vector<Triangle> triangles_; // 接地・壁判定用ワールド三角形

    // DirectX12 バッファリソース
    Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource_;
    D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};

    Microsoft::WRL::ComPtr<ID3D12Resource> indexResource_;
    D3D12_INDEX_BUFFER_VIEW indexBufferView_{};

    Microsoft::WRL::ComPtr<ID3D12Resource> materialResource_;
    MaterialData* materialData_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> wvpResource_;
    TransformationMatrix* wvpData_ = nullptr;
};
