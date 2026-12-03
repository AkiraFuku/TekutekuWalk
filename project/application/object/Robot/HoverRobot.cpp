#include "HoverRobot.h"
#include "IPlayerFactory.h"
#include "Player.h"

using namespace F9Engine;


HoverRobot::HoverRobot() {}
HoverRobot::~HoverRobot() = default;

std::shared_ptr<IPlayerFactory> HoverRobot::CreatePlayerFactory() {
    return nullptr;
}
