#pragma once

#include <cstdint>
#include <functional>

#include "core/Run.h"

namespace cocos2d {
class Node;
}

namespace game {

// 单机与联机共用候选说明；调用前先校验候选下标和内容 ID。
void DrawRewardDetails(cocos2d::Node& parent, const core::RewardChoice& reward,
                       std::uint8_t index, float x, float y);

// 三选一 / 宝箱弹窗：候选来自 RunState::reward，选中回调下标 0..count-1。
// onSkip 非空时还显示正式跳过按钮（X）；弹窗自己不碰规则层，由 ChapterFlow
// 调 Adventure::ChooseReward 或 Adventure::SkipReward。
cocos2d::Node* CreateRewardPopup(const core::RewardChoice& reward,
                                 const std::function<void(std::uint8_t)>& onPick,
                                 const std::function<void()>& onSkip = {});

}  // namespace game
