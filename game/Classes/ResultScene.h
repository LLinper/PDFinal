#pragma once

#include <functional>

#include "core/Run.h"

namespace cocos2d {
class Scene;
}

namespace game {

// 结算页：胜负 / 回合数 / 剩余血量 + 回主菜单 / 再来一局。
// 数字只来自 RunState（stats 与 hp），不许自己数回合。
cocos2d::Scene* CreateResultScene(const core::RunState& run,
                                  const std::function<void()>& onRestart,
                                  const std::function<void()>& onMenu);

}  // namespace game
