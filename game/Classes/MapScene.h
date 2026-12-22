#pragma once

#include <cstdint>
#include <functional>

#include "core/Run.h"

namespace cocos2d {
class Scene;
}

namespace game {

// 单机冒险地图：只读 RunState 画 D1 的 13 节点 9 层，选中可达节点就回调下标。
// 不持有 Adventure、不改 RunState；重画一律由 ChapterFlow 重新调一次本函数完成。
// 约定：onEnterNode 只在节点可达时触发；onQuit 对应 ESC / G。
cocos2d::Scene* CreateMapScene(const core::RunState& run, std::uint8_t focus,
                               const std::function<void(std::uint8_t)>& onEnterNode,
                               const std::function<void()>& onQuit);

}  // namespace game
