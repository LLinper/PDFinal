#pragma once

#include "core/Core.h"

namespace core {

// Private entry points for the five battle modules. Implementations are deferred.
class DeckOps {
public:
    static void Draw(ActorState&, std::uint8_t count);
};

class DamageResolver {
public:
    static DamagePreview Preview(const ActorState& attacker, const ActorState& target,
                                 const EffectDef& effect);
};

class TurnEngine {
public:
    static void Advance(BattleState&);
};

class EnemyAI {
public:
    static void UpdateIntent(BattleState&, ActorId enemy);
};

class EffectResolver {
public:
    static void Apply(BattleState&, ActorId source, ActorId target, const EffectDef&);
};

}  // namespace core
