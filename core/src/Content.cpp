#include "core/Core.h"

#include <iterator>

namespace core {

// Each table has one storage entry so its array has a legal nonzero size.
// Only indices below the corresponding count represent real content.
constexpr CardDef kCards[] = {
    //0~7 战士
    {0,1,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,0,100}},1,"打击"},
    {1,1,0,{{EffectVerb::Shield,TargetKind::Self,DamageKind::Phys,0,150}},1,"铁壁"},
    {2,2,0,{{EffectVerb::Damage,TargetKind::AllEnemies,DamageKind::Phys,0,60}},1,"横扫"},
    {3,2,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,0,100},
            {EffectVerb::Vulnerable,TargetKind::SingleEnemy,DamageKind::None,1,0,StatusId::Vulnerable}},2,"破甲"},
    {4,3,50,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,0,80}},1,"血袭"},
    {5,1,0,{{EffectVerb::Energy,TargetKind::Self,DamageKind::None,2,0}},1,"蓄能"},
    {6,1,0,{{EffectVerb::Draw,TargetKind::Self,DamageKind::None,2,0}},1,"磨刀"},
    {7,2,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,0,150}},1,"重压"},

    //8~15 法师
    {8,1,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,0,100}},1,"火花"},
    {9,1,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,0,100},
            {EffectVerb::Poison,TargetKind::SingleEnemy,DamageKind::None,2,0,StatusId::Poison},
            {EffectVerb::Vulnerable,TargetKind::SingleEnemy,DamageKind::None,1,0,StatusId::Vulnerable}},3,"毒击"},
    {10,2,0,{{EffectVerb::Damage,TargetKind::AllEnemies,DamageKind::Magic,0,40},
             {EffectVerb::Poison,TargetKind::AllEnemies,DamageKind::None,1,0,StatusId::Poison}},2,"毒雾"},
    {11,1,0,{{EffectVerb::Shield,TargetKind::Self,DamageKind::Phys,0,150}},1,"护盾术"},
    {12,1,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,0,80},
             {EffectVerb::Vulnerable,TargetKind::SingleEnemy,DamageKind::None,1,0,StatusId::Vulnerable}},2,"冰封"},
    {13,1,0,{{EffectVerb::Draw,TargetKind::Self,DamageKind::None,2,0}},1,"抽牌"},
    {14,1,0,{{EffectVerb::Energy,TargetKind::Self,DamageKind::None,2,0}},1,"蓄能"},
    {15,2,50,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,0,80}},1,"秘术吸血"},

    //16~23 修女
    {16,1,0,{{EffectVerb::Heal,TargetKind::SingleAlly,DamageKind::None,6,0}},1,"治愈"},
    {17,2,0,{{EffectVerb::Heal,TargetKind::AllAllies,DamageKind::None,4,0}},1,"群愈"},
    {18,1,0,{{EffectVerb::Shield,TargetKind::SingleAlly,DamageKind::Phys,0,100}},1,"圣盾"},
    {19,1,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,0,80}},1,"惩戒"},
    {20,1,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,0,100},
             {EffectVerb::Poison,TargetKind::SingleEnemy,DamageKind::None,2,0,StatusId::Poison}},2,"毒击"},
    {21,1,0,{{EffectVerb::Regen,TargetKind::SingleAlly,DamageKind::None,2,0,StatusId::Regen}},1,"祈祷"},
    {22,1,0,{{EffectVerb::Draw,TargetKind::Self,DamageKind::None,2,0}},1,"抽牌"},
    {23,1,0,{{EffectVerb::Energy,TargetKind::Self,DamageKind::None,2,0}},1,"蓄能"},

    //24~31 守卫
    {24,1,0,{{EffectVerb::Shield,TargetKind::Self,DamageKind::Phys,0,150}},1,"防御"},
    {25,1,0,{{EffectVerb::Shield,TargetKind::SingleAlly,DamageKind::Phys,0,100}},1,"护壁"},
    {26,1,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,0,100}},1,"打击"},
    {27,1,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,0,80},
             {EffectVerb::Shield,TargetKind::Self,DamageKind::Phys,0,50}},2,"盾击"},
    {28,2,0,{{EffectVerb::Damage,TargetKind::AllEnemies,DamageKind::Phys,0,60}},1,"横扫"},
    {29,1,0,{{EffectVerb::Draw,TargetKind::Self,DamageKind::None,2,0}},1,"抽牌"},
    {30,1,0,{{EffectVerb::Energy,TargetKind::Self,DamageKind::None,2,0}},1,"蓄能"},
    {31,2,0,{{EffectVerb::Shield,TargetKind::AllAllies,DamageKind::Phys,0,50}},1,"坚守"},

    // 32~35 K2b：各职业新增奖励牌，不进入初始牌组
    {32,1,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,0,125},
             {EffectVerb::Shield,TargetKind::Self,DamageKind::Phys,0,75}},2,"破阵斩"},
    {33,1,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,0,60},
             {EffectVerb::Shield,TargetKind::Self,DamageKind::None,4,0}},2,"寒星"},
    {34,1,0,{{EffectVerb::Damage,TargetKind::AllEnemies,DamageKind::Magic,0,75},
             {EffectVerb::Heal,TargetKind::Self,DamageKind::None,3,0}},2,"晨曦"},
    {35,1,0,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,0,150},
             {EffectVerb::Shield,TargetKind::Self,DamageKind::Phys,0,100}},2,"反攻"}
};


