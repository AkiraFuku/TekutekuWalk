#pragma once
#include <array>
#include <cstddef>
#include <utility>
#include <variant>
#include "Command.h"

using CommandVariant = std::variant<
    DashCommand,
    SlideCommand,
    MoveCommand,
    JumpCommand,
    JumpHoldCommand,
    AttackCommand,
    AttackHoldCommand,
    DropWeaponCommand,
    LockOnToggleCommand,
    ShootCommand
>;

// 固定長コマンドバッファ（毎フレームのヒープ確保ゼロ）
class CommandBuffer
{
public:
    static constexpr size_t kMaxCommands = 16;

    void Clear() { count_ = 0; }

    template <typename TCommand, typename... Args>
    void Emplace(Args&&... args)
    {
        if (count_ < kMaxCommands) {
            storage_[count_].emplace<TCommand>(std::forward<Args>(args)...);
            ++count_;
        }
    }

    size_t Size() const { return count_; }
    bool Empty() const { return count_ == 0; }

    ICommand* Get(size_t index)
    {
        return std::visit([](auto& cmd) -> ICommand* {
            return &cmd;
        }, storage_[index]);
    }

    const ICommand* Get(size_t index) const
    {
        return std::visit([](const auto& cmd) -> const ICommand* {
            return &cmd;
        }, storage_[index]);
    }

private:
    std::array<CommandVariant, kMaxCommands> storage_{};
    size_t count_ = 0;
};

class InputHandler
{
public:
    // 毎フレームの入力をチェックし、再利用バッファの参照を返す（動的メモリ確保なし）
    CommandBuffer& HandleInput();

private:
    CommandBuffer commandBuffer_{};
};
