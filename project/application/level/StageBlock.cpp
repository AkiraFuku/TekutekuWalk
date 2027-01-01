#include "StageBlock.h"
#include "ModelManager.h"
#include "Model.h"
#include "TextureManager.h"
#include "PrefabManager.h"
#include <numbers>
#include <cmath>
#include <algorithm>

using namespace F9Engine;


void StageBlock::Initialize(const LevelObjectData& data, Camera* camera)
{
    name_     = data.name;
    type_     = data.type;
    disabled_ = data.disabled;

    // ─── プレハブ定義の検索とデフォルト解決 ───
    PrefabManager* prefabMgr = PrefabManager::GetInstance();
    const BlockPrefabDefinition* prefabDef = nullptr;

    // 1. properties["prefab_id"] または properties["prefab"] から検索
    auto propPidIt = data.properties.find("prefab_id");
    if (propPidIt != data.properties.end()) {
        prefabDef = prefabMgr->FindPrefab(propPidIt->second);
    }
    if (!prefabDef) {
        auto propPrefabIt = data.properties.find("prefab");
        if (propPrefabIt != data.properties.end()) {
            prefabDef = prefabMgr->FindPrefab(propPrefabIt->second);
        }
    }
    // 2. modelName から検索
    if (!prefabDef && !data.modelName.empty()) {
        prefabDef = prefabMgr->FindPrefab(data.modelName);
    }
    // 3. name から推測検索（例: "OneWay", "Stair", "Obstacle", "Island"）
    // ※ "ring_island" 等の組み込みプロシージャルモデルはプレハブ推測を行わない
    if (!prefabDef && data.modelName != "ring_island" && data.modelName != "terrain_grid") {
        if (data.name.find("OneWay") != std::string::npos || data.name.find("oneway") != std::string::npos) {
            prefabDef = prefabMgr->FindPrefab("oneway_platform");
        } else if (data.name.find("Island") != std::string::npos || data.name.find("island") != std::string::npos) {
            prefabDef = prefabMgr->FindPrefab("floating_island");
        } else if (data.name.find("Stair") != std::string::npos || data.name.find("stair") != std::string::npos) {
            prefabDef = prefabMgr->FindPrefab("stair_step");
        } else if (data.name.find("Obstacle") != std::string::npos || data.name.find("obstacle") != std::string::npos) {
            prefabDef = prefabMgr->FindPrefab("standard_block");
        }
    }

    // プレハブのデフォルト値をベースにし、data の個別プロパティでオーバーライド
    std::string modelName = data.modelName;
    std::string modelDir = data.modelDir;
    std::string texturePath = data.texturePath;
    Vector3 scale = data.transform.scale;
    bool isOneway = false;
    bool isCollisionEnabled = true;

    if (prefabDef) {
        prefabId_ = prefabDef->prefabId;
        if (modelName.empty()) modelName = prefabDef->modelName;
        if (modelDir.empty() || modelDir == "resources") modelDir = prefabDef->modelDir;
        if (texturePath.empty()) {
            texturePath = prefabDef->texturePath;
        }
        if (scale.x == 1.0f && scale.y == 1.0f && scale.z == 1.0f && prefabDef->defaultScale.x != 1.0f) {
            scale = prefabDef->defaultScale;
        }
        isOneway = prefabDef->isOneway;
        isCollisionEnabled = prefabDef->collisionEnabled;
    } else {
        prefabId_ = modelName.empty() ? "box" : modelName;
    }

    // JSON側の properties["is_oneway"] による明示的オーバーライド
    auto onewayIt = data.properties.find("is_oneway");
    if (onewayIt != data.properties.end()) {
        isOneway = (onewayIt->second == "true" || onewayIt->second == "1" || onewayIt->second == "True");
    }
    isOneway_ = isOneway;

    // JSON側の properties["is_collision"] または ["collision"] による明示的オーバーライド
    auto colIt = data.properties.find("is_collision");
    if (colIt != data.properties.end()) {
        isCollisionEnabled = (colIt->second == "true" || colIt->second == "1" || colIt->second == "True");
    }
    auto colIt2 = data.properties.find("collision");
    if (colIt2 != data.properties.end()) {
        isCollisionEnabled = (colIt2->second == "true" || colIt2->second == "1" || colIt2->second == "True");
    }
    isCollisionEnabled_ = isCollisionEnabled;

    // JSON側の properties["checker_color"] によるチェックテクスチャ指定
    auto checkerIt = data.properties.find("checker_color");
    if (checkerIt != data.properties.end()) {
        const std::string& col = checkerIt->second;
        if (col == "pink")        texturePath = "resources/textures/checker/checker_pink.png";
        else if (col == "yellow") texturePath = "resources/textures/checker/checker_yellow.png";
        else if (col == "blue")   texturePath = "resources/textures/checker/checker_blue.png";
        else if (col == "gray")   texturePath = "resources/textures/checker/checker_gray.png";
        else if (col == "green")  texturePath = "resources/textures/checker/checker_green.png";
    }
    // デフォルトが grass.png のままになっているboxブロックはグレーチェックにする
    if (modelName == "box" && (texturePath.empty() || texturePath == "resources/textures/common/grass.png")) {
        texturePath = "resources/textures/checker/checker_gray.png";
    }
    texturePath_ = texturePath;

    // モデルの読み込みと Object3d 初期化
    if (!modelName.empty()) {
        if (modelName == "box") {
            ModelManager::GetInstance()->CreateBoxModel("box");
        } else if (modelName == "prop_plane") {
            ModelManager::GetInstance()->CreatePropPlaneModel("prop_plane");
        } else if (modelName == "terrain_grid") {
            // ─── 地形グリッドを頂点データから動的生成 ───────────────────
            auto getFloat = [&](const std::string& key, float def) -> float {
                auto it = data.properties.find(key);
                if (it != data.properties.end()) {
                    try { return std::stof(it->second); }
                    catch (...) {}
                }
                return def;
            };
            auto getInt = [&](const std::string& key, int def) -> int {
                auto it = data.properties.find(key);
                if (it != data.properties.end()) {
                    try { return std::stoi(it->second); }
                    catch (...) {}
                }
                return def;
            };

            float sizeX    = getFloat("size_x",      150.0f);
            float sizeY    = getFloat("size_y",      150.0f);
            int   divX     = getInt  ("divisions_x",   20);
            int   divY     = getInt  ("divisions_y",   20);
            float uvTile   = getFloat("uv_tile",       1.0f);

            ModelManager::GetInstance()->CreateTerrainModel(
                "terrain_grid",
                sizeX, sizeY, divX, divY,
                texturePath,
                uvTile);
        } else if (modelName == "ring_island") {
            // ─── リング状浮島メッシュ（ドーナツ型＋下部テーパー）を動的生成 ───
            auto getFloat = [&](const std::string& key, float def) -> float {
                auto it = data.properties.find(key);
                if (it != data.properties.end()) {
                    try { return std::stof(it->second); }
                    catch (...) {}
                }
                return def;
            };
            auto getInt = [&](const std::string& key, int def) -> int {
                auto it = data.properties.find(key);
                if (it != data.properties.end()) {
                    try { return std::stoi(it->second); }
                    catch (...) {}
                }
                return def;
            };

            const float outerR      = (std::max)(2.0f, getFloat("outer_radius", 21.0f));
            const float innerR      = std::clamp(getFloat("inner_radius", 11.0f), 0.5f, outerR - 1.0f);
            const float height      = (std::max)(0.5f, getFloat("height", 4.5f));
            const float bottomTaper = (std::max)(0.0f, getFloat("bottom_taper", 2.5f));
            const int   segments    = std::clamp(getInt("segments", 48), 12, 128);
            const float uvTile      = (std::max)(0.5f, getFloat("uv_tile", 8.0f));

            const float midR = 0.5f * (outerR + innerR);
            const float botOuterR = (std::max)(outerR - bottomTaper, midR + 0.25f);
            const float botInnerR = (std::min)(innerR + bottomTaper, midR - 0.25f);

            std::vector<Model::VertexData> verts;
            std::vector<uint32_t> inds;
            verts.reserve(static_cast<size_t>(segments) * 16);
            inds.reserve(static_cast<size_t>(segments) * 24);

            auto addQuad = [&](const Vector3& p0, const Vector3& p1, const Vector3& p2, const Vector3& p3,
                               const Vector2& uv0, const Vector2& uv1, const Vector2& uv2, const Vector2& uv3,
                               const Vector3& n0, const Vector3& n1, const Vector3& n2, const Vector3& n3) {
                uint32_t base = static_cast<uint32_t>(verts.size());
                verts.push_back({ { p0.x, p0.y, p0.z, 1.0f }, uv0, n0 });
                verts.push_back({ { p1.x, p1.y, p1.z, 1.0f }, uv1, n1 });
                verts.push_back({ { p2.x, p2.y, p2.z, 1.0f }, uv2, n2 });
                verts.push_back({ { p3.x, p3.y, p3.z, 1.0f }, uv3, n3 });
                inds.push_back(base + 0);
                inds.push_back(base + 1);
                inds.push_back(base + 2);
                inds.push_back(base + 0);
                inds.push_back(base + 2);
                inds.push_back(base + 3);
            };

            const float twoPi = 2.0f * std::numbers::pi_v<float>;
            const Vector3 nUp   = { 0.0f,  1.0f, 0.0f };
            const Vector3 nDown = { 0.0f, -1.0f, 0.0f };

            // 側面の傾きに応じた法線Y成分
            const float slopeLenOut = std::sqrt(height * height + (outerR - botOuterR) * (outerR - botOuterR));
            const float outHoriz = height / (std::max)(slopeLenOut, 0.001f);
            const float outDown  = -(outerR - botOuterR) / (std::max)(slopeLenOut, 0.001f);

            const float slopeLenIn = std::sqrt(height * height + (botInnerR - innerR) * (botInnerR - innerR));
            const float inHoriz = height / (std::max)(slopeLenIn, 0.001f);
            const float inDown  = -(botInnerR - innerR) / (std::max)(slopeLenIn, 0.001f);

            for (int s = 0; s < segments; ++s) {
                float t0 = static_cast<float>(s) / static_cast<float>(segments);
                float t1 = static_cast<float>(s + 1) / static_cast<float>(segments);
                float a0 = t0 * twoPi;
                float a1 = t1 * twoPi;

                float c0 = std::cos(a0), s0 = std::sin(a0);
                float c1 = std::cos(a1), s1 = std::sin(a1);

                Vector3 topOut0 = { outerR * c0,     0.0f,    outerR * s0 };
                Vector3 topOut1 = { outerR * c1,     0.0f,    outerR * s1 };
                Vector3 topIn0  = { innerR * c0,     0.0f,    innerR * s0 };
                Vector3 topIn1  = { innerR * c1,     0.0f,    innerR * s1 };

                Vector3 botOut0 = { botOuterR * c0, -height,  botOuterR * s0 };
                Vector3 botOut1 = { botOuterR * c1, -height,  botOuterR * s1 };
                Vector3 botIn0  = { botInnerR * c0, -height,  botInnerR * s0 };
                Vector3 botIn1  = { botInnerR * c1, -height,  botInnerR * s1 };

                float u0 = t0 * uvTile;
                float u1 = t1 * uvTile;

                // 1. 上面 (法線 +Y)
                addQuad(topOut0, topIn0, topIn1, topOut1,
                        { u0, 0.0f }, { u0, 1.0f }, { u1, 1.0f }, { u1, 0.0f },
                        nUp, nUp, nUp, nUp);

                // 2. 外側面 (法線 外向きやや下)
                Vector3 nOut0 = { c0 * outHoriz, outDown, s0 * outHoriz };
                Vector3 nOut1 = { c1 * outHoriz, outDown, s1 * outHoriz };
                addQuad(topOut0, topOut1, botOut1, botOut0,
                        { u0, 0.0f }, { u1, 0.0f }, { u1, 1.0f }, { u0, 1.0f },
                        nOut0, nOut1, nOut1, nOut0);

                // 3. 内側面 (法線 内向きやや下)
                Vector3 nIn0 = { -c0 * inHoriz, inDown, -s0 * inHoriz };
                Vector3 nIn1 = { -c1 * inHoriz, inDown, -s1 * inHoriz };
                addQuad(topIn0, botIn0, botIn1, topIn1,
                        { u0, 0.0f }, { u0, 1.0f }, { u1, 1.0f }, { u1, 0.0f },
                        nIn0, nIn0, nIn1, nIn1);

                // 4. 底面 (法線 -Y)
                addQuad(botOut0, botOut1, botIn1, botIn0,
                        { u0, 0.0f }, { u1, 0.0f }, { u1, 1.0f }, { u0, 1.0f },
                        nDown, nDown, nDown, nDown);
            }

            std::string ringModelKey = "ring_island_" + (data.name.empty() ? "default" : data.name);
            std::string matTex = texturePath.empty() ? "resources/stages/terrain/grass_vivid.png" : texturePath;
            auto ringModel = Model::CreateFromMeshData(verts, inds, matTex);
            ModelManager::GetInstance()->RegisterModel(ringModelKey, std::move(ringModel));
            modelName = ringModelKey;
        } else {
            ModelManager::GetInstance()->LoadModel(modelDir, modelName);
        }
    }

    object_ = std::make_unique<Object3d>();
    object_->Initialize();

    if (!modelName.empty()) {
        object_->SetModel(modelName);
    }

    // テクスチャ設定
    if (!texturePath.empty()) {
        TextureManager::GetInstance()->LoadTexture(texturePath);
        object_->SetTexture(texturePath);
    }

    object_->SetCamera(camera);
    object_->SetTranslate(data.transform.translation);
    object_->SetRotate(data.transform.rotation);
    object_->SetScale(scale);
    object_->Update();

    // 初回の三角形構築
    if (!disabled_ && isCollisionEnabled_) {
        triangles_ = object_->GetWorldTriangles();
        if (isOneway_) {
            for (auto& tri : triangles_) {
                tri.isOneway = true;
            }
        }
    }
}

void StageBlock::Update()
{
    if (disabled_) return;

    object_->Update();

    // ワールド三角形を毎フレーム再取得（動的移動に対応）
    if (isCollisionEnabled_) {
        triangles_ = object_->GetWorldTriangles();
        if (isOneway_) {
            for (auto& tri : triangles_) {
                tri.isOneway = true;
            }
        }
    } else {
        triangles_.clear();
    }
}

void StageBlock::Draw()
{
    if (disabled_) return;
    object_->Draw();
}
