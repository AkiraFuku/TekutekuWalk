#pragma once
#include "Scene.h"
#include "AbstractSceneFactory.h"
#include <memory>
#include "Singleton.h"

namespace F9Engine {

class SceneManager : public Singleton<SceneManager>
{
protected:
    // コンストラクタ・デストラクタをprotectedにする
    SceneManager() = default;
    ~SceneManager() override;

public:
    friend class Singleton<SceneManager>;
    friend struct std::default_delete<SceneManager>;
    // 終了処理（インスタンスの破棄）
    void Finalize();


    void Update();
    void Draw();
    void DrawDebugView();

    void SetSceneFactory(AbstractSceneFactory* sceneFactory) {
        sceneFactory_ = sceneFactory;
    }
    void ChangeScene(const std::string& sceneName);
    Scene* GetCurrentScene() const { return scene_.get(); }
    /// <summary>
    /// 直前の Update でシーン切り替え（ロード）が行われたかを取得しフラグを消費する
    /// </summary>
    bool ConsumeSceneChanged();
private:
    std::unique_ptr<Scene> scene_ = nullptr;
    std::unique_ptr<Scene> nextScene_ = nullptr;
    bool sceneChangedThisStep_ = false;

    AbstractSceneFactory* sceneFactory_ = nullptr;

};

} // namespace F9Engine
