// World.cpp —— 战斗入口的编排：建局、命令校验、快照
//
// 写状态只有三处：Create（建初始局面）、Step（正常战斗）、Load（恢复）。
// 本轮范围：
//   - Create：玩家 / 敌人入局 + 建局校验 + 结算第一个 PlayerStart（建完就能出牌）；
//   - Step  ：docs/01 §4 的七级错误码校验 + 事务性（先判完再改状态）；
//   - Save  ：FNV-1a 32 校验和。
// 未写：伤害八步本体（DamageResolver::Compute，组员实现）与 Adventure；
// 三个预览（卡面 / 伤害 / 支援）都已接同一套计算。
#include "core/Core.h"

#include <cstddef>

#include "BattleModules.h"
#include "BattleShared.h"

namespace core {

using namespace battle;

namespace {

// FNV-1a 32 的常数。
constexpr std::uint32_t kFnvOffset = 2166136261u;
constexpr std::uint32_t kFnvPrime = 16777619u;

std::uint32_t MixBytes(std::uint32_t hash, const void* data, std::size_t size) {
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= kFnvPrime;
    }
    return hash;
}

// 只折叠 void 之外的普通类型；bool / 枚举按各自宽度原样折叠（bool 只会有 0/1）。
template <typename T>
std::uint32_t MixField(std::uint32_t hash, const T& value) {
    static_assert(std::is_trivially_copyable_v<T>, "只能折叠普通类型");
    return MixBytes(hash, &value, sizeof(T));
}

std::uint32_t MixStatus(std::uint32_t hash, const StatusStack& status) {
    hash = MixField(hash, status.id);
    return MixField(hash, status.layers);
}

std::uint32_t MixActor(std::uint32_t hash, const ActorState& actor) {
    // 身份
    hash = MixField(hash, actor.kind);
    hash = MixField(hash, actor.characterId);
    hash = MixField(hash, actor.enemyId);
    hash = MixField(hash, actor.enemyScriptIndex);
    hash = MixField(hash, actor.enemyPhaseTwo);

    // 数值
    hash = MixField(hash, actor.hp);
    hash = MixField(hash, actor.maxHp);
    hash = MixField(hash, actor.shield);
    hash = MixField(hash, actor.atkPhys);
    hash = MixField(hash, actor.atkMagic);
    hash = MixField(hash, actor.energy);

    // 状态
    for (std::uint8_t i = 0; i < kStatusCount; ++i) {
        hash = MixStatus(hash, actor.status[i]);
    }

    // 牌：只折叠有效区间，槽外残留不承载状态
    hash = MixField(hash, actor.handCount);
    for (std::uint8_t i = 0; i < actor.handCount && i < kMaxHand; ++i) {
        hash = MixField(hash, actor.hand[i]);
    }
    hash = MixField(hash, actor.drawCount);
    for (std::uint16_t i = 0; i < actor.drawCount && i < kMaxDeck; ++i) {
        hash = MixField(hash, actor.draw[i]);
    }
    hash = MixField(hash, actor.discardCount);
    for (std::uint16_t i = 0; i < actor.discardCount && i < kMaxDeck; ++i) {
        hash = MixField(hash, actor.discard[i]);
    }

    // 遗物
    hash = MixField(hash, actor.relicCount);
    for (std::uint8_t i = 0; i < actor.relicCount && i < kMaxRelics; ++i) {
        hash = MixField(hash, actor.relics[i]);
    }

    // 意图与回合标记
    hash = MixField(hash, actor.intent);
    hash = MixField(hash, actor.intentTarget);
    return MixField(hash, actor.hasEndedTurn);
}

}  // namespace

// 见 Battle.h 的说明：折叠字段，不碰填充字节与槽外残留。
std::uint32_t SnapshotChecksum(const BattleState& state) {
    std::uint32_t hash = kFnvOffset;
    hash = MixField(hash, state.actorCount);
    hash = MixField(hash, state.playerCount);
    hash = MixField(hash, state.enemyCount);
    hash = MixField(hash, state.phase);
    hash = MixField(hash, state.battleStartApplied);
    hash = MixField(hash, state.outcome);
    hash = MixField(hash, state.round);
    hash = MixField(hash, state.rngState);
    // actorCount 是"几个角色"，不是槽位上界：玩家在 [kPlayerActorBase, +playerCount)，
    // 敌人在 [kEnemyActorBase, +enemyCount)，中间的槽不用（与 ValidState 同一枚举口径）。
    for (std::uint8_t i = 0; i < state.playerCount && i < kMaxPlayers; ++i) {
        hash = MixActor(hash, state.actors[static_cast<ActorId>(kPlayerActorBase + i)]);
    }
    for (std::uint8_t i = 0; i < state.enemyCount && i < kMaxEnemies; ++i) {
        hash = MixActor(hash, state.actors[static_cast<ActorId>(kEnemyActorBase + i)]);
    }
    return hash;
}

