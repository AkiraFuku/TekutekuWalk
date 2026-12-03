#include "GameObject.h"
#include "Collider.h"

using namespace F9Engine;


GameObject::~GameObject() = default;

void GameObject::SetCollider(std::unique_ptr<Collider> collider)
{
    collider_ = std::move(collider);
}
