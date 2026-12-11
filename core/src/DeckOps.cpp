#include "BattleModules.h"

namespace core {

// TODO: Fisher–Yates，只动抽牌堆的 [0, drawCount) 这一段。
void DeckOps::ShuffleDraw(ActorState&, Rng&) {}

// TODO: 抽 want 张，返回实际抽到的张数；World 按这个区间逐张发 CardMoved。
std::uint8_t DeckOps::Draw(ActorState&, Rng&, std::uint8_t) {
    return 0;
}

// TODO: hand[handIndex] → 弃牌堆，后面的牌前移一位。
void DeckOps::DiscardCard(ActorState&, std::uint8_t) {}

// TODO: 整个手牌进弃牌堆，handCount 归 0。
void DeckOps::DiscardHand(ActorState&) {}

}  // namespace core
