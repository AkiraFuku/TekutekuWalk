#include "PrefabManager.h"
#include "JsonConfigHelper.h"

using namespace F9Engine;


void PrefabManager::Initialize()
{
    if (isInitialized_) return;
    isInitialized_ = true;

    // ─── 1. 標準ブロック (standard_block / box) ───
    {
        BlockPrefabDefinition def;
        def.prefabId = "standard_block";
        def.modelName = "box";
        def.modelDir = "resources";
        def.texturePath = "resources/textures/checker/checker_gray.png"; // グレーチェック柄
        def.defaultScale = { 3.2f, 2.2f, 3.2f };
        def.isOneway = false;
        def.collisionEnabled = true;
        RegisterPrefab(def);

        // "box" エイリアス
        def.prefabId = "box";
        RegisterPrefab(def);
    }

    // ─── 2. すり抜け足場 (oneway_platform) ───
    {
        BlockPrefabDefinition def;
        def.prefabId = "oneway_platform";
        def.modelName = "box";
        def.modelDir = "resources";
        def.texturePath = "resources/textures/checker/checker_yellow.png"; // 黄色チェック柄
        def.defaultScale = { 3.6f, 0.4f, 2.6f };
        def.isOneway = true;
        def.collisionEnabled = true;
        def.defaultProperties["is_oneway"] = "true";
        RegisterPrefab(def);
    }

    // ─── 3. 浮島 (floating_island) ───
    {
        BlockPrefabDefinition def;
        def.prefabId = "floating_island";
        def.modelName = "box";
        def.modelDir = "resources";
        def.texturePath = "resources/textures/checker/checker_blue.png"; // 水色チェック柄
        def.defaultScale = { 4.8f, 1.5f, 3.6f };
        def.isOneway = false;
        def.collisionEnabled = true;
        RegisterPrefab(def);
    }

    // ─── 4. 階段ステップ (stair_step) ───
    {
        BlockPrefabDefinition def;
        def.prefabId = "stair_step";
        def.modelName = "box";
        def.modelDir = "resources";
        def.texturePath = "resources/textures/checker/checker_green.png"; // 黄緑チェック柄
        def.defaultScale = { 3.4f, 0.8f, 2.6f };
        def.isOneway = false;
        def.collisionEnabled = true;
        RegisterPrefab(def);
    }

    // ─── 5. 背景装飾キューブ (deco_cube / 当たり判定なし) ───
    {
        BlockPrefabDefinition def;
        def.prefabId = "deco_cube";
        def.modelName = "box";
        def.modelDir = "resources";
        def.texturePath = "resources/textures/checker/checker_pink.png"; // ピンクチェック柄
        def.defaultScale = { 3.6f, 3.6f, 3.6f };
        def.isOneway = false;
        def.collisionEnabled = false; // 当たり判定なし
        RegisterPrefab(def);
    }

    // ─── 6. 板メッシュ装飾プレハブ群 (柵・草・花) ───
    auto registerProp = [&](const std::string& id, const std::string& tex, const Vector3& scl) {
        BlockPrefabDefinition def;
        def.prefabId = id;
        def.modelName = "prop_plane";
        def.modelDir = "resources";
        def.texturePath = tex;
        def.defaultScale = scl;
        def.isOneway = false;
        def.collisionEnabled = false;
        RegisterPrefab(def);
    };
    registerProp("prop_fence",         "resources/textures/props/fence.png",         { 3.2f, 1.9f, 1.0f });
    registerProp("prop_grass",         "resources/textures/props/grass_tuft.png",    { 2.1f, 1.6f, 1.0f });
    registerProp("prop_clover",        "resources/textures/props/clover.png",        { 1.8f, 1.8f, 1.0f });
    registerProp("prop_flower_pink",   "resources/textures/props/flower_pink.png",   { 1.8f, 1.8f, 1.0f });
    registerProp("prop_flower_white",  "resources/textures/props/flower_white.png",  { 1.7f, 1.7f, 1.0f });
    registerProp("prop_flower_purple", "resources/textures/props/flower_purple.png", { 1.9f, 1.9f, 1.0f });

    // JSON設定が存在すれば上書き・追加登録
    JsonConfigHelper::LoadConfig(
        "PrefabsConfig", "resources/config/prefabs.json", "PrefabManager",
        [this](const JsonManager::json& root) {
            if (!root.contains("prefabs") || !root["prefabs"].is_array()) {
                return;
            }
            for (const auto& item : root["prefabs"]) {
                if (!item.contains("prefabId") || !item["prefabId"].is_string()) {
                    continue;
                }
                BlockPrefabDefinition def;
                def.prefabId = item["prefabId"].get<std::string>();
                JsonConfigHelper::ReadValue(item, "modelName", def.modelName);
                JsonConfigHelper::ReadValue(item, "modelDir", def.modelDir);
                JsonConfigHelper::ReadValue(item, "texturePath", def.texturePath);
                if (item.contains("defaultScale") && item["defaultScale"].is_array() &&
                    item["defaultScale"].size() >= 3) {
                    def.defaultScale = {
                        item["defaultScale"][0].get<float>(),
                        item["defaultScale"][1].get<float>(),
                        item["defaultScale"][2].get<float>()
                    };
                }
                JsonConfigHelper::ReadValue(item, "isOneway", def.isOneway);
                JsonConfigHelper::ReadValue(item, "collisionEnabled", def.collisionEnabled);
                if (item.contains("defaultProperties") && item["defaultProperties"].is_object()) {
                    for (auto it = item["defaultProperties"].begin(); it != item["defaultProperties"].end(); ++it) {
                        if (it.value().is_string()) {
                            def.defaultProperties[it.key()] = it.value().get<std::string>();
                        }
                    }
                }
                RegisterPrefab(def);

                if (item.contains("aliases") && item["aliases"].is_array()) {
                    for (const auto& alias : item["aliases"]) {
                        if (alias.is_string()) {
                            BlockPrefabDefinition aliasDef = def;
                            aliasDef.prefabId = alias.get<std::string>();
                            RegisterPrefab(aliasDef);
                        }
                    }
                }
            }
        });
}

void PrefabManager::RegisterPrefab(const BlockPrefabDefinition& def)
{
    prefabs_[def.prefabId] = def;
}

const BlockPrefabDefinition* PrefabManager::FindPrefab(const std::string& prefabId) const
{
    auto it = prefabs_.find(prefabId);
    if (it != prefabs_.end()) {
        return &it->second;
    }
    return nullptr;
}

bool PrefabManager::HasPrefab(const std::string& prefabId) const
{
    return prefabs_.find(prefabId) != prefabs_.end();
}
