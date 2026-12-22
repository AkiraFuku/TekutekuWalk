#include "GameObject.h"
#include "Collider.h"
#include "JsonConfigHelper.h"

using namespace F9Engine;

namespace {

struct GroundRayDefaults {
    float rayOffset = 1.0f;
    float minY = -10.0f;
    float kRayOffset = 2.0f;
};

const GroundRayDefaults& GetGroundRayDefaults() {
    static GroundRayDefaults sDefaults;
    static bool sLoaded = false;
    if (!sLoaded) {
        sLoaded = true;
        JsonConfigHelper::LoadConfig(
            "PhysicsConfig", "resources/config/physics.json", "Physics",
            [](const JsonManager::json& root) {
                JsonConfigHelper::ReadSection(
                    root, "groundRay", [](const JsonManager::json& s) {
                        JsonConfigHelper::ReadValue(s, "rayOffset", sDefaults.rayOffset);
                        JsonConfigHelper::ReadValue(s, "minY", sDefaults.minY);
                        JsonConfigHelper::ReadValue(s, "rayStartLift", sDefaults.kRayOffset);
                    });
            });
    }
    return sDefaults;
}

} // namespace

GroundRayParam::GroundRayParam() {
    const auto& defaults = GetGroundRayDefaults();
    rayOffset = defaults.rayOffset;
    minY = defaults.minY;
    kRayOffset = defaults.kRayOffset;
}

GameObject::~GameObject() = default;

void GameObject::SetCollider(std::unique_ptr<Collider> collider)
{
    collider_ = std::move(collider);
}
