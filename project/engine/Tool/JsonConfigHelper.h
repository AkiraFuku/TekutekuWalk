#pragma once
#include "JsonManager.h"
#include "Logger.h"
#include "Vector2.h"
#include "Vector3.h"
#include "Vector4.h"
#include <string>

namespace F9Engine {

/// <summary>
/// JsonManager を使った設定の読み込み・保存の定型処理を共通化するテンプレート群
/// </summary>
namespace JsonConfigHelper {

template <typename T>
void ReadValue(const JsonManager::json& obj, const char* key, T& outValue) {
    if (obj.contains(key)) {
        outValue = obj.value(key, outValue);
    }
}

inline void ReadVec2(const JsonManager::json& obj, const char* key, Vector2& outValue) {
    if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 2) {
        outValue = { obj[key][0].get<float>(), obj[key][1].get<float>() };
    }
}

inline void ReadVec3(const JsonManager::json& obj, const char* key, Vector3& outValue) {
    if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 3) {
        outValue = { obj[key][0].get<float>(), obj[key][1].get<float>(), obj[key][2].get<float>() };
    }
}

inline void ReadVec4(const JsonManager::json& obj, const char* key, Vector4& outValue) {
    if (obj.contains(key) && obj[key].is_array() && obj[key].size() >= 4) {
        outValue = { obj[key][0].get<float>(), obj[key][1].get<float>(), obj[key][2].get<float>(), obj[key][3].get<float>() };
    }
}

inline JsonManager::json ToJsonVec2(const Vector2& v) { return { v.x, v.y }; }
inline JsonManager::json ToJsonVec3(const Vector3& v) { return { v.x, v.y, v.z }; }
inline JsonManager::json ToJsonVec4(const Vector4& v) { return { v.x, v.y, v.z, v.w }; }

template <typename Func>
void ReadSection(const JsonManager::json& root, const char* sectionKey, Func&& onSection) {
    if (root.contains(sectionKey) && root[sectionKey].is_object()) {
        onSection(root[sectionKey]);
    }
}

/// <summary>
/// Load / Save を1つのバインド関数で両方実行する双方向 JSON バインダー
/// </summary>
class JsonBinder {
public:
    enum class Mode { Load, Save };

    JsonBinder(JsonManager::json& target, Mode mode) : j_(target), mode_(mode) {}
    bool IsLoading() const { return mode_ == Mode::Load; }
    bool IsSaving() const { return mode_ == Mode::Save; }
    JsonManager::json& Raw() { return j_; }

    template <typename T>
    void Field(const char* key, T& value) {
        if (mode_ == Mode::Load) {
            ReadValue(j_, key, value);
        } else {
            j_[key] = value;
        }
    }

    void Field(const char* key, Vector2& value) {
        if (mode_ == Mode::Load) {
            ReadVec2(j_, key, value);
        } else {
            j_[key] = ToJsonVec2(value);
        }
    }

    void Field(const char* key, Vector3& value) {
        if (mode_ == Mode::Load) {
            ReadVec3(j_, key, value);
        } else {
            j_[key] = ToJsonVec3(value);
        }
    }

    void Field(const char* key, Vector4& value) {
        if (mode_ == Mode::Load) {
            ReadVec4(j_, key, value);
        } else {
            j_[key] = ToJsonVec4(value);
        }
    }

    template <typename Func>
    void Section(const char* sectionKey, Func&& onSection) {
        if (mode_ == Mode::Load) {
            if (j_.contains(sectionKey) && j_[sectionKey].is_object()) {
                JsonBinder sub(j_[sectionKey], Mode::Load);
                onSection(sub);
            }
        } else {
            j_[sectionKey] = JsonManager::json::object();
            JsonBinder sub(j_[sectionKey], Mode::Save);
            onSection(sub);
        }
    }

private:
    JsonManager::json& j_;
    Mode mode_;
};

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

template <typename Func>
bool LoadSectionWithBinder(const std::string& cacheKey,
                           const std::string& filePath,
                           const char* sectionKey,
                           Func&& bindFn) {
    JsonManager* jsonMgr = JsonManager::GetInstance();
    if (!jsonMgr->Load(cacheKey, filePath)) {
        return false;
    }
    JsonManager::json root = jsonMgr->Get(cacheKey);
    if (!root.contains(sectionKey) || !root[sectionKey].is_object()) {
        return false;
    }
    JsonBinder binder(root[sectionKey], JsonBinder::Mode::Load);
    bindFn(binder);
    return true;
}

template <typename Func>
bool SaveSectionWithBinder(const std::string& cacheKey,
                           const std::string& filePath,
                           const char* sectionKey,
                           Func&& bindFn) {
    JsonManager* jsonMgr = JsonManager::GetInstance();
    JsonManager::json root = JsonManager::json::object();
    if (jsonMgr->Load(cacheKey, filePath)) {
        root = jsonMgr->Get(cacheKey);
    }
    root[sectionKey] = JsonManager::json::object();
    JsonBinder binder(root[sectionKey], JsonBinder::Mode::Save);
    bindFn(binder);
    return jsonMgr->Save(filePath, root);
}

} // namespace JsonConfigHelper

} // namespace F9Engine