namespace {

// 玩家配置 → ActorState。任何一处引用不存在的内容就返回 false（建局失败）。
// 只摆"局面"：能量、护盾、手牌都归第一个 PlayerStart（docs/02 §2.1 ①②③）。
bool FillPlayer(BattleState& state, ActorId slot, const PlayerSetup& setup) {
    if (slot >= kMaxPlayers) {
        return false;
    }
    if (setup.characterId >= kCharacterCount) {
        return false;
    }
    if (setup.deckCount == 0 || setup.deckCount > kMaxDeck) {
        return false;
    }
    if (setup.relicCount > kMaxRelics) {
        return false;
    }
    for (std::uint16_t i = 0; i < setup.deckCount; ++i) {
        if (setup.deck[i] >= kCardCount) {
            return false;
        }
    }
    for (std::uint8_t i = 0; i < setup.relicCount; ++i) {
        if (setup.relics[i] >= kRelicCount) {
            return false;
        }
    }

    const CharacterDef& character = kCharacters[setup.characterId];
    if (character.maxHp <= 0) {
        return false;
    }
    // 起始血量 0 = 用角色表 maxHp；否则必须在 (0, maxHp] 内（docs/01 §6.1）
    const std::int16_t hp = setup.hp != 0 ? setup.hp : character.maxHp;
    if (hp <= 0 || hp > character.maxHp) {
        return false;
    }

    ActorState& actor = state.actors[slot];
    actor = ActorState{};
    actor.kind = ActorKind::Player;
    actor.characterId = setup.characterId;
    actor.maxHp = character.maxHp;
    actor.hp = hp;
    actor.atkPhys = character.atkPhys;
    actor.atkMagic = character.atkMagic;
    for (std::uint8_t i = 0; i < kStatusCount; ++i) {
        actor.status[i].id = static_cast<StatusId>(i);  // id 与下标对齐，层数留给效果上
    }
    for (std::uint16_t i = 0; i < setup.deckCount; ++i) {
        actor.draw[i] = setup.deck[i];
    }
    actor.drawCount = setup.deckCount;
    for (std::uint8_t i = 0; i < setup.relicCount; ++i) {
        actor.relics[i] = setup.relics[i];
    }
    actor.relicCount = setup.relicCount;
    return true;
}

bool FillEnemy(BattleState& state, ActorId slot, std::uint16_t enemyId) {
    if (slot >= kMaxActors) {
        return false;
    }
    if (enemyId >= kEnemyCount) {
        return false;
    }
    const EnemyDef& enemy = kEnemies[enemyId];
    if (enemy.maxHp <= 0) {
        return false;
    }

    ActorState& actor = state.actors[slot];
    actor = ActorState{};
    actor.kind = ActorKind::Enemy;
    actor.enemyId = enemyId;
    actor.maxHp = enemy.maxHp;
    actor.hp = enemy.maxHp;
    actor.intent = 0;              // 第一招由第一个 PlayerStart 的 EnemyAI 填
    actor.intentTarget = kNoActor;
    for (std::uint8_t i = 0; i < kStatusCount; ++i) {
        actor.status[i].id = static_cast<StatusId>(i);
    }
    return true;
}

// command.target 只用一次，而且只被**吃目标**的效果消费（docs/01 §4，§3 那张目标表）：
//   SingleEnemy / SingleAlly → 消费 target，二者最多出现一种（内容表校验也拦）；
//   Self / AllEnemies / AllAllies → 不吃 target，不参与这条校验。
// 所以「盾击 = 打敌人 + 给自己加盾」传敌人就能出，不该因为那条 Self 效果被拒。
bool TargetAllowed(const BattleState& state, const CardDef& card, ActorId target) {
    bool needsEnemy = false;
    bool needsAlly = false;
    for (std::uint8_t i = 0; i < card.effectCount; ++i) {
        switch (card.effects[i].target) {
            case TargetKind::SingleEnemy:
                needsEnemy = true;
                break;
            case TargetKind::SingleAlly:
                needsAlly = true;
                break;
            case TargetKind::Self:
            case TargetKind::AllEnemies:
            case TargetKind::AllAllies:
                break;
            default:
                return false;
        }
    }
    if (needsEnemy && needsAlly) {
        return false;  // 契约不允许一张牌同时要敌方目标和己方目标
    }
    if (needsEnemy) {
        return IsEnemyActor(state, target) && Alive(state, target);
    }
    if (needsAlly) {
        // 玩家出的牌：同阵营就是玩家位（敌人招式不走这条路）
        return IsPlayerActor(state, target) && Alive(state, target);
    }
    return target == kNoActor;  // 全是 Self / 群体效果：表现层传 kNoActor
}

bool ValidCards(const CardId* cards, std::uint16_t count) {
    for (std::uint16_t i = 0; i < count; ++i) {
        if (cards[i] >= kCardCount) {
            return false;
        }
    }
    return true;
}

// 角色状态的通用校验：上限、状态层数、牌堆计数与内容引用、§3.5 不变量。
bool ValidActorState(const ActorState& actor) {
    if (actor.maxHp <= 0 || actor.hp > actor.maxHp) {
        return false;
    }
    if (actor.energy < 0) {
        return false;
    }
    if (actor.shield < 0 || actor.shield > kMaxShield) {
        return false;
    }
    if (actor.atkPhys < 0 || actor.atkMagic < 0) {
        return false;
    }
    for (std::uint8_t i = 0; i < kStatusCount; ++i) {
        const std::int16_t layers = actor.status[i].layers;
        if (layers < 0 || layers > kMaxStatusLayers) {
            return false;
        }
        if (static_cast<std::uint8_t>(actor.status[i].id) != i) {
            return false;
        }
    }
    if (actor.handCount > kMaxHand || actor.drawCount > kMaxDeck ||
        actor.discardCount > kMaxDeck) {
        return false;
    }
    if (static_cast<std::uint32_t>(actor.handCount) + actor.drawCount + actor.discardCount >
        kMaxDeck) {
        return false;
    }
    if (!ValidCards(actor.hand, actor.handCount) || !ValidCards(actor.draw, actor.drawCount) ||
        !ValidCards(actor.discard, actor.discardCount)) {
        return false;
    }
    if (actor.relicCount > kMaxRelics) {
        return false;
    }
    for (std::uint8_t i = 0; i < actor.relicCount; ++i) {
        if (actor.relics[i] >= kRelicCount) {
            return false;
        }
    }
    // §3.5 第 3 条：hp <= 0 的角色手牌必须为空
    if (actor.hp <= 0 && actor.handCount != 0) {
        return false;
    }
    return true;
}

bool ValidPlayerSlot(const BattleState& state, ActorId slot) {
    const ActorState& actor = state.actors[slot];
    if (actor.kind != ActorKind::Player || actor.characterId >= kCharacterCount) {
        return false;
    }
    return ValidActorState(actor);
}

bool ValidEnemySlot(const BattleState& state, ActorId slot) {
    const ActorState& actor = state.actors[slot];
    if (actor.kind != ActorKind::Enemy || actor.enemyId >= kEnemyCount) {
        return false;
    }
    if (actor.intent >= kIntentCount) {
        return false;
    }
    return ValidActorState(actor);
}

// Load 的结构校验（docs/01 §7）：数量、槽位、内容引用全部合法才算过。
bool ValidState(const BattleState& state) {
    if (state.playerCount < 1 || state.playerCount > 2) {
        return false;
    }
    if (state.enemyCount < 1 || state.enemyCount > kMaxEnemies) {
        return false;
    }
    if (state.actorCount != static_cast<std::uint8_t>(state.playerCount + state.enemyCount)) {
        return false;
    }
    if (static_cast<std::uint8_t>(state.phase) > static_cast<std::uint8_t>(Phase::BattleOver)) {
        return false;
    }
    if (static_cast<std::uint8_t>(state.outcome) > static_cast<std::uint8_t>(Outcome::Defeat)) {
        return false;
    }
    for (std::uint8_t i = 0; i < state.playerCount; ++i) {
        if (!ValidPlayerSlot(state, static_cast<ActorId>(kPlayerActorBase + i))) {
            return false;
        }
    }
    for (std::uint8_t i = 0; i < state.enemyCount; ++i) {
        if (!ValidEnemySlot(state, static_cast<ActorId>(kEnemyActorBase + i))) {
            return false;
        }
    }
    return true;
}

}  // namespace

