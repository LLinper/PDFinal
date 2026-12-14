#pragma once

#include <cstdint>

namespace cocos2d {
class Scene;
}

namespace game {

// 单机一章的控制器：全工程唯一持有 core::Adventure 的地方。
// 选角页选完调本函数进地图；地图 -> 战斗 -> 回写 -> 三选一 -> 下一节点 全在这里串。
cocos2d::Scene* CreateChapter(std::uint8_t characterId, std::uint32_t seed);

}  // namespace game
