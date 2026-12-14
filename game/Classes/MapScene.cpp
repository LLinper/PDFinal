#include "MapScene.h"

namespace game {

// TODO(B2)：按 RunState::nodes 画 8 节点与分支连线，实现键盘选中与 EnterNode 回调。
// 返回 nullptr 表示还没实现，调用方必须判空。
cocos2d::Scene* CreateMapScene(const core::RunState&, std::uint8_t,
                               const std::function<void(std::uint8_t)>&,
                               const std::function<void()>&) {
    return nullptr;
}

}  // namespace game
