#include "TestRunner.h"

#include <cstring>
#include <iterator>

void Test_Damage_Placeholder();
void Test_Deck_Placeholder();
void Test_Effect_Shield();
void Test_Effect_Energy();
void Test_Effect_Poison();
void Test_Effect_HealBelowHalf();
void Test_Effect_HealIgnoredAtFullHp();
void Test_Effect_PoisonAllEnemies();
void Test_Effect_HealAllAllies();
void Test_Effect_ShieldSingleAlly();
void Test_Card_MixedTarget();
void Test_Effect_EnergyCap();
void Test_Preview_EnergyCap();
void Test_Preview_Unaffordable();
void Test_Relic_CardPlayedAttack();
void Test_Relic_CardPlayedNotAttack();
void Test_Relic_TurnEndEmberPerPlayer();
void Test_Event_CardMoved();
void Test_Event_DamageFields();
void Test_Event_ActorDowned();
void Test_Preview_Heal();
void Test_Preview_HealIgnoredAtFullHp();
void Test_Preview_Shield();
void Test_Preview_Energy();
void Test_Preview_Draw();
void Test_Preview_DamageCardNotSupport();
void Test_CardFace_Strike();
void Test_CardFace_ScaledByPct();
void Test_CardFace_NotDamageCard();
void Test_DamagePreview_Basic();
void Test_DamagePreview_Shield();
void Test_DamagePreview_Vulnerable();
void Test_DamagePreview_Lethal();
void Test_DamagePreview_InvalidCases();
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
void Test_Turn_StaleRoundRejected();
void Test_Turn_CreateShuffles();
void Test_Turn_GuardStartShield();
void Test_Turn_RejectedKeepsState();
void Test_Turn_EnemyActsAfterRound();
void Test_Enemy_IntentAtStart();
void Test_Enemy_IntentNextRound();
void Test_Enemy_IntentWraps();
void Test_Enemy_PhaseTwo();
void Test_Enemy_SkipsDeadPlayer();
void Test_Enemy_RandomTargetDeterministic();
void Test_Enemy_RandomTargetHitsBoth();
void Test_Outcome_Victory();
void Test_Enemy_ShieldAction();
void Test_Event_RoundPhases();
void Test_Enemy_MultipleEnemiesAct();
void Test_Enemy_RetargetsWhenTargetDies();
void Test_Step_IllegalPhase();
void Test_Step_BattleOver();
void Test_Step_NotYourTurn();
void Test_Step_NotYourTurnBeforeHandIndex();
void Test_Step_EnergyBeforeTarget();
void Test_Step_TargetInvalid();
void Test_Snapshot_Roundtrip();
void Test_Snapshot_RejectsVersion();
void Test_Snapshot_RejectsChecksum();
void Test_Snapshot_RejectsBadContent();
void Test_Snapshot_RejectsDeadHand();
void Test_Snapshot_ChecksumIgnoresSlots();
void Test_Snapshot_FailedLoadKeepsState();
void Test_Lan_GuestMatchesHost();
void Test_Adventure_MakeBattleConfig();
void Test_Adventure_EnterNode();
void Test_Adventure_BattleVictory();
void Test_Adventure_BattleDefeat();
void Test_Adventure_InvalidBattleResult();
void Test_Adventure_RewardDeterministic();
void Test_Adventure_ChooseCard();
void Test_Adventure_ChooseRelic();
void Test_Adventure_FullChapter();
void Test_Adventure_SnapshotRoundtrip();
void Test_Adventure_SnapshotReward();
void Test_Adventure_SnapshotReject();
void Test_Adventure_SnapshotInvalidSource();
void Test_Adventure_SnapshotIgnoresSlots();
void Test_Adventure_Create();
void Test_Chapter_ClearRun();
void Test_Chapter_VictoryReachable();
void Test_Protocol_Header();
void Test_Protocol_Fragmentation();
void Test_Protocol_Coalescing();
void Test_Protocol_InvalidHeader();
void Test_Protocol_PayloadLimit();
void Test_Protocol_HandshakePayloads();
void Test_Protocol_RequestPayload();
void Test_Protocol_BattleStartPayload();
void Test_Protocol_ResponsePayloads();
void Test_Protocol_SessionRequests();
int RunLanSmoke(int argc, char** argv);