World World::Create(const BattleConfig& cfg, std::uint32_t seed) {
    World world;  // 先什么都不填：任何一步不过，valid_ 保持 false

    if (ValidateContent() != nullptr) {
        return world;  // 内容表坏了就不建局，免得后面读到空槽
    }
    if (cfg.playerCount < 1 || cfg.playerCount > 2) {
        return world;
    }
    if (cfg.enemyCount < 1 || cfg.enemyCount > kMaxEnemies) {
        return world;
    }

    BattleState& state = world.state_;
    state.phase = Phase::PlayerStart;
    state.outcome = Outcome::Ongoing;
    state.round = 0;
    state.rngState = seed;  // 唯一随机源，随快照走
    state.battleStartApplied = false;

    for (std::uint8_t i = 0; i < cfg.playerCount; ++i) {
        if (!FillPlayer(state, static_cast<ActorId>(kPlayerActorBase + i), cfg.players[i])) {
            return world;
        }
    }
    for (std::uint8_t i = 0; i < cfg.enemyCount; ++i) {
        if (!FillEnemy(state, static_cast<ActorId>(kEnemyActorBase + i), cfg.enemyIds[i])) {
            return world;
        }
    }

    state.playerCount = cfg.playerCount;
    state.enemyCount = cfg.enemyCount;
    state.actorCount = static_cast<std::uint8_t>(cfg.playerCount + cfg.enemyCount);
    world.valid_ = true;

    // 开战洗抽牌堆（docs/01 §9 用点 2、docs/02 §2.1）：建局即结算第一个
    // PlayerStart，抽 5 张之前必须先洗，否则玩家每局都固定抽到牌组前 5 张。
    // 洗牌只在这里做一次；之后抽牌堆空时由 DeckOps::Draw 洗回弃牌堆。
    {
        Rng rng{state.rngState};
        for (std::uint8_t i = 0; i < state.playerCount; ++i) {
            ActorState& actor = state.actors[static_cast<ActorId>(kPlayerActorBase + i)];
            DeckOps::ShuffleDraw(actor, rng);
        }
        state.rngState = rng.state;
    }

    // 建局即结算第一个 PlayerStart：清盾 → 「战斗开始」遗物 → 逐个玩家
    // 回合开始（守卫盾 / 能量 / 抽牌）→ 敌人意图，停在 PlayerAction。
    // 建局不产出事件：表现层建完后自己拉一次 State()。
    StepResult ignored{};
    TurnEngine::Advance(state, ignored);
    return world;
}