constexpr RelicDef kRelics[] = {
    {0,RelicTiming::Passive,RelicObtain::Initial,{EffectVerb::DamageBonus,TargetKind::Self,DamageKind::None,2,0},"战意"},
    {1,RelicTiming::BattleStart,RelicObtain::Treasure,{EffectVerb::Shield,TargetKind::Self,DamageKind::None,5,0},"铁誓"},
    {2,RelicTiming::CardPlayed,RelicObtain::Treasure,{EffectVerb::Shield,TargetKind::Self,DamageKind::None,1,0},"连击"},
    {3,RelicTiming::TurnEnd,RelicObtain::Treasure,{EffectVerb::Damage,TargetKind::AllEnemies,DamageKind::Phys,3,0},"余烬"},
    {4,RelicTiming::TurnEnd,RelicObtain::Treasure,{EffectVerb::Heal,TargetKind::Self,DamageKind::None,1,0},"旧炉芯"},
    {5,RelicTiming::TurnEnd,RelicObtain::Treasure,{EffectVerb::Poison,TargetKind::AllEnemies,DamageKind::None,1,0,StatusId::Poison},"荆棘环"}
};

constexpr CharacterDef kCharacters[] = {
    // 战士
    {0,70,8,6,2,0,0,0,{0,1,2,3,4,5,6,7,32},9,{0,0,0,0,0,1,1,1,3,6},10,"战士"},

    // 法师
    {1,70,6,10,0,2,0,0,{8,9,10,11,12,13,14,15,33},9,{8,8,8,8,9,10,11,11,12,14},10,"法师"},

    // 修女
    {2,70,5,8,0,0,2,0,{16,17,18,19,20,21,22,23,34},9, {16,16,16,17,18,18,19,19,20,22},10,"修女"},

    // 守卫
    {3,70,6,5,0,0,0,3,{24,25,26,27,28,29,30,31,35},9,{24,24,24,25,25,26,26,26,26,29},10,"守卫"}
};

constexpr IntentDef kIntents[] = {
    // 山贼 A（0-2）
    {0,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,12,0}},1,"直击"},
    {1,TargetKind::Self,{{EffectVerb::Shield,TargetKind::Self,DamageKind::None,8,0}},1,"戒备"},
    {2,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,6,0}},1,"术击"},

    // 重甲兵 C（3-5）
    {3,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,7,0}},1,"锤击"},
    {4,TargetKind::Self,{{EffectVerb::Shield,TargetKind::Self,DamageKind::None,6,0}},1,"举盾"},
    {5,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,13,0}},1,"重锤"},

    // 首领第一阶段（6-8）
    {6,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,18,0}},1,"重击"},
    {7,TargetKind::AllEnemies,{{EffectVerb::Damage,TargetKind::AllEnemies,DamageKind::Phys,10,0}},1,"群袭"},
    {8,TargetKind::Self,{{EffectVerb::Shield,TargetKind::Self,DamageKind::None,14,0}},1,"铁壁"},

    // 首领第二阶段（9-11）
    {9,TargetKind::AllEnemies,{{EffectVerb::Damage,TargetKind::AllEnemies,DamageKind::Phys,12,0}},1,"群袭"},
    {10,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,9,0}},1,"腐蚀"},
    {11,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,22,0}},1,"处决"},

    // 术士（12-13）
    {12,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,6,0}},1,"暗术"},
    {13,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,12,0}},1,"咒击"},

    // 术士（虚弱）（14-15）
    {14,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,4,0}},1,"微弱暗术"},
    {15,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Magic,5,0}},1,"微弱咒击"},

    // 甲虫（16-17）
    {16,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,3,0}},1,"啃咬"},
    {17,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,4,0}},1,"突刺"},

    // 小Boss（18-22）
    {18,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,8,0}},1,"强击"},
    {19,TargetKind::Self,{{EffectVerb::Shield,TargetKind::Self,DamageKind::None,8,0}},1,"护身"},
    {20,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,14,0}},1,"猛击"},
    {21,TargetKind::AllEnemies,{{EffectVerb::Damage,TargetKind::AllEnemies,DamageKind::Phys,7,0}},1,"震荡"},
    {22,TargetKind::SingleEnemy,{{EffectVerb::Damage,TargetKind::SingleEnemy,DamageKind::Phys,10,0}},1,"追击"},
};