void Test_Content_Validate();
void Test_Content_Count();
void Test_Content_Pool();
void Test_Content_Phase();

int main(int argc, char** argv) {
    if (argc > 1 && std::strncmp(argv[1], "--lan-", 6) == 0) {
        return RunLanSmoke(argc, argv);
    }
    const tests::TestCase cases[] = {
        {"damage", Test_Damage_Placeholder},
        {"deck", Test_Deck_Placeholder},
        {"card:shield", Test_Effect_Shield},
        {"card:energy", Test_Effect_Energy},
        {"card:poison", Test_Effect_Poison},
        {"card:heal", Test_Effect_HealBelowHalf},
        {"card:heal-full", Test_Effect_HealIgnoredAtFullHp},
        {"card:poison-all", Test_Effect_PoisonAllEnemies},
        {"card:heal-allies", Test_Effect_HealAllAllies},
        {"card:shield-ally", Test_Effect_ShieldSingleAlly},
        {"card:mixed-target", Test_Card_MixedTarget},
        {"card:energy-cap", Test_Effect_EnergyCap},
        {"preview:energy-cap", Test_Preview_EnergyCap},
        {"preview:unaffordable", Test_Preview_Unaffordable},
        {"relic:card-played", Test_Relic_CardPlayedAttack},
        {"relic:card-played-not-attack", Test_Relic_CardPlayedNotAttack},
        {"relic:turn-end-ember", Test_Relic_TurnEndEmberPerPlayer},
        {"event:card-moved", Test_Event_CardMoved},
        {"event:damage-fields", Test_Event_DamageFields},
        {"event:actor-downed", Test_Event_ActorDowned},
        {"preview:heal", Test_Preview_Heal},
        {"preview:heal-full", Test_Preview_HealIgnoredAtFullHp},
        {"preview:shield", Test_Preview_Shield},
        {"preview:energy", Test_Preview_Energy},
        {"preview:draw", Test_Preview_Draw},
        {"preview:damage-not-support", Test_Preview_DamageCardNotSupport},
        {"cardface:strike", Test_CardFace_Strike},
        {"cardface:pct", Test_CardFace_ScaledByPct},
        {"cardface:not-damage", Test_CardFace_NotDamageCard},
        {"damage-preview:basic", Test_DamagePreview_Basic},
        {"damage-preview:shield", Test_DamagePreview_Shield},
        {"damage-preview:vulnerable", Test_DamagePreview_Vulnerable},
        {"damage-preview:lethal", Test_DamagePreview_Lethal},
        {"damage-preview:invalid", Test_DamagePreview_InvalidCases},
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
        {"turn:stale-round", Test_Turn_StaleRoundRejected},
        {"turn:create-shuffles", Test_Turn_CreateShuffles},
        {"turn:guard-shield", Test_Turn_GuardStartShield},
        {"turn:rejected-keeps-state", Test_Turn_RejectedKeepsState},
        {"turn:enemy-acts", Test_Turn_EnemyActsAfterRound},
        {"enemy:intent-start", Test_Enemy_IntentAtStart},
        {"enemy:intent-next", Test_Enemy_IntentNextRound},
        {"enemy:intent-wraps", Test_Enemy_IntentWraps},
        {"enemy:phase-two", Test_Enemy_PhaseTwo},
        {"enemy:skips-dead", Test_Enemy_SkipsDeadPlayer},
        {"enemy:random-target-deterministic", Test_Enemy_RandomTargetDeterministic},
        {"enemy:random-target-hits-both", Test_Enemy_RandomTargetHitsBoth},
        {"outcome:victory", Test_Outcome_Victory},
        {"enemy:shield-action", Test_Enemy_ShieldAction},
        {"event:round-phases", Test_Event_RoundPhases},
        {"enemy:two-enemies", Test_Enemy_MultipleEnemiesAct},
        {"enemy:retargets-dead", Test_Enemy_RetargetsWhenTargetDies},
        {"step:illegal-phase", Test_Step_IllegalPhase},
        {"step:battle-over", Test_Step_BattleOver},
        {"step:not-your-turn", Test_Step_NotYourTurn},
        {"step:not-your-turn-first", Test_Step_NotYourTurnBeforeHandIndex},
        {"step:energy-first", Test_Step_EnergyBeforeTarget},
        {"step:target-invalid", Test_Step_TargetInvalid},
        {"snapshot", Test_Snapshot_Roundtrip},
        {"snapshot.version", Test_Snapshot_RejectsVersion},
        {"snapshot.checksum", Test_Snapshot_RejectsChecksum},
        {"snapshot.content", Test_Snapshot_RejectsBadContent},
        {"snapshot.dead-hand", Test_Snapshot_RejectsDeadHand},
        {"snapshot.slots", Test_Snapshot_ChecksumIgnoresSlots},
        {"snapshot.keeps-state", Test_Snapshot_FailedLoadKeepsState},
        {"lan:guest-replays", Test_Lan_GuestMatchesHost},
        {"adventure:make-battle-config", Test_Adventure_MakeBattleConfig},
        {"adventure:enter-node", Test_Adventure_EnterNode},
        {"adventure:battle-victory", Test_Adventure_BattleVictory},
        {"adventure:battle-defeat", Test_Adventure_BattleDefeat},
        {"adventure:invalid-battle-result", Test_Adventure_InvalidBattleResult},
        {"adventure:reward-deterministic", Test_Adventure_RewardDeterministic},
        {"adventure:choose-card", Test_Adventure_ChooseCard},
        {"adventure:choose-relic", Test_Adventure_ChooseRelic},
        {"adventure:full-chapter", Test_Adventure_FullChapter},
        {"adventure:snapshot-roundtrip", Test_Adventure_SnapshotRoundtrip},
        {"adventure:snapshot-reward", Test_Adventure_SnapshotReward},
        {"adventure:snapshot-reject", Test_Adventure_SnapshotReject},
        {"adventure:snapshot-invalid-source", Test_Adventure_SnapshotInvalidSource},
        {"adventure:snapshot-ignores-slots", Test_Adventure_SnapshotIgnoresSlots},
        {"adventure:create", Test_Adventure_Create},
        {"chapter:clear-run", Test_Chapter_ClearRun},
        {"chapter:victory-reachable", Test_Chapter_VictoryReachable},
        {"protocol.header", Test_Protocol_Header},
        {"protocol.fragmentation", Test_Protocol_Fragmentation},
        {"protocol.coalescing", Test_Protocol_Coalescing},
        {"protocol.invalid-header", Test_Protocol_InvalidHeader},
        {"protocol.payload-limit", Test_Protocol_PayloadLimit},
        {"protocol.handshake-payloads", Test_Protocol_HandshakePayloads},
        {"protocol.request-payload", Test_Protocol_RequestPayload},
        {"protocol.battle-start-payload", Test_Protocol_BattleStartPayload},
        {"protocol.response-payloads", Test_Protocol_ResponsePayloads},
        {"protocol.session-requests", Test_Protocol_SessionRequests},
        {"content", Test_Content_Validate},
        {"content.count", Test_Content_Count},
        {"content.pool", Test_Content_Pool},
        {"content.phase", Test_Content_Phase},
    };
    if (argc == 2 && std::strcmp(argv[1], "--protocol") == 0) {
        auto first = std::begin(cases);
        while (first != std::end(cases) && std::strncmp(first->name, "protocol.", 9) != 0) {
            ++first;
        }
        auto last = first;
        while (last != std::end(cases) && std::strncmp(last->name, "protocol.", 9) == 0) {
            ++last;
        }
        return tests::RunTests(first, last);
    }
    return tests::RunTests(std::begin(cases), std::end(cases));
}
