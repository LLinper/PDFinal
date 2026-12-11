#include "BattleModules.h"

namespace core {

// TODO: 八步伤害第 1～7 步，纯函数，不写事件、不改入参。
DamageResult DamageResolver::Compute(const ActorState&, const ActorState&, const EffectDef&) {
    return {};
}

}  // namespace core
