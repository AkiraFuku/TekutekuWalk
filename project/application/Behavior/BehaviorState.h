#pragma once
#include <memory>
#include <utility>

class Player;
class Enemy;
class ICommand;

// アクション（行動）の基底クラス
class IBehavior {
public:
    virtual ~IBehavior() = default;
    virtual const char* GetName() const = 0; // 追加
};

/// <summary>
/// 状態（State / Behavior）の保持・切り替え・更新を共通化するクラステンプレート
/// </summary>
template <typename Owner, typename StateInterface>
class StateHolder {
public:
    void Change(Owner* owner, std::unique_ptr<StateInterface> next) {
        if (current_) {
            current_->Finalize(owner);
        }
        current_ = std::move(next);
        if (current_) {
            current_->Initialize(owner);
        }
    }

    void Update(Owner* owner) {
        if (current_) {
            current_->Update(owner);
        }
    }

    void Clear(Owner* owner) {
        if (current_) {
            current_->Finalize(owner);
            current_.reset();
        }
    }

    StateInterface* Get() const { return current_.get(); }

    const char* GetName(const char* fallback = "None") const {
        return current_ ? current_->GetName() : fallback;
    }

    explicit operator bool() const { return current_ != nullptr; }

private:
    std::unique_ptr<StateInterface> current_ = nullptr;
};

