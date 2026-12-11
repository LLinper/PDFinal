#include "TestRunner.h"

#include <iterator>

void Test_Damage_Placeholder();
void Test_Deck_Placeholder();
void Test_Effect_Shield();
void Test_Effect_Energy();
void Test_Effect_Poison();
void Test_Effect_HealBelowHalf();
void Test_Effect_HealIgnoredAtFullHp();
void Test_Preview_Heal();
void Test_Preview_HealIgnoredAtFullHp();
void Test_Preview_Shield();
void Test_Preview_Energy();
void Test_Preview_Draw();
void Test_Preview_DamageCardNotSupport();
void Test_Poison_TickAtEnemyTurn();
void Test_Poison_ShieldAbsorbs();
void Test_Poison_VulnerableNoAmplification();
void Test_Poison_RegenHealsBelowHalf();
void Test_Poison_RegenWaitsAboveHalf();
void Test_Poison_PlayerDiesFromPoison();
void Test_Turn_InvalidWorld();
void Test_Turn_CreateRejectsBadConfig();
void Test_Turn_InvalidActor();
void Test_Turn_SingleEndTurn();
void Test_Turn_DoubleEndTurn();
void Test_Turn_TwoPlayersEndTurn();
void Test_Turn_GuardStartShield();
void Test_Turn_RejectedKeepsState();
void Test_Turn_EnemyActsAfterRound();
void Test_Snapshot_Roundtrip();
void Test_Snapshot_RejectsVersion();
void Test_Snapshot_RejectsChecksum();
void Test_Snapshot_RejectsBadContent();
void Test_Snapshot_RejectsDeadHand();
void Test_Snapshot_FailedLoadKeepsState();
void Test_Adventure_Placeholder();
void Test_Protocol_Placeholder();

void Test_Content_Validate();
void Test_Content_Count();
void Test_Content_Pool();
void Test_Content_Phase();

int main() {
    const tests::TestCase cases[] = {
        {"damage", Test_Damage_Placeholder},
        {"deck", Test_Deck_Placeholder},
        {"card:shield", Test_Effect_Shield},
        {"card:energy", Test_Effect_Energy},
        {"card:poison", Test_Effect_Poison},
        {"card:heal", Test_Effect_HealBelowHalf},
        {"card:heal-full", Test_Effect_HealIgnoredAtFullHp},
        {"preview:heal", Test_Preview_Heal},
        {"preview:heal-full", Test_Preview_HealIgnoredAtFullHp},
        {"preview:shield", Test_Preview_Shield},
        {"preview:energy", Test_Preview_Energy},
        {"preview:draw", Test_Preview_Draw},
        {"preview:damage-not-support", Test_Preview_DamageCardNotSupport},
        {"poison:enemy-turn", Test_Poison_TickAtEnemyTurn},
        {"poison:shield-absorbs", Test_Poison_ShieldAbsorbs},
        {"poison:vulnerable-no-amp", Test_Poison_VulnerableNoAmplification},
        {"poison:regen-below-half", Test_Poison_RegenHealsBelowHalf},
        {"poison:regen-waits", Test_Poison_RegenWaitsAboveHalf},
        {"poison:player-dies", Test_Poison_PlayerDiesFromPoison},
        {"turn:invalid-world", Test_Turn_InvalidWorld},
        {"turn:create-bad-config", Test_Turn_CreateRejectsBadConfig},
        {"turn:invalid-actor", Test_Turn_InvalidActor},
        {"turn:single-end", Test_Turn_SingleEndTurn},
        {"turn:double-end", Test_Turn_DoubleEndTurn},
        {"turn:two-players", Test_Turn_TwoPlayersEndTurn},
        {"turn:guard-shield", Test_Turn_GuardStartShield},
        {"turn:rejected-keeps-state", Test_Turn_RejectedKeepsState},
        {"turn:enemy-acts", Test_Turn_EnemyActsAfterRound},
        {"snapshot", Test_Snapshot_Roundtrip},
        {"snapshot.version", Test_Snapshot_RejectsVersion},
        {"snapshot.checksum", Test_Snapshot_RejectsChecksum},
        {"snapshot.content", Test_Snapshot_RejectsBadContent},
        {"snapshot.dead-hand", Test_Snapshot_RejectsDeadHand},
        {"snapshot.keeps-state", Test_Snapshot_FailedLoadKeepsState},
        {"adventure", Test_Adventure_Placeholder},
        {"protocol", Test_Protocol_Placeholder},
        {"content", Test_Content_Validate},
        {"content.count", Test_Content_Count},
        {"content.pool", Test_Content_Pool},
        {"content.phase", Test_Content_Phase},
    };
    return tests::RunTests(std::begin(cases), std::end(cases));
}
