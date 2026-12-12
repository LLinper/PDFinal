#include "../core/src/BattleModules.h"
#include "../core/src/Rng.h"
#include "TestRunner.h"

// Rng 基础测试
void Test_Deck_Placeholder() {
    // 1. 测试 xorshift32 标准序列
    core::Rng rng{1};

    CHECK(rng.Next() == 270369u);
    CHECK(rng.Next() == 67634689u);
    CHECK(rng.Next() == 2647435461u);
    CHECK(rng.Next() == 307599695u);
    CHECK(rng.Next() == 2398689233u);

    // 2. 测试相同种子的确定性
    core::Rng rng1{12345};
    core::Rng rng2{12345};

    for (int i = 0; i < 100; ++i) {
        CHECK(rng1.Next() == rng2.Next());
    }

    // 3. 测试随机数范围
    core::Rng rng3{12345};

    for (int i = 0; i < 1000; ++i) {
        const std::uint32_t value = rng3.Range(10);
        CHECK(value < 10);
    }

    // 4. 测试 Range(0)
    core::Rng rng4{12345};
    const std::uint32_t before = rng4.state;

    CHECK(rng4.Range(0) == 0);
    CHECK(rng4.state == before);

    // 5. 测试零种子
    core::Rng rng5{0};

    CHECK(rng5.Next() == 1085196063u);
    CHECK(rng5.state != 0);

    // 6. 测试 Range(1)
    core::Rng rng6{12345};

    for (int i = 0; i < 100; ++i) {
        CHECK(rng6.Range(1) == 0);
    }

        // 7. 测试 DiscardCard：丢弃第一张
    core::ActorState actor1{};
    actor1.handCount = 4;
    actor1.hand[0] = 1;
    actor1.hand[1] = 2;
    actor1.hand[2] = 3;
    actor1.hand[3] = 4;

    actor1.discardCount = 2;
    actor1.discard[0] = 5;
    actor1.discard[1] = 6;

    core::DeckOps::DiscardCard(actor1, 0);

    CHECK(actor1.handCount == 3);
    CHECK(actor1.hand[0] == 2);
    CHECK(actor1.hand[1] == 3);
    CHECK(actor1.hand[2] == 4);
    CHECK(actor1.discardCount == 3);
    CHECK(actor1.discard[2] == 1);

    // 8. 测试 DiscardCard：丢弃中间一张
    core::ActorState actor2{};
    actor2.handCount = 4;
    actor2.hand[0] = 1;
    actor2.hand[1] = 2;
    actor2.hand[2] = 3;
    actor2.hand[3] = 4;

    core::DeckOps::DiscardCard(actor2, 1);

    CHECK(actor2.handCount == 3);
    CHECK(actor2.hand[0] == 1);
    CHECK(actor2.hand[1] == 3);
    CHECK(actor2.hand[2] == 4);
    CHECK(actor2.discardCount == 1);
    CHECK(actor2.discard[0] == 2);

    // 9. 测试 DiscardCard：丢弃最后一张
    core::ActorState actor3{};
    actor3.handCount = 3;
    actor3.hand[0] = 1;
    actor3.hand[1] = 2;
    actor3.hand[2] = 3;

    core::DeckOps::DiscardCard(actor3, 2);

    CHECK(actor3.handCount == 2);
    CHECK(actor3.hand[0] == 1);
    CHECK(actor3.hand[1] == 2);
    CHECK(actor3.discardCount == 1);
    CHECK(actor3.discard[0] == 3);

    // 10. 测试非法下标：不能改变牌堆
    core::ActorState actor4{};
    actor4.handCount = 2;
    actor4.hand[0] = 1;
    actor4.hand[1] = 2;

    core::DeckOps::DiscardCard(actor4, 2);

    CHECK(actor4.handCount == 2);
    CHECK(actor4.discardCount == 0);
    CHECK(actor4.hand[0] == 1);
    CHECK(actor4.hand[1] == 2);

        // 11. 测试 DiscardHand：弃掉全部手牌
    core::ActorState actor5{};
    actor5.handCount = 3;
    actor5.hand[0] = 1;
    actor5.hand[1] = 2;
    actor5.hand[2] = 3;

    actor5.discardCount = 2;
    actor5.discard[0] = 4;
    actor5.discard[1] = 5;

    core::DeckOps::DiscardHand(actor5);

    CHECK(actor5.handCount == 0);
    CHECK(actor5.discardCount == 5);
    CHECK(actor5.discard[0] == 4);
    CHECK(actor5.discard[1] == 5);
    CHECK(actor5.discard[2] == 1);
    CHECK(actor5.discard[3] == 2);
    CHECK(actor5.discard[4] == 3);

    // 12. 测试空手牌
    core::ActorState actor6{};

    core::DeckOps::DiscardHand(actor6);

    CHECK(actor6.handCount == 0);
    CHECK(actor6.discardCount == 0);

        // 13. 测试 Draw：正常抽牌
    core::ActorState actor7{};
    actor7.drawCount = 3;
    actor7.draw[0] = 0;
    actor7.draw[1] = 1;
    actor7.draw[2] = 2;

    core::Rng rng7{12345};

    const std::uint8_t drawn7 =
        core::DeckOps::Draw(actor7, rng7, 2);

    CHECK(drawn7 == 2);
    CHECK(actor7.handCount == 2);
    CHECK(actor7.hand[0] == 2);
    CHECK(actor7.hand[1] == 1);
    CHECK(actor7.drawCount == 1);


    // 14. 测试 Draw：手牌上限
    core::ActorState actor8{};
    actor8.handCount = core::kMaxHand - 1;
    actor8.drawCount = 3;

    for (std::uint8_t i = 0; i < actor8.handCount; ++i) {
        actor8.hand[i] = i;
    }

    actor8.draw[0] = 0;
    actor8.draw[1] = 1;
    actor8.draw[2] = 2;

    core::Rng rng8{12345};

    const std::uint8_t drawn8 =
        core::DeckOps::Draw(actor8, rng8, 3);

    CHECK(drawn8 == 1);
    CHECK(actor8.handCount == core::kMaxHand);
    CHECK(actor8.drawCount == 2);


    // 15. 测试 Draw：抽牌堆为空时洗回弃牌堆
    core::ActorState actor9{};
    actor9.drawCount = 1;
    actor9.draw[0] = 0;

    actor9.discardCount = 2;
    actor9.discard[0] = 1;
    actor9.discard[1] = 2;

    core::Rng rng9{12345};

    const std::uint8_t drawn9 =
        core::DeckOps::Draw(actor9, rng9, 3);

    CHECK(drawn9 == 3);
    CHECK(actor9.handCount == 3);
    CHECK(actor9.drawCount == 0);
    CHECK(actor9.discardCount == 0);

    // 确认三张牌没有丢失或重复
    CHECK(actor9.hand[0] == 0);
    CHECK(
        actor9.hand[0] != actor9.hand[1] &&
        actor9.hand[0] != actor9.hand[2] &&
        actor9.hand[1] != actor9.hand[2]
    );

    CHECK(
        actor9.hand[1] >= 1 && actor9.hand[1] <= 2 &&
        actor9.hand[2] >= 1 && actor9.hand[2] <= 2
    );


    // 16. 测试 Draw：相同种子的洗回确定性
    core::ActorState actor10{};
    core::ActorState actor11{};

    actor10.discardCount = 3;
    actor11.discardCount = 3;

    for (std::uint16_t i = 0; i < 3; ++i) {
        actor10.discard[i] = static_cast<core::CardId>(i);
        actor11.discard[i] = static_cast<core::CardId>(i);
    }

    core::Rng rng10{12345};
    core::Rng rng11{12345};

    core::DeckOps::Draw(actor10, rng10, 3);
    core::DeckOps::Draw(actor11, rng11, 3);

    CHECK(actor10.handCount == actor11.handCount);

    for (std::uint8_t i = 0; i < actor10.handCount; ++i) {
        CHECK(actor10.hand[i] == actor11.hand[i]);
    }

    CHECK(rng10.state == rng11.state);


    // 17. 测试 Draw：两个牌堆均为空
    core::ActorState actor12{};
    core::Rng rng12{12345};

    CHECK(core::DeckOps::Draw(actor12, rng12, 5) == 0);
    CHECK(actor12.handCount == 0);
    CHECK(actor12.drawCount == 0);
    CHECK(actor12.discardCount == 0);

        // 18. 测试 ShuffleDraw：牌数不变且所有牌都保留
    core::ActorState actor13{};
    actor13.drawCount = 5;

    for (std::uint16_t i = 0; i < 5; ++i) {
        actor13.draw[i] = static_cast<core::CardId>(i);
    }

    actor13.handCount = 2;
    actor13.hand[0] = 1;
    actor13.hand[1] = 2;

    actor13.discardCount = 2;
    actor13.discard[0] = 3;
    actor13.discard[1] = 4;

    core::Rng rng13{12345};

    core::DeckOps::ShuffleDraw(actor13, rng13);

    CHECK(actor13.drawCount == 5);
    CHECK(actor13.handCount == 2);
    CHECK(actor13.discardCount == 2);

    bool seen[5] = {};

    for (std::uint16_t i = 0; i < 5; ++i) {
        CHECK(actor13.draw[i] < 5);
        CHECK(!seen[actor13.draw[i]]);
        seen[actor13.draw[i]] = true;
    }

    for (int i = 0; i < 5; ++i) {
        CHECK(seen[i]);
    }


    // 19. 测试 ShuffleDraw：相同种子结果一致
    core::ActorState actor14{};
    core::ActorState actor15{};

    actor14.drawCount = 5;
    actor15.drawCount = 5;

    for (std::uint16_t i = 0; i < 5; ++i) {
        actor14.draw[i] = static_cast<core::CardId>(i);
        actor15.draw[i] = static_cast<core::CardId>(i);
    }

    core::Rng rng14{12345};
    core::Rng rng15{12345};

    core::DeckOps::ShuffleDraw(actor14, rng14);
    core::DeckOps::ShuffleDraw(actor15, rng15);

    for (std::uint16_t i = 0; i < 5; ++i) {
        CHECK(actor14.draw[i] == actor15.draw[i]);
    }

    CHECK(rng14.state == rng15.state);


    // 20. 测试 ShuffleDraw：空牌堆
    core::ActorState actor16{};
    core::Rng rng16{12345};

    core::DeckOps::ShuffleDraw(actor16, rng16);

    CHECK(actor16.drawCount == 0);
    CHECK(rng16.state == 12345);


    // 21. 测试 ShuffleDraw：只有一张牌
    core::ActorState actor17{};
    actor17.drawCount = 1;
    actor17.draw[0] = 3;

    core::Rng rng17{12345};

    core::DeckOps::ShuffleDraw(actor17, rng17);

    CHECK(actor17.drawCount == 1);
    CHECK(actor17.draw[0] == 3);
    CHECK(rng17.state == 12345);
}