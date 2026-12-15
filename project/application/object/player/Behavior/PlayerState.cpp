#include "PlayerState.h"
#include "Player.h"

using namespace F9Engine;


void IPlayerState::Initialize(Player* player) {
    if (factory_) {
        // Factory からそれぞれの Action を組み立て
        moveAction_ = factory_->CreateMoveAction();
        jumpAction_ = factory_->CreateJumpAction();
        attackAction_ = factory_->CreateAttackAction();
        shootAction_ = factory_->CreateShootAction();

        // 初期 Behavior を Factory から作成してセット
        ChangeBehavior(player, factory_->CreateBehavior(BehaviorType::Root));
    }
}

void IPlayerState::Update(Player* player) {
    behaviorHolder_.Update(player);
}

void IPlayerState::Finalize(Player* player) {
    behaviorHolder_.Clear(player);
}

void IPlayerState::HandleInput(Player* player, ICommand* command) {
    if (IPlayerBehavior* behavior = behaviorHolder_.Get()) {
        behavior->HandleInput(player, command);
    }
}

void IPlayerState::ChangeBehavior(Player* player, std::unique_ptr<IPlayerBehavior> next) {
    if (!factory_) return;
    behaviorHolder_.Change(player, std::move(next));
}