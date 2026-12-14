#include "RewardPopup.h"

namespace game {

// TODO(C0)：按 RewardKind 画三张牌或三件遗物。返回 nullptr 表示还没实现。
cocos2d::Node* CreateRewardPopup(const core::RewardChoice&,
                                 const std::function<void(std::uint8_t)>&) {
    return nullptr;
}

}  // namespace game
