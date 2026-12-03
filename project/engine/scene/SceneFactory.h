#pragma once
#include "AbstractSceneFactory.h"

namespace F9Engine {

class SceneFactory :public AbstractSceneFactory
{

public:
    std::unique_ptr<Scene> CreateScene(const std::string& sceneName) override;
};

} // namespace F9Engine
