
#include "core/Content.h"
#include <iostream>

using namespace core;

bool TestValidateContent()
{
    const char* error=ValidateContent();
    if(error!=nullptr)
    {
        std::cerr<<error<<'\n';
        return false;
    }
    return true;
}

bool TestContentCount()
{
    return kCardCount==32 &&
           kRelicCount==4 &&
           kCharacterCount==4 &&
           kIntentCount==12 &&
           kEnemyCount==3;
}

bool TestCharacterPool()
{
    if(kCharacterCount!=4)
        return false;

    for(int i=0;i<kCharacterCount;i++)
    {
        const auto& c=kCharacters[i];

        if(c.poolCount!=8 || c.starterCount!=10)
            return false;

        for(int j=0;j<c.starterCount;j++)
        {
            bool found=false;

            for(int k=0;k<c.poolCount;k++)
            {
                if(c.starterDeck[j]==c.pool[k])
                {
                    found=true;
                    break;
                }
            }

            if(!found)
                return false;
        }
    }
    return true;
}

bool TestEnemyPhase()
{
    if(kEnemyCount!=3 || kMaxIntentsPerEnemy<6)
        return false;

    const auto& boss=kEnemies[2];

    if(boss.intentCount!=3 ||
       boss.phaseIntentFrom!=3 ||
       boss.phaseIntentCount!=3)
        return false;

    for(int i=0;i<6;i++)
    {
        if(boss.intents[i]!=6+i ||
           boss.intents[i]>=kIntentCount)
            return false;
    }

    for(int i=0;i<2;i++)
    {
        if(kEnemies[i].phaseIntentFrom!=0 ||
           kEnemies[i].phaseIntentCount!=0)
            return false;
    }

    return true;
}
