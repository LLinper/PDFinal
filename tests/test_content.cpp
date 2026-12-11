#include "TestRunner.h"
#include "core/Content.h"

using namespace core;

namespace tests {

void TestValidateContent()
{
    CHECK(ValidateContent()==nullptr);
}

void TestContentCount()
{
    CHECK(kCardCount==32);
    CHECK(kRelicCount==4);
    CHECK(kCharacterCount==4);
    CHECK(kIntentCount==12);
    CHECK(kEnemyCount==3);
}

void TestCharacterPool()
{
    CHECK(kCharacterCount==4);

    if(kCharacterCount!=4)
        return;

    for(int i=0;i<kCharacterCount;i++)
    {
        const auto& c=kCharacters[i];

        CHECK(c.poolCount==8);
        CHECK(c.starterCount==10);

        if(c.poolCount!=8 || c.starterCount!=10 ||
           c.poolCount>kMaxPoolCards ||
           c.starterCount>kMaxStarterCards)
            continue;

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

            CHECK(found);
        }
    }
}

void TestEnemyPhase()
{
    CHECK(kEnemyCount==3);
    CHECK(kMaxIntentsPerEnemy>=6);

    if(kEnemyCount!=3 || kMaxIntentsPerEnemy<6)
        return;

    const auto& boss=kEnemies[2];

    CHECK(boss.intentCount==3);
    CHECK(boss.phaseIntentFrom==3);
    CHECK(boss.phaseIntentCount==3);

    for(int i=0;i<6;i++)
    {
        CHECK(boss.intents[i]==6+i);
        CHECK(boss.intents[i]<kIntentCount);
    }

    for(int i=0;i<2;i++)
    {
        CHECK(kEnemies[i].phaseIntentFrom==0);
        CHECK(kEnemies[i].phaseIntentCount==0);
    }
}

} // namespace tests