#include "ShieldRobot.h"
#include "IPlayerFactory.h"
#include "Player.h"

using namespace F9Engine;


ShieldRobot::ShieldRobot() {}
ShieldRobot::~ShieldRobot() = default;

std::shared_ptr<IPlayerFactory> ShieldRobot::CreatePlayerFactory() {
    return nullptr;
}
