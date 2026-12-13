#pragma once

#include <memory>

#include "BattleSession.h"

namespace cocos2d { class Scene; }

namespace game {

const char* LanErrorText(net::LanError error);
cocos2d::Scene* CreateBattleView(std::unique_ptr<net::BattleSession> session);
cocos2d::Scene* CreatePractice(std::uint8_t character);

}  // namespace game
