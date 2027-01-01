#pragma once
#include<Windows.h>
#include<filesystem>
#include<strsafe.h>
#include<dbghelp.h>
#pragma comment(lib,"Dbghelp.lib")
#pragma comment(lib,"dxguid.lib")
#include <memory>
#include <chrono>
#include"D3DResourceLeakChecker.h"//フレームワークに移植


#include "DXCommon.h"//フレームワークに移植

#include "AbstractSceneFactory.h"

namespace F9Engine {

class Framework
{
public:
    virtual ~Framework() = default;
    virtual void Initialize();
    virtual void Finalize();
    virtual void Update();
    virtual void FixedUpdate() {}
    virtual void PostUpdate();
    virtual void PreDraw();
    virtual void Draw() = 0;
    bool IsEnd() {
        return endRequest_;
    }
    void Run();

    void RequestEnd() {
        endRequest_ = true;
    }

    AbstractSceneFactory* GetSceneFactory() {
        return sceneFactory;
    }

private:
    bool endRequest_ = false;

    std::unique_ptr<D3DResourceLeakChecker> LeakCheck;  // スタック変数から動的割り当てに変更
    
    /*std::unique_ptr<DXCommon> dxCommon;*/
  

    AbstractSceneFactory* sceneFactory = nullptr;

    // 固定タイムステップ制御用
    std::chrono::steady_clock::time_point lastFrameTime_{};
    double accumulator_ = 0.0;
    bool isFirstFrame_ = true;
};

} // namespace F9Engine
