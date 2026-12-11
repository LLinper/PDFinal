#include "BattleModules.h"

namespace core {

// TODO: 护盾 / 治疗 / 能量 / 抽牌 / 状态，每次结算后判终局。
void EffectResolver::Apply(BattleState&, ActorId, ActorId, const EffectDef&, StepResult&,
                           std::int8_t) {}

// TODO: 与 Apply 共用同一段计算，数字必须逐字段相等。
SupportPreview EffectResolver::PreviewSupport(const BattleState&, ActorId, const CardDef&,
                                              ActorId, ActorId) {
    return {};
}

}  // namespace core
