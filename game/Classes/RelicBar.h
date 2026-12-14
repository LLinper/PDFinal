#pragma once

#include "core/Battle.h"

namespace cocos2d {
class Node;
}

namespace game {

// 遗物条：只读 ActorState::relics 画名字 + 一句效果，挂在战斗界面的 hud 上。
cocos2d::Node* CreateRelicBar(core::ActorId owner, const core::ActorState& actor);

}  // namespace game
