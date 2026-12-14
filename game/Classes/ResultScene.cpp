#include "ResultScene.h"

namespace game {

// TODO(B3)：按 RunState 画结算页。返回 nullptr 表示还没实现，调用方必须判空。
cocos2d::Scene* CreateResultScene(const core::RunState&,
                                  const std::function<void()>&,
                                  const std::function<void()>&) {
    return nullptr;
}

}  // namespace game