constexpr EnemyDef kEnemies[] = {
    {0,46,{0,1,2},3,0,0,0,"山贼"},
    {1,50,{3,4,5},3,0,0,0,"重甲兵"},
    {2,180,{6,7,8,9,10,11},3,50,3,3,"首领"},
    {3,42,{12,13},2,0,0,0,"术士"},
    {4,22,{14,15},2,0,0,0,"术士（虚弱）"},
    {5,16,{16,17},2,0,0,0,"甲虫"},
    {6,78,{18,19,20,21,22},3,50,3,2,"小Boss"}
};

constexpr std::uint16_t kCardCount = static_cast<uint16_t>(std::size(kCards));
constexpr std::uint16_t kRelicCount = static_cast<uint16_t>(std::size(kRelics));
constexpr std::uint8_t kCharacterCount = static_cast<uint8_t>(std::size(kCharacters));
constexpr std::uint16_t kIntentCount = static_cast<uint16_t>(std::size(kIntents));
constexpr std::uint16_t kEnemyCount = static_cast<uint16_t>(std::size(kEnemies));

static_assert(kCardCount <= kMaxCardDefs && kCardCount <= std::size(kCards));
static_assert(kRelicCount <= kMaxRelicDefs && kRelicCount <= std::size(kRelics));
static_assert(kCharacterCount <= kMaxCharacterDefs && kCharacterCount <= std::size(kCharacters));
static_assert(kIntentCount <= kMaxIntentDefs && kIntentCount <= std::size(kIntents));
static_assert(kEnemyCount <= kMaxEnemyDefs && kEnemyCount <= std::size(kEnemies));

//辅助函数，检查EffectDef中的正确性
static const char* ValidateEffect(const EffectDef& effect){

    // 检查枚举值是否合法
    if(effect.verb>EffectVerb::DamageBonus)
        return "Invalid effect verb.";

    if(effect.target>TargetKind::AllAllies)
        return "Invalid effect target.";

    if(effect.kind>DamageKind::Magic)
        return "Invalid damage kind.";

    // 百分比不能为负数
    if(effect.pct<0)
        return "Invalid effect percentage.";

    // 根据不同效果类型分别检查参数
    switch(effect.verb){
    //Damage伤害
    case EffectVerb::Damage:
    //伤害必须存在明确的伤害类型
        if(effect.kind==DamageKind::None)
            return "Damage kind is missing.";
        //根据倍率判断基础伤害来源，不能同时为0或小于0
        if(effect.pct==0 && effect.amount<=0)
            return "Invalid damage amount.";
        break;

    case EffectVerb::Shield:
        if(effect.pct==0 && effect.amount<=0)
            return "Invalid shield amount.";
        if(effect.pct>0 && effect.kind!=DamageKind::Phys)
            return "Invalid shield scaling kind.";
        break;

    case EffectVerb::Heal:
    case EffectVerb::Draw:
    //Heal和Draw效果逻辑相似，检查逻辑可以统一
        if(effect.amount<=0 || effect.pct!=0 ||
           effect.kind!=DamageKind::None)
            return "Invalid heal or draw effect.";
        break;

    case EffectVerb::Energy:
    //能量允许负数，但不出现0
        if(effect.amount==0 || effect.pct!=0 ||
           effect.kind!=DamageKind::None)
            return "Invalid energy effect.";
        break;

    ////verb中的状态和status的状态要相同
    case EffectVerb::Poison:
        if(effect.amount<=0 || effect.pct!=0 ||
           effect.kind!=DamageKind::None ||
           effect.status!=StatusId::Poison)
            return "Invalid poison effect.";
        break;

    case EffectVerb::Vulnerable:
        if(effect.amount<=0 || effect.pct!=0 ||
           effect.kind!=DamageKind::None ||
           effect.status!=StatusId::Vulnerable)
            return "Invalid vulnerable effect.";
        break;

    case EffectVerb::Regen:
        if(effect.amount<=0 || effect.pct!=0 ||
           effect.kind!=DamageKind::None ||
           effect.status!=StatusId::Regen)
            return "Invalid regen effect.";
        break;

    case EffectVerb::DamageBonus:
        if(effect.amount<=0 || effect.pct!=0 ||
           effect.target!=TargetKind::Self)
            return "Invalid damage bonus effect.";
        break;

    default:
        return "Unknown effect verb.";
    }

    return nullptr;
}