bool World::IsValid() const {
    return valid_;
}

StepResult World::Step(const Command& cmd) {
    StepResult result{};

    // IsValid() == false 时一律 InternalError、不改状态（docs/01 §6.1）
    if (!valid_) {
        result.code = StepCode::InternalError;
        return result;
    }

    // 错误码优先级（docs/01 §4）：
    // BattleOver → InvalidActor → IllegalPhase → NotYourTurn →
    // HandIndexOutOfRange → NotEnoughEnergy → TargetInvalid。
    // 全部判断都在改状态之前做完：被拒绝时 state_ 逐字节不变。
    if (state_.outcome != Outcome::Ongoing) {
        result.code = StepCode::BattleOver;
        return result;
    }
    if (!IsPlayerActor(state_, cmd.actor)) {
        result.code = StepCode::InvalidActor;
        return result;
    }
    // 过期命令：命令带的是发它时的 round（`Command.round`），轮次已经走了就拒绝。
    // 这条是"连点结束回合在下一回合生效"的防线（docs/01 §4、§13.3）：
    // `hasEndedTurn` 只挡同一回合内的第二次，跨轮只能比回合号。
    // round == 0 表示不校验，只给单机表现层与用例。
    if (cmd.round != 0 && cmd.round != state_.round) {
        result.code = StepCode::StaleRequest;
        return result;
    }
    if (state_.phase != Phase::PlayerAction) {
        result.code = StepCode::IllegalPhase;
        return result;
    }

    ActorState& actor = state_.actors[cmd.actor];
    if (actor.hp <= 0 || actor.hasEndedTurn) {
        result.code = StepCode::NotYourTurn;
        return result;
    }

    if (cmd.verb == Verb::EndTurn) {
        // ③ 只结算点结束的这个人（中毒 / 脆弱 / Regen / 遗物 / 弃牌 / 标记），
        //    然后由 Advance 决定是回 PlayerAction 还是进 EnemyTurn。
        TurnEngine::EndPlayerTurn(state_, cmd.actor, result);
        TurnEngine::Advance(state_, result);
        return result;
    }
    if (cmd.verb != Verb::PlayCard) {
        result.code = StepCode::InternalError;
        return result;
    }

    if (cmd.handIndex >= actor.handCount) {
        result.code = StepCode::HandIndexOutOfRange;
        return result;
    }
    const CardId cardId = actor.hand[cmd.handIndex];
    if (cardId >= kCardCount) {
        result.code = StepCode::ContentError;
        return result;
    }
    const CardDef& card = kCards[cardId];
    if (card.cost > actor.energy) {
        result.code = StepCode::NotEnoughEnergy;
        return result;
    }
    if (!TargetAllowed(state_, card, cmd.target)) {
        result.code = StepCode::TargetInvalid;
        return result;
    }

    // 校验全过，开始改状态：先扣能量，再逐条效果逐目标结算，最后进弃牌堆。
    // 任何一次原子效果判出终局就立即停（docs/01 §3.4），但牌照样进弃牌堆，
    // 保证 hand + draw + discard 守恒。
    if (card.cost > 0) {
        const std::int16_t energyBefore = actor.energy;
        actor.energy = static_cast<std::int16_t>(actor.energy - card.cost);
        if (Event* event = Emit(result, EventType::EnergyChanged, cmd.actor, cmd.actor)) {
            event->amount = static_cast<std::int16_t>(actor.energy - energyBefore);
            event->index = static_cast<std::uint8_t>(actor.energy);
        }
    }

    ActorId targets[kMaxActors]{};
    bool battleOver = false;
    for (std::uint8_t e = 0; e < card.effectCount && !battleOver; ++e) {
        const EffectDef& effect = card.effects[e];
        const std::uint8_t count =
            ExpandTargets(state_, cmd.actor, effect.target, cmd.target, targets);
        for (std::uint8_t t = 0; t < count; ++t) {
            EffectResolver::Apply(state_, cmd.actor, targets[t], effect, result,
                                  card.lifestealPct);
            if (state_.outcome != Outcome::Ongoing) {
                battleOver = true;
                break;
            }
        }
    }

    // 「出牌时」遗物：每打出一张攻击牌，出牌的人自己 +1 护盾（docs/02 §2.7）。
    // 战斗已经判出结果就不再触发（§3.4 判出结果立即停）。
    if (state_.outcome == Outcome::Ongoing && IsAttackCard(card)) {
        ActorId relicTargets[kMaxActors]{};
        for (std::uint8_t r = 0; r < actor.relicCount; ++r) {
            const RelicId relicId = actor.relics[r];
            if (relicId >= kRelicCount) {
                continue;
            }
            const RelicDef& relic = kRelics[relicId];
            if (relic.timing != RelicTiming::CardPlayed) {
                continue;
            }
            const std::uint8_t count =
                ExpandTargets(state_, cmd.actor, relic.effect.target, kNoActor, relicTargets);
            for (std::uint8_t t = 0; t < count; ++t) {
                EffectResolver::Apply(state_, cmd.actor, relicTargets[t], relic.effect, result);
                if (state_.outcome != Outcome::Ongoing) {
                    break;
                }
            }
        }
    }

    DeckOps::DiscardCard(state_.actors[cmd.actor], cmd.handIndex);
    if (Event* event = Emit(result, EventType::CardMoved, cmd.actor, cmd.actor)) {
        event->card = cardId;
        event->index = cmd.handIndex;
        event->amount = 1;
        event->movedToDiscard = true;
    }
    return result;
}

