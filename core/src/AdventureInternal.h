#pragma once

#include "core/Core.h"

namespace core {

// 冒险快照与测试共用；不代替 Load 对状态合法性的检查。
std::uint32_t RunChecksum(const RunState& state);

// 宝箱奖励候选：从给定遗物表里筛出 obtain == Treasure 且未拥有的遗物，
// 用 rngState 对应同一个 Rng 做 Fisher–Yates 洗牌，取前 kMaxRewardChoices 个。
// 只供 EnterNode 和单测使用，不代替内容表的合法性校验。
RewardChoice DrawTreasureReward(const RelicDef* relics,
                                std::uint16_t relicCount,
                                const RelicId* owned,
                                std::uint8_t ownedCount,
                                std::uint32_t& rngState);

// 与公开 DrawRelicReward 同一套校验/失败语义，但显式传入遗物表。
// 只供测试独立构造候选不足等场景，避免绑定正式内容表当前有多少件遗物。
RewardDraw DrawRelicRewardWithTable(const RelicDef* relics,
                                    std::uint16_t relicCount,
                                    const PlayerSetup& player,
                                    std::uint32_t rngState);

// 与公开 DrawCardReward 同一套校验/随机语义，但显式传入角色定义。
// 只供测试固定职业卡池，避免奖励随机断言的期望值绑定正式内容表的池大小。
RewardDraw DrawCardRewardWithCharacter(const PlayerSetup& player,
                                       const CharacterDef& character,
                                       std::uint32_t rngState);

}  // namespace core
