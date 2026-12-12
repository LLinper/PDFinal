#include "BattleModules.h"

namespace core {

// TODO: 八步伤害第 1～7 步，纯函数，不写事件、不改入参。
DamageResult DamageResolver::Compute(const ActorState& attacker, const ActorState& target, const EffectDef& effect) {
    
    DamageResult result{};
//1.效果不是伤害，返回默认值
    if(effect.verb!=EffectVerb::Damage){
        return result;
    }
        

//2.base计算
    std::int32_t base=0;
    if(attacker.kind==ActorKind::Enemy){
        base=effect.amount;
    }

    else{
        if(effect.pct>0){
            if(effect.kind==DamageKind::Phys){
                base=attacker.atkPhys*effect.pct/100;
            }
            else if(effect.kind==DamageKind::Magic){
                base=attacker.atkMagic*effect.pct/100;
            }
        }
        else{
            base=effect.amount;
        }
    }

//3.bonus计算
    std::int32_t bonus=0;
    if(attacker.kind==ActorKind::Player){
        const CharacterDef& character = kCharacters[attacker.characterId];
        if (effect.kind == DamageKind::Phys)
            bonus += character.bonusPhys;
        else if (effect.kind == DamageKind::Magic)
            bonus += character.bonusMagic;
        for (std::uint8_t i = 0; i < attacker.relicCount; ++i)
        {
            // 获取当前遗物
            const RelicDef& relic = kRelics[attacker.relics[i]];
            // 判断是否为 Passive
            // 判断是否为 DamageBonus
            if(relic.timing==RelicTiming::Passive&&relic.effect.verb==EffectVerb::DamageBonus)
                // 满足条件后累加 amount    
                bonus+=relic.effect.amount;
        }
    }

//4.amount计算
    std::int32_t amount=0;
    amount=base+bonus;

//5.脆弱倍数放大
    if(target.status[static_cast<std::size_t>(StatusId::Vulnerable)].layers>0){
         amount = static_cast<std::int32_t>(static_cast<std::int64_t>(amount) * 150 / 100);
    }
    if(amount<=0)
        amount=0;

//6.护盾吸收
    std::int32_t shieldAbsorbed=0;
    if(target.shield<amount){
        shieldAbsorbed=target.shield;
    }
    else{
        shieldAbsorbed=amount;
    }

//7.实际掉血
    std::int32_t hpLost=0;
    if(amount-shieldAbsorbed<target.hp){
        hpLost=amount-shieldAbsorbed;
    }
    else{
        hpLost=target.hp;
    }

//8.返回
    result.base = static_cast<std::int16_t>(base);
    result.bonus = static_cast<std::int16_t>(bonus);
    result.amount = static_cast<std::int16_t>(amount);
    result.shieldAbsorbed = static_cast<std::int16_t>(shieldAbsorbed);
    result.hpLost = static_cast<std::int16_t>(hpLost);
    result.lethal = hpLost >= target.hp;
    result.valid=true;
    return result;
}

}  // namespace core
