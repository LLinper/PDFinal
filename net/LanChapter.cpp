#include "LanChapter.h"

#include <algorithm>

namespace net {
namespace {

bool ValidOffer(const core::PlayerSetup& player, const core::RewardChoice& offer, bool chest) {
    if (!chest && player.deckCount == core::kMaxDeck)
        return !offer.pending && offer.count == 0;
    if (!offer.pending || offer.count != core::kMaxRewardChoices ||
        offer.kind != (chest ? core::RewardKind::Relic : core::RewardKind::Card)) return false;
    const auto& hero = core::kCharacters[player.characterId];
    for (int i = 0; i < offer.count; ++i) {
        if (chest) {
            const auto id = offer.relics[i];
            if (player.relicCount >= core::kMaxRelics || id >= core::kRelicCount ||
                core::kRelics[id].obtain != core::RelicObtain::Treasure ||
                std::find(player.relics, player.relics+player.relicCount, id) != player.relics+player.relicCount ||
                std::find(offer.relics, offer.relics+i, id) != offer.relics+i) return false;
        } else {
            const auto id = offer.cards[i];
            if (id >= core::kCardCount ||
                std::find(hero.pool, hero.pool+hero.poolCount, id) == hero.pool+hero.poolCount ||
                std::find(offer.cards, offer.cards+i, id) != offer.cards+i) return false;
        }
    }
    return true;
}

}  // namespace

std::optional<LanChapter> LanChapter::Start(const core::BattleConfig& initial, std::uint32_t seed) {
    if (initial.playerCount != 2 || !core::World::Create(initial,seed).IsValid()) return std::nullopt;
    LanChapter room;
    room.state_.rngState = seed;
    for (int i=0; i<2; ++i) {
        auto& p = room.state_.members[i].setup;
        p = initial.players[i];
        if (!p.hp) p.hp = core::kCharacters[p.characterId].maxHp;
        for (int j=0; j<p.relicCount; ++j)
            if (core::kRelics[p.relics[j]].obtain != core::RelicObtain::Initial) return std::nullopt;
    }
    return room;
}

core::BattleConfig MakeLanBattle() {
    core::BattleConfig config{};
    config.playerCount = 2;
    config.enemyCount = 1;
    config.enemyIds[0] = 0;
    for (std::uint8_t i = 0; i < config.playerCount; ++i) {
        auto& player = config.players[i];
        const auto& character = core::kCharacters[i];
        player.characterId = i;
        player.deckCount = character.starterCount;
        std::copy_n(character.starterDeck, player.deckCount, player.deck);
        for (core::RelicId relic = 0; relic < core::kRelicCount && player.relicCount < core::kMaxRelics; ++relic) {
            if (core::kRelics[relic].obtain == core::RelicObtain::Initial)
                player.relics[player.relicCount++] = relic;
        }
    }
    return config;
}

std::optional<core::EncounterDef> ChapterEncounter(std::uint8_t node) {
    if (!core::kChapterCount || core::kChapters[0].nodeCount != 13) return std::nullopt;
    const auto* nodes = core::kChapters[0].nodes;
    core::EncounterDef group;
    switch (node) {
    case 0: group = nodes[0].encounter; break;
    case 1: // S01 heavy + one weakened caster from S02
        if (!nodes[1].encounter.enemyCount || !nodes[2].encounter.enemyCount) return std::nullopt;
        group = {2,{nodes[1].encounter.enemyIds[0],nodes[2].encounter.enemyIds[0]}};
        break;
    case 3: group = nodes[5].encounter; break;
    case 4: group = nodes[8].encounter; break;
    case 6: group = nodes[12].encounter; break;
    default: return std::nullopt;
    }
    const int expected = node == 1 ? 2 : node == 4 ? 3 : 1;
    if (group.enemyCount != expected || group.enemyCount > core::kMaxEncounterEnemies) return std::nullopt;
    for (int i=0; i<group.enemyCount; ++i)
        if (group.enemyIds[i] >= core::kEnemyCount) return std::nullopt;
    return group;
}

std::optional<core::BattleConfig> LanChapter::Battle() const {
    if (state_.stage != Stage::Battle) return std::nullopt;
    const auto group = ChapterEncounter(state_.node);
    if (!group) return std::nullopt;
    core::BattleConfig config;
    config.playerCount = 2;
    for (int i=0; i<2; ++i) config.players[i] = state_.members[i].setup;
    config.enemyCount = group->enemyCount;
    std::copy_n(group->enemyIds, group->enemyCount, config.enemyIds);
    return config;
}

bool LanChapter::Complete(const core::BattleState& final) {
    const auto cfg = Battle();
    if (!cfg || final.playerCount != 2 || final.enemyCount != cfg->enemyCount ||
        (final.outcome != core::Outcome::Victory && final.outcome != core::Outcome::Defeat)) return false;
    bool alive = false, enemyAlive = false;
    for (int i=0; i<2; ++i) {
        const auto& actor = final.actors[i];
        if (actor.characterId != cfg->players[i].characterId || actor.hp < 0 ||
            actor.hp > core::kCharacters[actor.characterId].maxHp) return false;
        alive |= actor.hp > 0;
    }
    for (int i=0; i<cfg->enemyCount; ++i) {
        const auto& enemy = final.actors[core::kEnemyActorBase+i];
        if (enemy.enemyId != cfg->enemyIds[i]) return false;
        enemyAlive |= enemy.hp > 0;
    }
    if (final.outcome == core::Outcome::Victory ? (!alive || enemyAlive) : alive) return false;
    for (int i=0; i<2; ++i) state_.members[i].setup.hp = final.actors[i].hp;
    state_.rounds += final.round;
    state_.rngState = final.rngState;
    if (final.outcome == core::Outcome::Defeat || state_.node == 6) {
        state_.stage = Stage::Final;
        state_.outcome = final.outcome;
    } else {
        state_.stage = Stage::Deal;
    }
    return true;
}

bool LanChapter::Deal(const std::array<core::RewardChoice,2>& offers, std::uint32_t nextRng) {
    if (state_.stage != Stage::Deal) return false;
    for (int i=0; i<2; ++i)
        if (!ValidOffer(state_.members[i].setup, offers[i], state_.node == 2)) return false;
    state_.rngState = nextRng;
    state_.stage = Stage::Reward;
    for (int i=0; i<2; ++i) {
        auto& m = state_.members[i];
        m.offer = offers[i];
        m.pick = m.offer.pending ? Pick::Pending : Pick::Skipped;
    }
    if (!offers[0].pending && !offers[1].pending) Prepare();
    return true;
}

bool LanChapter::ApplyGuest(ChapterInput input, std::uint32_t serial) {
    // One ordered stream for the entire chapter, independent of host clicks.
    if (serial != nextGuestSerial_ || !Apply(1,input)) return false;
    ++nextGuestSerial_;
    return true;
}

bool LanChapter::Apply(core::ActorId sender, ChapterInput input) {
    if (sender >= 2 || input.node != state_.node) return false;
    auto& m = state_.members[sender];
    if (input.action == ChapterAction::Ready) {
        if (state_.stage != Stage::Ready || m.ready) return false;
        m.ready = true;
        if (state_.members[0].ready && state_.members[1].ready) Advance();
        return true;
    }
    if (state_.stage != Stage::Reward || m.pick != Pick::Pending) return false;
    if (input.action == ChapterAction::Choose) {
        if (input.index >= m.offer.count) return false;
        if (state_.node == 2) m.setup.relics[m.setup.relicCount++] = m.offer.relics[input.index];
        else m.setup.deck[m.setup.deckCount++] = m.offer.cards[input.index];
        m.pick = Pick::Chosen;
    } else if (input.action == ChapterAction::Skip) {
        m.pick = Pick::Skipped;
    } else return false;
    m.offer.pending = false;
    if (!state_.members[0].offer.pending && !state_.members[1].offer.pending) Prepare();
    return true;
}

void LanChapter::Prepare() {
    state_.stage = Stage::Ready;
    for (auto& m : state_.members) {
        const auto maxHp = core::kCharacters[m.setup.characterId].maxHp;
        if (!m.setup.hp) m.setup.hp = core::OneSeventhRecovery(maxHp);
    }
}

void LanChapter::Advance() {
    ++state_.node;
    for (auto& m : state_.members) {
        m.ready = false;
        m.offer = {};
        m.pick = Pick::Pending;
    }
    if (state_.node == 5) {
        for (auto& m : state_.members) {
            const auto maxHp = core::kCharacters[m.setup.characterId].maxHp;
            m.setup.hp = static_cast<std::int16_t>(std::min<int>(maxHp,m.setup.hp+core::OneSeventhRecovery(maxHp)));
        }
        Prepare();
    } else state_.stage = state_.node == 2 ? Stage::Deal : Stage::Battle;
}

bool DealChapterRewards(LanChapter& room) {
    const auto& state = room.State();
    if (state.stage != Stage::Deal) return false;

    // Member also stores UI progress. Only the two setups form the core input.
    const core::PlayerSetup players[]{state.members[0].setup, state.members[1].setup};
    const auto kind = state.node == 2 ? core::RewardKind::Relic : core::RewardKind::Card;
    const auto batch = core::DrawTeamRewards(kind, players, 2, state.rngState);
    if (batch.code != core::RunCode::Ok) return false;
    return room.Deal({batch.offers[0], batch.offers[1]}, batch.nextRng);
}

}  // namespace net
