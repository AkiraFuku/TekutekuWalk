#include "GameEngine.h"
#include "PrimitiveDrawer.h"
#include "OffScreen.h"
#include "Fade.h"
#include "EditorManager.h"
#include <cstdint>

namespace F9Engine {

void GameEngine::Initialize() {

    Framework::Initialize();



    sceneFactory_ = std::make_unique< SceneFactory>();


    SceneManager::GetInstance()->SetSceneFactory(sceneFactory_.get());

    Fade::GetInstance()->Initialize();
    //   SceneManager::GetInstance()->ChangeScene("GameScene");
    SceneManager::GetInstance()->ChangeScene("TitleScene");
    PrimitiveDrawer::GetInstance()->Initialize();
    OffScreen::GetInstance()->SetEffectFlags(
        PostEffectFlag::DepthOutline
    );
};
void GameEngine::Finalize() {
    SceneManager::GetInstance()->Finalize();

    Framework::Finalize();
};
void GameEngine::Update() {
    Framework::Update();
}
void GameEngine::FixedUpdate() {
    SceneManager::GetInstance()->Update();
    Scene* curScene = SceneManager::GetInstance()->GetCurrentScene();
    if (!curScene || !curScene->IsGameTimeStopped()) {
        Fade::GetInstance()->Update();
    }
}
void GameEngine::PreDraw()
{
    Framework::PreDraw();
}
;
void GameEngine::Draw() {

    SceneManager::GetInstance()->Draw();

    Framework::Draw();
    ///


}

} // namespace F9Engine