const char* ValidateContent(){

    // 1. 检查五张内容表的数量
    if(kCardCount!=std::size(kCards))
        return "Invalid card count.";

    if(kRelicCount!=std::size(kRelics))
        return "Invalid relic count.";

    if(kCharacterCount!=std::size(kCharacters))
        return "Invalid character count.";

    if(kIntentCount!=std::size(kIntents))
        return "Invalid intent count.";

    if(kEnemyCount!=std::size(kEnemies))
        return "Invalid enemy count.";


    // 2. 检查卡牌
    for(std::size_t i=0;i<kCardCount;i++){

        const CardDef& card=kCards[i];

        //下标不匹配
        if(card.id!=i)
            return "Card ID mismatch.";

        if(card.cost>5)
            return "Invalid card cost.";

        if(card.lifestealPct<0 || card.lifestealPct>100)
            return "Invalid lifesteal percentage.";

        if(card.effectCount==0 ||
           card.effectCount>kMaxEffectsPerCard)
            return "Invalid card effect count.";

        if(card.name==nullptr || card.name[0]=='\0')
            return "Invalid card name.";

        //作用对象不能冲突
        bool singleEnemy=false;
        bool singleAlly=false;

        for(std::size_t j=0;j<card.effectCount;j++){

            const EffectDef& effect=card.effects[j];

            const char* error=ValidateEffect(effect);
            if(error!=nullptr)
                return error;

            if(effect.verb==EffectVerb::DamageBonus)
                return "DamageBonus is not allowed on cards.";

            if(effect.target==TargetKind::SingleEnemy)
                singleEnemy=true;

            if(effect.target==TargetKind::SingleAlly)
                singleAlly=true;
        }

        if(singleEnemy && singleAlly)
            return "Conflicting card target kinds.";

        if(card.lifestealPct>0 && !IsAttackCard(card))
            return "Lifesteal card has no damage effect.";
    }


    // 3. 检查遗物
    int initialCount=0;
    int treasureCount=0;

    for(std::size_t i=0;i<kRelicCount;i++){

        const RelicDef& relic=kRelics[i];

        //下标不匹配
        if(relic.id!=i)
            return "Relic ID mismatch.";

        if(relic.timing>RelicTiming::Passive)
            return "Invalid relic timing.";

        //名字为空
        if(relic.name==nullptr || relic.name[0]=='\0')
            return "Invalid relic name.";

        if(relic.obtain==RelicObtain::Initial)
            initialCount++;
        else if(relic.obtain==RelicObtain::Treasure)
            treasureCount++;
        else
            return "Invalid relic obtain type.";

        const char* error=ValidateEffect(relic.effect);
        if(error!=nullptr)
            return error;

        if(relic.effect.verb==EffectVerb::DamageBonus &&
           relic.timing!=RelicTiming::Passive)
            return "DamageBonus relic must be passive.";

        if(relic.timing==RelicTiming::Passive &&
           relic.effect.verb!=EffectVerb::DamageBonus)
            return "Invalid passive relic effect.";
    }

    if(initialCount!=1 || treasureCount<kMaxRewardChoices)
        return "Invalid relic obtain counts.";


    // 4. 检查角色
    for(std::size_t i=0;i<kCharacterCount;i++){

        const CharacterDef& character=kCharacters[i];

        if(character.id!=i)
            return "Character ID mismatch.";

        if(character.maxHp<=0)
            return "Invalid character max HP.";

        if(character.atkPhys<0 || character.atkMagic<0)
            return "Invalid character attack.";

        if(character.bonusPhys<0 || character.bonusMagic<0 ||
           character.healBonus<0 || character.turnStartShield<0)
            return "Invalid character bonus.";

        if(character.name==nullptr || character.name[0]=='\0')
            return "Invalid character name.";

        if(character.poolCount<kMaxRewardChoices ||
           character.poolCount>kMaxPoolCards)
            return "Invalid character pool count.";

        if(character.starterCount!=10 ||
           character.starterCount>kMaxStarterCards)
            return "Invalid starter deck count.";

        // 检查卡池中的卡牌ID及重复情况
        for(std::size_t j=0;j<character.poolCount;j++){

            if(character.pool[j]>=kCardCount)
                return "Invalid card ID in character pool.";

            for(std::size_t k=0;k<j;k++){

                //卡池中不能重复出现
                if(character.pool[j]==character.pool[k])
                    return "Duplicate card in character pool.";
            }
        }

        // 检查初始牌组
        for(std::size_t j=0;j<character.starterCount;j++){

            if(character.starterDeck[j]>=kCardCount)
                return "Invalid card ID in starter deck.";

            bool found=false;

            for(std::size_t k=0;k<character.poolCount;k++){

                if(character.starterDeck[j]==character.pool[k]){
                    found=true;
                    break;
                }
            }

            if(!found)
                return "Starter card not in character pool.";
        }
    }


    // 5. 检查敌人招式
    for(std::size_t i=0;i<kIntentCount;i++){

        const IntentDef& intent=kIntents[i];

        if(intent.id!=i)
            return "Intent ID mismatch.";

        if(intent.target>TargetKind::AllAllies)
            return "Invalid intent target.";

        if(intent.effectCount==0 ||
           intent.effectCount>kMaxEffectsPerIntent)
            return "Invalid intent effect count.";

        if(intent.name==nullptr || intent.name[0]=='\0')
            return "Invalid intent name.";

        for(std::size_t j=0;j<intent.effectCount;j++){

            const EffectDef& effect=intent.effects[j];

            const char* error=ValidateEffect(effect);
            if(error!=nullptr)
                return error;

            if(effect.verb==EffectVerb::DamageBonus)
                return "DamageBonus is not allowed on intents.";

            if((effect.target==TargetKind::SingleEnemy ||
                effect.target==TargetKind::SingleAlly) &&
                effect.target!=intent.target)
                return "Intent target mismatch.";
        }
    }


    // 6. 检查敌人
    for(std::size_t i=0;i<kEnemyCount;i++){

        const EnemyDef& enemy=kEnemies[i];

        if(enemy.id!=i)
            return "Enemy ID mismatch.";

        if(enemy.maxHp<=0)
            return "Invalid enemy max HP.";

        if(enemy.name==nullptr || enemy.name[0]=='\0')
            return "Invalid enemy name.";

        if(enemy.intentCount==0 ||
           enemy.intentCount>kMaxIntentsPerEnemy)
            return "Invalid enemy intent count.";

        if(enemy.phaseHpPct<0 || enemy.phaseHpPct>100)
            return "Invalid enemy phase percentage.";

        // 检查第一阶段招式
        for(std::size_t j=0;j<enemy.intentCount;j++){

            if(enemy.intents[j]>=kIntentCount)
                return "Invalid first-phase intent ID.";
        }

        //只有第一阶段的敌人
        if(enemy.phaseHpPct==0){
            //不能出现第二阶段招式起始下标不为零的情况
            if(enemy.phaseIntentFrom!=0 || enemy.phaseIntentCount!=0)
                return "Invalid single-phase enemy.";
        }
        else{
            // 二阶段起点紧跟一阶段，长度大于0，总长不超过容量
            // 依据 docs/01 §10
            if(enemy.phaseIntentCount==0 ||
               enemy.phaseIntentFrom!=enemy.intentCount ||
               static_cast<std::size_t>(enemy.phaseIntentFrom)+
               enemy.phaseIntentCount>kMaxIntentsPerEnemy)
                return "Invalid second-phase intent range.";

            // 检查第二阶段招式ID
            for(std::size_t j=enemy.phaseIntentFrom;
                j<static_cast<std::size_t>(enemy.phaseIntentFrom)+
                enemy.phaseIntentCount;j++){
                if(enemy.intents[j]>=kIntentCount)
                    return "Invalid second-phase intent ID.";
            }
        }
    }


    // 7. 所有检查通过
    return nullptr;
}


}  // namespace core
