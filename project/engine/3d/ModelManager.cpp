#include "ModelManager.h"
#include "TextureManager.h"
#include <filesystem>
#include <Windows.h>

namespace F9Engine {


void ModelManager::Initialize() {
 

}
void ModelManager::Finalize() {

    models.clear(); 
    Singleton<ModelManager>::Finalize();
}

void ModelManager::LoadModel(const std::string& directoryPath,const std::string& filePath)
{
    //読み込み済か確認
    if (models.contains(filePath))return;

    // ファイルが存在しない場合はクラッシュを防ぎ安全にスキップする
    std::string fullPath = directoryPath.empty() ? filePath : (directoryPath + "/" + filePath);
    if (!std::filesystem::exists(fullPath)) {
        OutputDebugStringA(("[ModelManager] Model file not found (skipped): " + fullPath + "\n").c_str());
        return;
    }

    //読み込み.初期化
    std::shared_ptr<Model> model = std::make_shared<Model>();
    model->Initialize(directoryPath, filePath);
    //格納
    models.insert(std::make_pair(filePath, std::move(model)));
}

std::shared_ptr<Model> ModelManager::findModel(const std::string& filePath)
{
    if (models.contains(filePath)) {
        return models.at(filePath);
    }


    LoadModel( "resources",filePath);
    if (models.contains(filePath)) {
        return models.at(filePath);
    }
    return nullptr;
}

void ModelManager::CreateSphereModel(const std::string& modelName, uint32_t subdivision)
{
    // 既に同じ名前で登録されていたら何もしない（あるいは上書き）
    if (models.contains(modelName)) {
        return;
    }

    // 1. Modelクラスの便利関数を使って球体を生成（unique_ptrからshared_ptrへ所有権移行）
    std::shared_ptr<Model> model = Model::CreateSphere(subdivision);

    // 2. マップに登録
    // これで "Sphere" などの名前で検索できるようになります
    models.insert(std::make_pair(modelName, std::move(model)));
}

void ModelManager::CreatePlaneFromTex(const std::string& modelName, const std::string& textureFilePath)
{
    if (models.contains(modelName)) return;

    // 何かしらパスが正しいかどうかを確認する処理が必要

    std::shared_ptr<Model> model = Model::CreatePlaneFromTex(textureFilePath);

    model->SetName(modelName);

    models.insert(std::make_pair(modelName, std::move(model)));

    
}

void ModelManager::CreateBoxModel(const std::string& modelName)
{
    if (models.contains(modelName)) return;

    std::shared_ptr<Model> model = Model::CreateBox();
    model->SetName(modelName);

    models.insert(std::make_pair(modelName, std::move(model)));
}

void ModelManager::CreatePropPlaneModel(const std::string& modelName)
{
    if (models.contains(modelName)) return;

    std::vector<Model::VertexData> verts = {
        // 表面 (-Z向き)
        { {-0.5f, 1.0f, 0.0f, 1.0f}, {0.02f, 0.02f}, {0.0f, 1.0f, 0.0f} },
        { { 0.5f, 1.0f, 0.0f, 1.0f}, {0.98f, 0.02f}, {0.0f, 1.0f, 0.0f} },
        { {-0.5f, 0.0f, 0.0f, 1.0f}, {0.02f, 0.98f}, {0.0f, 1.0f, 0.0f} },
        { { 0.5f, 0.0f, 0.0f, 1.0f}, {0.98f, 0.98f}, {0.0f, 1.0f, 0.0f} },
        // 裏面 (+Z向き)
        { { 0.5f, 1.0f, 0.0f, 1.0f}, {0.02f, 0.02f}, {0.0f, 1.0f, 0.0f} },
        { {-0.5f, 1.0f, 0.0f, 1.0f}, {0.98f, 0.02f}, {0.0f, 1.0f, 0.0f} },
        { { 0.5f, 0.0f, 0.0f, 1.0f}, {0.02f, 0.98f}, {0.0f, 1.0f, 0.0f} },
        { {-0.5f, 0.0f, 0.0f, 1.0f}, {0.98f, 0.98f}, {0.0f, 1.0f, 0.0f} },
    };
    std::vector<uint32_t> inds = {
        0, 1, 2,  2, 1, 3,
        4, 5, 6,  6, 5, 7
    };
    std::shared_ptr<Model> model = Model::CreateFromMeshData(verts, inds, "resources/textures/common/white.png");
    model->SetName(modelName);
    models.insert(std::make_pair(modelName, std::move(model)));
}

void ModelManager::CreateTerrainModel(
    const std::string& modelName,
    float sizeX, float sizeY,
    int divisionsX, int divisionsY,
    const std::string& textureFilePath,
    float uvTile)
{
    if (models.contains(modelName)) return;

    std::shared_ptr<Model> model = Model::CreateTerrainGrid(
        sizeX, sizeY, divisionsX, divisionsY, textureFilePath, uvTile);
    model->SetName(modelName);

    models.insert(std::make_pair(modelName, std::move(model)));
}

void ModelManager::RegisterModel(const std::string& modelName, std::shared_ptr<Model> model)
{
    if (!model) return;
    model->SetName(modelName);
    models[modelName] = std::move(model);
}

} // namespace F9Engine
