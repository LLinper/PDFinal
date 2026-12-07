#include "core/Core.h"

namespace core {

// A placeholder world stays invalid until battle initialization is implemented.
World World::Create(const BattleConfig&, std::uint32_t) {
    return {};
}

bool World::IsValid() const {
    return valid_;
}

StepResult World::Step(const Command&) {
    return {StepCode::InternalError, 0, {}};
}

CardFace World::CardFaceDamage(ActorId, CardId) const {
    return {};
}

DamagePreview World::PreviewDamage(ActorId, CardId, ActorId) const {
    return {};
}

SupportPreview World::PreviewSupport(ActorId, CardId, ActorId, ActorId) const {
    return {};
}

const BattleState& World::State() const {
    return state_;
}

Snapshot World::Save() const {
    return {};
}

bool World::Load(const Snapshot&) {
    return false;
}

}  // namespace core
