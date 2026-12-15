#pragma once
#include "JsonManager.h"
#include "Logger.h"
#include <string>

namespace F9Engine {


/// <summary>
/// JsonManager を使った設定の読み込み・保存の定型処理を共通化するテンプレート群
/// </summary>
namespace JsonConfigHelper {

/// <summary>
/// JSON オブジェクトから指定キーの値を型安全に読み込む（未存在時はデフォルト値を維持）
/// </summary>
template <typename T>
void ReadValue(const JsonManager::json& obj, const char* key, T& outValue) {
    if (obj.contains(key)) {
        outValue = obj.value(key, outValue);
    }
}

/// <summary>
/// JSON オブジェクトから指定セクションが存在する場合のみコールバックを実行する
/// </summary>
template <typename Func>
void ReadSection(const JsonManager::json& root, const char* sectionKey, Func&& onSection) {
    if (root.contains(sectionKey)) {
        onSection(root[sectionKey]);
    }
}

/// <summary>
/// 指定キー・パスから JSON を読み込み、成功時にコールバックを実行する
/// </summary>
template <typename Func>
bool LoadConfig(const std::string& cacheKey,
                const std::string& filePath,
                const std::string& logTag,
                Func&& onLoad) {
    JsonManager* jsonMgr = JsonManager::GetInstance();
    if (!jsonMgr->Load(cacheKey, filePath)) {
        Logger::Log("[" + logTag + "] Could not open " + filePath +
                    ". Using default config.\n");
        return false;
    }

    onLoad(jsonMgr->Get(cacheKey));
    return true;
}

/// <summary>
/// コールバックで構築した JSON データを指定パスへ保存する
/// </summary>
template <typename Func>
bool SaveConfig(const std::string& filePath,
                const std::string& logTag,
                Func&& onBuildJson) {
    JsonManager::json root = JsonManager::json::object();
    onBuildJson(root);

    if (JsonManager::GetInstance()->Save(filePath, root)) {
        Logger::Log("[" + logTag + "] Saved config to " + filePath + "\n");
        return true;
    }
    return false;
}

} // namespace JsonConfigHelper

} // namespace F9Engine
