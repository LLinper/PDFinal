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

}  // namespace core
