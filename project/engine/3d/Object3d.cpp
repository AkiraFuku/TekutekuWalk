#include "Object3d.h"
#include "Object3dCommon.h"
#include <cassert>
#include <fstream> // 追加: ifstreamの完全な型を利用するため
#include <sstream> // 追加: istringstreamのため
#include "MathFunction.h"
#include "TextureManager.h"
#include "ModelManager.h"
#include <imgui.h>
#include "LightManager.h"

namespace F9Engine {


void Object3d::Initialize()
{

    //WVP行列リソースの作成
    CreateWVPResource();
    //平行光源リソースの作成
   // CreateDirectionalLightResource();
    worldTransform_ = { {1.0f,1.0f,1.0f},{0.0f,0.0f,0.0f},{0.0f,0.0f,0.0f} };
    camera_ = Object3dCommon::GetInstance()->GetDefaultCamera();
    box_ = Object3dCommon::GetInstance()->GetDefaultSkyBox();
    CreateCameraResource();
}
void Object3d::Update()
{


    if (Object3dCommon::GetInstance()->GetDefaultCamera() != camera_)
    {
        camera_ = Object3dCommon::GetInstance()->GetDefaultCamera();


    }
    if (model_)
    {
        model_->Update();
    }
    UpdateMatrixForCamera(camera_, false);
}

void Object3d::UpdateMatrixForCamera(Camera* cam, bool disableCurvature)
{
    if (!wvpResource_) return;
    Matrix4x4 worldMatrix = MakeAffineMatrix(worldTransform_.scale, worldTransform_.rotate, worldTransform_.translate);
    Matrix4x4 worldViewProjectionMatrix = {};
    Matrix4x4 viewMatrix = Makeidentity4x4();
    Matrix4x4 projectionMatrix = Makeidentity4x4();
    if (cam)
    {
        viewMatrix = cam->GetViewMatrix();
        projectionMatrix = cam->GetProjectionMatrix();
        worldViewProjectionMatrix = Multiply(worldMatrix, cam->GetViewProtectionMatrix());
    } else {
        Matrix4x4 viewProjectionMatrix = Multiply(viewMatrix, projectionMatrix);
        worldViewProjectionMatrix = Multiply(worldMatrix, viewProjectionMatrix);
    }
    wvpResource_->WVP = worldViewProjectionMatrix;
    wvpResource_->World = worldMatrix;
    wvpResource_->WorldInverseTranspose = Transpose(Inverse(worldMatrix));
    wvpResource_->View = viewMatrix;
    wvpResource_->Projection = projectionMatrix;

    float activeCurvature = disableCurvature ? 0.0f : ((curvature_ >= 0.0f) ? curvature_ : Object3dCommon::GetInstance()->GetGlobalCurvature());
    wvpResource_->curvature = activeCurvature;

    if (cam && cameraData_)
    {
        cameraData_->worldPosition = cam->GetTranslate();
        cameraData_->farClip = cam->GetFarCrip();
        const Matrix4x4& mat = cam->GetWorldMatrix();
        Vector3 forward = { mat.m[2][0], mat.m[2][1], mat.m[2][2] };
        cameraData_->cameraForward = Normalize(forward);
    }
}

void Object3d::Draw()
{
    if (!isVisible_) {
        return;
    }

    if (!model_ && !box_) {
        return;
    }

    if (Camera* overrideCam = Object3dCommon::GetInstance()->GetOverrideCamera()) {
        UpdateMatrixForCamera(overrideCam, true);
    }

    if (model_ && model_->HasSkinning())
    {
        psoName_ = isDepthTestEnable_ ? "SkiningObj3d" : "SkiningObj3d_NoDepth";

    } else
    {
        psoName_ = isDepthTestEnable_ ? "Object3d" : "Object3d_NoDepth";
    }
    Object3dCommon::GetInstance()->Object3dCommonDraw();
    auto psoSet = PSOManager::GetInstance()->GetPso(psoName_, blendMode_, fillMode_);

    auto commandList = DXCommon::GetInstance()->GetCommandList();
    commandList->SetGraphicsRootSignature(psoSet.rootSignature.Get());
    commandList->SetPipelineState(psoSet.pipelineState.Get());


    //WVP行列リソースの設定
    DXCommon::GetInstance()->GetCommandList()->SetGraphicsRootConstantBufferView(1, transformationMatrixResource_.Get()->GetGPUVirtualAddress());
    LightManager::GetInstance()->Draw(3);

    DXCommon::GetInstance()->GetCommandList()->SetGraphicsRootConstantBufferView(7, cameraResource_->GetGPUVirtualAddress());

    if (box_) {

        // SkyBoxクラスにテクスチャのGPUハンドルを取得するメソッドがあると仮定
        // 例: targetBox->GetSrvHandle()
        commandList->SetGraphicsRootDescriptorTable(8, TextureManager::GetInstance()->GetSrvHandleGPU(box_->GetTextureIndex()));
    }

    //light



    if (model_) {
        D3D12_GPU_VIRTUAL_ADDRESS customMatCBV = instanceMaterialResource_
            ? instanceMaterialResource_->GetGPUVirtualAddress()
            : 0;
        model_->Draw(GetWorldMatrix(), customTextureIndex_, customMatCBV);
    }
}

void Object3d::SetModel(const std::string& filePath)
{
    model_ = ModelManager::GetInstance()->findModel(filePath);
    customTextureIndex_ = std::nullopt; // モデル変更時は個別テクスチャをリセット
    enableLightingOverride_ = std::nullopt;
}

void Object3d::SetTexture(const std::string& textureFilePath)
{
    TextureManager::GetInstance()->LoadTexture(textureFilePath);
    customTextureIndex_ = TextureManager::GetInstance()->GetTextureIndexByFilePath(textureFilePath);
}

void Object3d::SetModelColor(const Vector4& color)
{
    instanceColor_ = color;
    if (!instanceMaterialResource_) {
        size_t size = (sizeof(Model::Material) + 0xff) & ~0xff;
        instanceMaterialResource_ = DXCommon::GetInstance()->CreateBufferResource(size);
        instanceMaterialResource_->Map(0, nullptr, reinterpret_cast<void**>(&instanceMaterialData_));
        if (instanceMaterialData_) {
            bool lighting = enableLightingOverride_.value_or(model_ ? model_->GetEnableLighting() : true);
            instanceMaterialData_->color = color;
            instanceMaterialData_->enableLighting = lighting ? 1 : 0;
            instanceMaterialData_->environment = 0;
            instanceMaterialData_->diffuseType = Model::HarfLambert;
            instanceMaterialData_->specularType = Model::BlinnPhong;
            instanceMaterialData_->uvTransform = Makeidentity4x4();
            instanceMaterialData_->shininess = 50.0f;
            instanceMaterialData_->environmentCoefficient = 0.0f;
        }
    }
    if (instanceMaterialData_) {
        instanceMaterialData_->color = color;
    }
}

void Object3d::SetEnableLighting(bool enable)
{
    enableLightingOverride_ = enable;
    if (instanceMaterialData_) {
        instanceMaterialData_->enableLighting = enable ? 1 : 0;
    } else if (model_) {
        model_->SetEnableLighting(enable);
    }
}

bool Object3d::GetEnableLighting() const
{
    if (enableLightingOverride_.has_value()) {
        return enableLightingOverride_.value();
    }
    if (model_) {
        return model_->GetEnableLighting();
    }
    return true;
}


void Object3d::CreateWVPResource()
{
    //座標変換
    size_t size = (sizeof(TransformationMatrix) + 0xff) & ~0xff;
    transformationMatrixResource_ =
        DXCommon::GetInstance()->
        CreateBufferResource(size);
    transformationMatrixResource_.Get()->
        Map(0, nullptr, reinterpret_cast<void**>(&wvpResource_));
    wvpResource_->WVP = Makeidentity4x4();
    wvpResource_->World = Makeidentity4x4();
    wvpResource_->WorldInverseTranspose = Inverse(wvpResource_->World);
    wvpResource_->View = Makeidentity4x4();
    wvpResource_->Projection = Makeidentity4x4();
    wvpResource_->curvature = 0.0f;
}



void Object3d::CreateCameraResource()
{
    cameraResource_ =
        DXCommon::GetInstance()->
        CreateBufferResource((sizeof(CameraForGPU) + 0xff) & ~0xff);
    cameraResource_.Get()->
        Map(0, nullptr, reinterpret_cast<void**>(&cameraData_));
    if (camera_ != nullptr)
    {
        cameraData_->worldPosition = camera_->GetTranslate();
        cameraData_->farClip = camera_->GetFarCrip(); // ★ここを追加

        // ★追加: カメラのワールド行列から前方ベクトル(Z軸)を抽出
        // 一般的な行優先(Row-Major)の4x4行列の場合、3行目(m[2])がZ軸(Forward)です
        const Matrix4x4& mat = camera_->GetWorldMatrix();
        // 正規化されているはずですが、念のため正規化して送ると安全です
        Vector3 forward = { mat.m[2][0], mat.m[2][1], mat.m[2][2] };
        cameraData_->cameraForward = Normalize(forward);

    } else
    {
        cameraData_->worldPosition = Vector3{ 1.0f,1.0f,1.0f };
        cameraData_->farClip = 1000.0f;
        cameraData_->cameraForward = Vector3{ 0.0f,0.0f,1.0f };

    }

}

std::vector<Triangle> Object3d::GetWorldTriangles() const {
    std::vector<Triangle> worldTriangles;
    if (!model_) {
        return worldTriangles;
    }

    // モデルからローカル空間の三角形リストを取得
    std::vector<Triangle> localTriangles = model_->GetLocalTriangles();
    worldTriangles.reserve(localTriangles.size());

    // 自身のワールド行列を取得
    Matrix4x4 worldMat = GetWorldMatrix();

    // 各三角形の頂点をワールド空間に変換
    for (const auto& localTri : localTriangles) {
        Triangle worldTri;
        worldTri.vertices[0] = vector3Transform(localTri.vertices[0], worldMat);
        worldTri.vertices[1] = vector3Transform(localTri.vertices[1], worldMat);
        worldTri.vertices[2] = vector3Transform(localTri.vertices[2], worldMat);
        worldTriangles.push_back(worldTri);
    }

    return worldTriangles;
}

Vector3 Object3d::GetSubPartWorldPosition(const std::string& name) const {
    if (!model_) {
        return worldTransform_.translate;
    }
    Vector3 localCenter = model_->GetSubPartLocalCenter(name);
    Matrix4x4 worldMat = MakeAffineMatrix(worldTransform_.scale, worldTransform_.rotate, worldTransform_.translate);
    return vector3Transform(localCenter, worldMat);
}

} // namespace F9Engine