CardFace World::CardFaceDamage(ActorId attacker, CardId card) const {
    CardFace face;
    if (!valid_ || card >= kCardCount || !Alive(state_, attacker)) {
        return face;
    }
    const CardDef& def = kCards[card];
    for (std::uint8_t i = 0; i < def.effectCount; ++i) {
        if (def.effects[i].verb != EffectVerb::Damage) {
            continue;
        }
        // 第 1、2 步与目标无关：占位目标传施放者自己，走的还是同一个 Compute，
        // 不另写一份"卡面算法"（docs/01 §6.2 第一条红线）。
        const DamageResult result =
            DamageResolver::Compute(state_.actors[attacker], state_.actors[attacker],
                                    def.effects[i]);
        if (result.valid) {
            face.base = result.base;
            face.bonus = result.bonus;
        }
        break;  // 一张牌只报第一条伤害效果
    }
    return face;
}

DamagePreview World::PreviewDamage(ActorId attacker, CardId card, ActorId target) const {
    DamagePreview preview;
    if (!valid_ || card >= kCardCount) {
        return preview;
    }
    // valid = false 的四种情况（docs/01 §6.2）：施放者已倒下、目标已倒下、
    // 同阵营、这张牌本来就不是伤害牌。
    if (!Alive(state_, attacker) || !Alive(state_, target) || SameSide(state_, attacker, target)) {
        return preview;
    }
    const CardDef& def = kCards[card];
    // 出不起费的牌根本出不了（Step 会回 NotEnoughEnergy），预览不能报伤害，
    // 否则界面上会把一张打不出去的牌显示成"能打 8 点"（复核意见 6，同 §6.2 的 valid 规则）。
    if (state_.actors[attacker].energy < def.cost) {
        return preview;
    }
    for (std::uint8_t i = 0; i < def.effectCount; ++i) {
        if (def.effects[i].verb != EffectVerb::Damage) {
            continue;
        }
        const DamageResult result = DamageResolver::Compute(state_.actors[attacker],
                                                            state_.actors[target],
                                                            def.effects[i]);
        if (!result.valid) {
            return preview;
        }
        preview.valid = true;
        preview.total = result.amount;
        preview.shieldAbsorbed = result.shieldAbsorbed;
        preview.hpLost = result.hpLost;
        preview.lethal = result.lethal;
        return preview;  // 群伤牌只报"对 target 这一个目标"的结果
    }
    return preview;
}

