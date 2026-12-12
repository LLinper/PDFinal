#include "BattleModules.h"

namespace core {

    // xorshift32 随机数生成器
std::uint32_t Rng::Next() {
    // 零状态无法通过 xorshift32 正常更新
    if (state == 0) {
        state = 0x6D2B79F5u;
    }

    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;

    return state;
}

// 生成 [0, n) 范围内的随机数
std::uint32_t Rng::Range(std::uint32_t n) {
    if (n == 0) {
        return 0;
    }

    const std::uint32_t threshold = (0u - n) % n;

    std::uint32_t value;
    do {
        value = Next();
    } while (value < threshold);

    return value % n;
}

// TODO: Fisher–Yates，只动抽牌堆的 [0, drawCount) 这一段。
// Fisher-Yates：从后往前打乱抽牌堆
void DeckOps::ShuffleDraw(ActorState& actor, Rng& rng) {
    for (std::uint16_t i = actor.drawCount; i > 1; --i) {
        const std::uint16_t j =
            static_cast<std::uint16_t>(rng.Range(i));

        const CardId temp = actor.draw[i - 1];
        actor.draw[i - 1] = actor.draw[j];
        actor.draw[j] = temp;
    }
}

// TODO: 抽 want 张，返回实际抽到的张数；World 按这个区间逐张发 CardMoved。
// 从抽牌堆抽牌，抽牌堆为空时洗回弃牌堆
std::uint8_t DeckOps::Draw(ActorState& actor,Rng& rng,std::uint8_t want) {
    std::uint8_t drawn = 0;

    while (drawn < want && actor.handCount < kMaxHand) {

        // 抽牌堆为空时，将弃牌堆洗回抽牌堆
        if (actor.drawCount == 0) {
            if (actor.discardCount == 0) {
                break;
            }

            for (std::uint16_t i = 0; i < actor.discardCount; ++i) {
                actor.draw[i] = actor.discard[i];
            }

            actor.drawCount = actor.discardCount;
            actor.discardCount = 0;

            ShuffleDraw(actor, rng);
        }

        // 从抽牌堆末尾抽取一张牌
        actor.hand[actor.handCount] = actor.draw[actor.drawCount - 1];

        --actor.drawCount;
        ++actor.handCount;
        ++drawn;
    }

    return drawn;
}

// TODO: hand[handIndex] → 弃牌堆，后面的牌前移一位。
void DeckOps::DiscardCard(ActorState& actor, std::uint8_t handIndex) {
    // 检查手牌下标是否合法
    if (handIndex >= actor.handCount) {
        return;
    }

    // 检查弃牌堆是否还有容量
    if (actor.discardCount >= kMaxDeck) {
        return;
    }

    // 将指定手牌放入弃牌堆末尾
    actor.discard[actor.discardCount] = actor.hand[handIndex];
    ++actor.discardCount;

    // 后面的手牌依次向前移动
    for (std::uint8_t i = handIndex; i + 1 < actor.handCount; ++i) {
        actor.hand[i] = actor.hand[i + 1];
    }

    // 手牌数量减一
    --actor.handCount;
}

// TODO: 整个手牌进弃牌堆，handCount 归 0。
// 将全部手牌移动到弃牌堆
void DeckOps::DiscardHand(ActorState& actor) {
    for (std::uint8_t i = 0; i < actor.handCount; ++i) {
        actor.discard[actor.discardCount] = actor.hand[i];
        ++actor.discardCount;
    }

    actor.handCount = 0;
}

}  // namespace core
