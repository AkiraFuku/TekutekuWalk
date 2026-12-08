// Command.h
#pragma once
#include "Vector2.h"

enum class CommandType {
    Move,
    Jump,
    JumpHold,
    Attack,
    AttackHold,
    Shoot,
    Dash,
    Slide,
    DropWeapon,
    LockOnToggle,
};

class ICommand {
public:
    virtual ~ICommand() = default;
    virtual CommandType GetType() const = 0;
};

class MoveCommand : public ICommand {
public:
    MoveCommand(float speed) : speed_(speed) {}
    CommandType GetType() const override { return CommandType::Move; }
    float GetSpeed() const { return speed_; }
private:
    float speed_;
};

class JumpCommand : public ICommand {
public:
    CommandType GetType() const override { return CommandType::Jump; }
};

class JumpHoldCommand : public ICommand {
public:
    CommandType GetType() const override { return CommandType::JumpHold; }
};

class AttackCommand : public ICommand {
public:
    CommandType GetType() const override { return CommandType::Attack; }
};

class AttackHoldCommand : public ICommand {
public:
    CommandType GetType() const override { return CommandType::AttackHold; }
};

class DropWeaponCommand : public ICommand {
public:
    CommandType GetType() const override { return CommandType::DropWeapon; }
};

class LockOnToggleCommand : public ICommand {
public:
    CommandType GetType() const override { return CommandType::LockOnToggle; }
};

class ShootCommand : public ICommand {
public:
    CommandType GetType() const override { return CommandType::Shoot; }
};

class DashCommand : public ICommand {
public:
    CommandType GetType() const override { return CommandType::Dash; }
};

class SlideCommand : public ICommand {
public:
    explicit SlideCommand(int inputDir = 0) : inputDir_(inputDir) {}
    CommandType GetType() const override { return CommandType::Slide; }
    int GetInputDir() const { return inputDir_; }
private:
    int inputDir_ = 0;
};