SupportPreview World::PreviewSupport(ActorId caster, CardId card, ActorId target,
                                     ActorId beneficiary) const {
    if (!valid_ || card >= kCardCount || !Alive(state_, caster)) {
        return {};
    }
    const CardDef& def = kCards[card];

    // 这张牌的伤害部分如果当场结束战斗，同一张牌后面的支援效果不再执行，
    // 预览也要给 valid = false（docs/01 §6.2）。用副本模拟，不动真实状态。
    bool hasDamage = false;
    for (std::uint8_t i = 0; i < def.effectCount; ++i) {
        if (def.effects[i].verb == EffectVerb::Damage) {
            hasDamage = true;
            break;
        }
    }
    if (hasDamage) {
        World predicted = *this;
        StepResult scratch{};
        ActorId targets[kMaxActors]{};
        for (std::uint8_t i = 0; i < def.effectCount; ++i) {
            const EffectDef& effect = def.effects[i];
            if (effect.verb != EffectVerb::Damage) {
                continue;
            }
            const std::uint8_t count =
                ExpandTargets(predicted.state_, caster, effect.target, target, targets);
            for (std::uint8_t t = 0; t < count; ++t) {
                EffectResolver::Apply(predicted.state_, caster, targets[t], effect, scratch,
                                      def.lifestealPct);
                if (predicted.state_.outcome != Outcome::Ongoing) {
                    return {};
                }
            }
        }
    }
    return EffectResolver::PreviewSupport(state_, caster, def, target, beneficiary);
}

const BattleState& World::State() const {
    return state_;
}

Snapshot World::Save() const {
    Snapshot snapshot;
    snapshot.version = kSnapshotVersion;
    snapshot.state = state_;
    snapshot.checksum = SnapshotChecksum(state_);
    return snapshot;
}

bool World::Load(const Snapshot& snapshot) {
    // 先全部校验到局部，全过才赋值：失败不改原状态（docs/01 §7）。
    if (snapshot.version != kSnapshotVersion) {
        return false;
    }
    if (snapshot.checksum != SnapshotChecksum(snapshot.state)) {
        return false;
    }
    if (!ValidState(snapshot.state)) {
        return false;
    }
    state_ = snapshot.state;
    valid_ = true;
    return true;
}

}  // namespace core
