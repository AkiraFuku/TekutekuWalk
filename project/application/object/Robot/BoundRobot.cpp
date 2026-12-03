#include "BoundRobot.h"
#include "Player.h"

using namespace F9Engine;


BoundRobot::BoundRobot() {}
BoundRobot::~BoundRobot() = default;

std::shared_ptr<IPlayerFactory> BoundRobot::CreatePlayerFactory() {
    return nullptr;
}
