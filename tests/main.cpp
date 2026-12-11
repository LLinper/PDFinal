#include "TestRunner.h"

#include <iterator>

void Test_Damage_Placeholder();
void Test_Poison_Placeholder();
void Test_Deck_Placeholder();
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
        {"poison", Test_Poison_Placeholder},
        {"deck", Test_Deck_Placeholder},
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
