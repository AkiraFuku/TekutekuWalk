#pragma once
namespace F9Engine { class Scene; }

class Phase
{
public:

    virtual ~Phase() = default;  // ← 仮想デストラクタを追加

    virtual  void Initialize(F9Engine::Scene* scene){};
    virtual  void Update(F9Engine::Scene* scene) {};
    virtual  void Draw(F9Engine::Scene* scene) {};
    virtual  void Finalize(F9Engine::Scene* scene) {};

};

