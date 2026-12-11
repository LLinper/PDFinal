#include "TestRunner.h"
#include "core/Content.h"

using namespace core;

void Test_Content_Validate() {
    CHECK(ValidateContent() == nullptr);
}

void Test_Content_Count() {
    CHECK(kCardCount == 32);
    CHECK(kRelicCount == 4);
    CHECK(kCharacterCount == 4);
    CHECK(kIntentCount == 12);
    CHECK(kEnemyCount == 3);
}

void Test_Content_Pool() {
    CHECK(kCharacterCount == 4);
    if (kCharacterCount != 4) {
        return;
    }

    for (int i = 0; i < kCharacterCount; ++i) {
        const auto& character = kCharacters[i];
        CHECK(character.poolCount == 8);
        CHECK(character.starterCount == 10);

        if (character.poolCount != 8 || character.starterCount != 10 ||
            character.poolCount > kMaxPoolCards ||
            character.starterCount > kMaxStarterCards) {
            continue;
        }

        for (int j = 0; j < character.starterCount; ++j) {
            bool found = false;
            for (int k = 0; k < character.poolCount; ++k) {
                if (character.starterDeck[j] == character.pool[k]) {
                    found = true;
                    break;
                }
            }
            CHECK(found);
        }
    }
}

void Test_Content_Phase() {
    CHECK(kEnemyCount == 3);
    CHECK(kMaxIntentsPerEnemy >= 6);
    if (kEnemyCount != 3 || kMaxIntentsPerEnemy < 6) {
        return;
    }

    const auto& boss = kEnemies[2];
    CHECK(boss.intentCount == 3);
    CHECK(boss.phaseIntentFrom == 3);
    CHECK(boss.phaseIntentCount == 3);

    for (int i = 0; i < 6; ++i) {
        CHECK(boss.intents[i] == 6 + i);
        CHECK(boss.intents[i] < kIntentCount);
    }

    for (int i = 0; i < 2; ++i) {
        CHECK(kEnemies[i].phaseIntentFrom == 0);
        CHECK(kEnemies[i].phaseIntentCount == 0);
    }
}
