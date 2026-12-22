#include "TestRunner.h"
#include <initializer_list>
#include <cstring>
#include "core/Content.h"

using namespace core;

void Test_Content_Validate() {
    CHECK(ValidateContent() == nullptr);
}

void Test_Content_Count() {
    CHECK(kCardCount == 32);
    CHECK(kRelicCount == 4);
    CHECK(kCharacterCount == 4);
    CHECK(kIntentCount == 23);
    CHECK(kEnemyCount == 7);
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
    CHECK(kEnemyCount == 7);
    CHECK(kMaxIntentsPerEnemy >= 6);
    if (kEnemyCount != 7 || kMaxIntentsPerEnemy < 6) {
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

    for (int i : {0, 1, 3, 4, 5}) {
        CHECK(kEnemies[i].phaseHpPct == 0);
        CHECK(kEnemies[i].phaseIntentFrom == 0);
        CHECK(kEnemies[i].phaseIntentCount == 0);
    }
    CHECK(boss.phaseHpPct == 50);
    const auto& miniBoss = kEnemies[6];
    CHECK(miniBoss.intentCount == 3);
    CHECK(miniBoss.phaseHpPct == 50);
    CHECK(miniBoss.phaseIntentFrom == 3);
    CHECK(miniBoss.phaseIntentCount == 2);
}

// 正式内容的数值、ID、阶段序列以及效果目标必须与 D1/K2a 定稿一致。
void Test_Content_Enemies() {
    CHECK(kEnemyCount == 7);
    CHECK(kIntentCount == 23);
    if (kEnemyCount != 7 || kIntentCount != 23) return;
    const int hp[] = {46, 50, 180, 42, 22, 16, 78};
    const char* names[] = {"山贼", "重甲兵", "首领", "术士", "术士（虚弱）", "甲虫", "小Boss"};
    const int first[] = {0, 3, 6, 12, 14, 16, 18};
    const int counts[] = {3, 3, 3, 2, 2, 2, 3};
    for (int i = 0; i < 7; ++i) {
        const auto& e = kEnemies[i];
        CHECK(e.id == i);
        CHECK(e.maxHp == hp[i]);
        CHECK(std::strcmp(e.name, names[i]) == 0);
        CHECK(e.intentCount == counts[i]);
        const int total = counts[i] + (i == 2 ? 3 : i == 6 ? 2 : 0);
        for (int j = 0; j < total; ++j) CHECK(e.intents[j] == first[i] + j);
    }
    const int amounts[] = {12,8,6,7,6,13,18,10,14,12,9,22,6,12,4,5,3,4,8,8,14,7,10};
    for (int i = 0; i < 23; ++i) {
        const auto& intent = kIntents[i];
        const bool shield = i == 1 || i == 4 || i == 8 || i == 19;
        const bool all = i == 7 || i == 9 || i == 21;
        const bool magic = i == 2 || i == 10 || (i >= 12 && i <= 15);
        const auto target = shield ? TargetKind::Self : all ? TargetKind::AllEnemies : TargetKind::SingleEnemy;
        CHECK(intent.id == i);
        CHECK(intent.effectCount == 1);
        CHECK(intent.target == target);
        CHECK(intent.effects[0].target == target);
        CHECK(intent.effects[0].verb == (shield ? EffectVerb::Shield : EffectVerb::Damage));
        CHECK(intent.effects[0].kind == (shield ? DamageKind::None : magic ? DamageKind::Magic : DamageKind::Phys));
        CHECK(intent.effects[0].amount == amounts[i]);
        CHECK(intent.effects[0].pct == 0);
    }
}
