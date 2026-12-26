#pragma once

#include <cstdint>

#include <cocos2d.h>

namespace game {

// 地图的只读摘要。验证场景切换时不持有控制器或可写的冒险状态。
struct ChapterMapInfo final : cocos2d::Ref {
    std::uint32_t seed;
    std::uint32_t checksum;
    std::uint8_t character;
    std::uint16_t deckCount;
};

// 单机一章的控制器：全工程唯一持有 core::Adventure 的地方。
// 选角页选完调本函数进地图；地图 -> 战斗 -> 回写 -> 三选一 -> 下一节点 全在这里串。
cocos2d::Scene* CreateChapter(std::uint8_t characterId, std::uint32_t seed);

// Smoke-only check for the campfire transition scene (art/animation wiring).
bool VerifyCampfireScene();

}  // namespace game
