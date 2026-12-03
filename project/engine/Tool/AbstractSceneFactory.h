#pragma once

#include"Scene.h"
#include <string>
#include <memory>

namespace F9Engine {

class AbstractSceneFactory{

    public:
    virtual ~AbstractSceneFactory() = default;
   virtual std::unique_ptr<Scene> CreateScene(const std::string& sceneName) = 0;
};

} // namespace F9Engine
