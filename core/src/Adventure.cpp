#include "core/Core.h"

namespace core {

// A placeholder adventure stays invalid until run initialization is implemented.
Adventure Adventure::Create(std::uint8_t, std::uint32_t) {
    return {};
}

bool Adventure::IsValid() const {
    return valid_;
}

RunResult Adventure::EnterNode(std::uint8_t) {
    return {RunCode::InternalError};
}

BattleConfig Adventure::MakeBattleConfig() const {
    return {};
}

RunResult Adventure::ApplyBattleResult(const BattleState&) {
    return {RunCode::InternalError};
}

RunResult Adventure::ChooseReward(std::uint8_t) {
    return {RunCode::InternalError};
}

const RunState& Adventure::State() const {
    return state_;
}

RunSnapshot Adventure::Save() const {
    return {};
}

bool Adventure::Load(const RunSnapshot&) {
    return false;
}

}  // namespace core
