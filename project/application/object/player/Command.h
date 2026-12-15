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

// 型安全なコマンドダウンキャスト用トレイト＆テンプレート
template <typename TCommand>
struct CommandTraits;

template <> struct CommandTraits<MoveCommand>         { static constexpr CommandType kType = CommandType::Move; };
template <> struct CommandTraits<JumpCommand>         { static constexpr CommandType kType = CommandType::Jump; };
template <> struct CommandTraits<JumpHoldCommand>     { static constexpr CommandType kType = CommandType::JumpHold; };
template <> struct CommandTraits<AttackCommand>       { static constexpr CommandType kType = CommandType::Attack; };
template <> struct CommandTraits<AttackHoldCommand>   { static constexpr CommandType kType = CommandType::AttackHold; };
template <> struct CommandTraits<DropWeaponCommand>   { static constexpr CommandType kType = CommandType::DropWeapon; };
template <> struct CommandTraits<LockOnToggleCommand> { static constexpr CommandType kType = CommandType::LockOnToggle; };
template <> struct CommandTraits<ShootCommand>        { static constexpr CommandType kType = CommandType::Shoot; };
template <> struct CommandTraits<DashCommand>         { static constexpr CommandType kType = CommandType::Dash; };
template <> struct CommandTraits<SlideCommand>        { static constexpr CommandType kType = CommandType::Slide; };

template <typename TCommand>
const TCommand* CommandCast(const ICommand* command) {
    if (!command || command->GetType() != CommandTraits<TCommand>::kType) {
        return nullptr;
    }
    return static_cast<const TCommand*>(command);
}