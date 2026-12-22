#include "TestRunner.h"
#include <initializer_list>
#include <cstring>
#include "core/Content.h"

using namespace core;

void Test_Content_Validate() {
    CHECK(ValidateContent() == nullptr);
}

void Test_Content_Count() {
    CHECK(kCardCount == 36);
    CHECK(kRelicCount == 6);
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
        CHECK(character.poolCount == 9);
        CHECK(character.starterCount == 10);

        if (character.poolCount != 9 || character.starterCount != 10 ||
            character.poolCount > kMaxPoolCards ||
            character.starterCount > kMaxStarterCards) {
            continue;
        }

        for (int j = 0; j < 8; ++j) CHECK(character.pool[j] == i * 8 + j);
        CHECK(character.pool[8] == 32 + i);
        const CardId starters[4][10] = {
            {0,0,0,0,0,1,1,1,3,6}, {8,8,8,8,9,10,11,11,12,14},
            {16,16,16,17,18,18,19,19,20,22}, {24,24,24,25,25,26,26,26,26,29}
        };
        for (int j = 0; j < character.starterCount; ++j) {
            CHECK(character.starterDeck[j] == starters[i][j]);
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

void Test_Content_K2b() {
    CHECK(kCardCount == 36 && kRelicCount == 6);
    if (kCardCount != 36 || kRelicCount != 6) return;
    const char* names[] = {"破阵斩", "寒星", "晨曦", "反攻"};
    const int pct[] = {125,60,75,150};
    const int supportPct[] = {75,0,0,100};
    const int supportAmount[] = {0,4,3,0};
    const DamageKind supportKinds[] = {DamageKind::Phys,DamageKind::None,DamageKind::None,DamageKind::Phys};
    for (int i = 0; i < 4; ++i) {
        const auto& c = kCards[32 + i];
        CHECK(c.id == 32 + i);
        CHECK(std::strcmp(c.name, names[i]) == 0);
        CHECK(c.cost == 1 && c.effectCount == 2 && c.lifestealPct == 0);
        CHECK(c.effects[0].verb == EffectVerb::Damage);
        CHECK(c.effects[0].target == (i == 2 ? TargetKind::AllEnemies : TargetKind::SingleEnemy));
        CHECK(c.effects[0].kind == (i == 1 || i == 2 ? DamageKind::Magic : DamageKind::Phys));
        CHECK(c.effects[0].pct == pct[i] && c.effects[0].amount == 0);
        CHECK(c.effects[1].verb == (i == 2 ? EffectVerb::Heal : EffectVerb::Shield));
        CHECK(c.effects[1].target == TargetKind::Self);
        CHECK(c.effects[1].kind == supportKinds[i]);
        CHECK(c.effects[1].pct == supportPct[i] && c.effects[1].amount == supportAmount[i]);
    }
    CHECK(kRelics[0].obtain == RelicObtain::Initial);
    for (int i = 1; i < 6; ++i) CHECK(kRelics[i].obtain == RelicObtain::Treasure);
    CHECK(kRelics[4].id == 4 && std::strcmp(kRelics[4].name, "旧炉芯") == 0);
    CHECK(kRelics[4].timing == RelicTiming::TurnEnd);
    CHECK(kRelics[4].effect.verb == EffectVerb::Heal && kRelics[4].effect.target == TargetKind::Self);
    CHECK(kRelics[4].effect.amount == 1 && kRelics[4].effect.pct == 0);
    CHECK(kRelics[5].id == 5 && std::strcmp(kRelics[5].name, "荆棘环") == 0);
    CHECK(kRelics[5].timing == RelicTiming::TurnEnd);
    CHECK(kRelics[5].effect.verb == EffectVerb::Poison && kRelics[5].effect.target == TargetKind::AllEnemies);
    CHECK(kRelics[5].effect.amount == 1 && kRelics[5].effect.status == StatusId::Poison);
}
